#include "Radio.h"

#include <EEPROM.h>
#include <ESP8266WiFi.h>
extern "C" {
#include <user_interface.h>
}
#include <espnow.h>
#include "Config.h"

// The EEPROM layout must match src/RemoteReceiver.cpp on the scoreboard.
namespace radio {
namespace {
constexpr uint8_t EEPROM_SIZE = 16;
constexpr uint8_t EEPROM_PAIR_MAGIC = 0xB8;
constexpr uint8_t EEPROM_PAIR_MAGIC_OFFSET = 0;
constexpr uint8_t EEPROM_PAIR_ID_OFFSET = 1;

struct PendingCommand {
  uint8_t button;
  PressType press;
  uint8_t sequence;
};

uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

uint32_t pairId = 0;  // 0 = not paired
uint32_t pairingNonce = 0;
uint32_t lastPairRequestAtMs = 0;
volatile uint32_t acceptedPairId = 0;

PendingCommand queue[config::COMMAND_QUEUE_SIZE];
uint8_t queueCount = 0;
uint8_t nextSequence = 0;
uint8_t tries = 0;
uint32_t lastSendAtMs = 0;
volatile bool frontAcknowledged = false;

bool powered = false;  // Wi-Fi radio is awake
bool asleep = false;   // forceSleepBegin() was called and not yet undone
bool espNowReady = false;
uint32_t lastActivityMs = 0;

uint32_t randomId() {
  uint32_t id;
  do {
    id = os_random();
  } while (id == 0);
  return id;
}

void savePairId() {
  EEPROM.write(EEPROM_PAIR_MAGIC_OFFSET, EEPROM_PAIR_MAGIC);
  for (uint8_t i = 0; i < sizeof(pairId); ++i) {
    EEPROM.write(EEPROM_PAIR_ID_OFFSET + i, (pairId >> (8 * i)) & 0xFF);
  }
  EEPROM.commit();
}

void loadPairId() {
  if (EEPROM.read(EEPROM_PAIR_MAGIC_OFFSET) != EEPROM_PAIR_MAGIC) {
    return;
  }
  uint32_t id = 0;
  for (uint8_t i = 0; i < sizeof(id); ++i) {
    id |= static_cast<uint32_t>(EEPROM.read(EEPROM_PAIR_ID_OFFSET + i)) << (8 * i);
  }
  pairId = id;
}

// Runs in the Wi-Fi task: only record what arrived; update() acts on it.
void onDataReceived(uint8_t*, uint8_t* data, uint8_t length) {
  if (length != sizeof(protocol::Packet)) {
    return;
  }

  protocol::Packet packet;
  memcpy(&packet, data, sizeof(packet));
  if (packet.magic != protocol::MAGIC || packet.version != protocol::VERSION) {
    return;
  }

  if (packet.kind == protocol::KIND_PAIR_ACCEPTED) {
    // Only a reply to our current request counts; anything else is ignored.
    const bool recentRequest = pairingNonce != 0 &&
                               millis() - lastPairRequestAtMs < config::PAIR_REPLY_WINDOW_MS;
    if (recentRequest && packet.nonce == pairingNonce && packet.pairId != 0) {
      acceptedPairId = packet.pairId;
    }
  } else if (packet.kind == protocol::KIND_COMMAND_ACK) {
    if (pairId != 0 && packet.pairId == pairId && queueCount > 0 &&
        packet.sequence == queue[0].sequence) {
      frontAcknowledged = true;
    }
  }
}

void send(const protocol::Packet& packet) {
  if (!espNowReady) {
    return;
  }
  esp_now_send(BROADCAST_MAC, const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(&packet)),
               sizeof(packet));
}

void dropFrontCommand() {
  for (uint8_t i = 1; i < queueCount; ++i) {
    queue[i - 1] = queue[i];
  }
  --queueCount;
  tries = 0;
  frontAcknowledged = false;
}

void updateCommands(uint32_t now) {
  if (frontAcknowledged && queueCount > 0) {
    dropFrontCommand();
  }
  if (queueCount == 0 || !espNowReady) {
    return;
  }
  if (tries >= config::COMMAND_MAX_TRIES) {
    dropFrontCommand();  // the scoreboard is out of range; give up on this one
    return;
  }
  if (tries == 0 || now - lastSendAtMs >= config::COMMAND_RETRY_MS) {
    protocol::Packet packet = protocol::makePacket(protocol::KIND_COMMAND);
    packet.button = queue[0].button;
    packet.press = static_cast<uint8_t>(queue[0].press);
    packet.sequence = queue[0].sequence;
    packet.pairId = pairId;
    send(packet);
    ++tries;
    lastSendAtMs = now;
  }
}

void stop() {
  if (!powered) {
    return;
  }
  if (espNowReady) {
    esp_now_unregister_recv_cb();
    esp_now_deinit();
    espNowReady = false;
  }
  WiFi.forceSleepBegin();
  delay(1);
  powered = false;
  asleep = true;
}
}

void begin() {
  EEPROM.begin(EEPROM_SIZE);
  loadPairId();
  nextSequence = os_random() & 0xFF;
  start();
  lastActivityMs = millis();
}

bool isOn() {
  return powered;
}

bool readyForLightSleep() {
  return !powered && !espNowReady && queueCount == 0;
}

void sleepUntilButtonPress() {
  if (!readyForLightSleep()) {
    return;
  }

  // Wi-Fi must be fully off for forced light sleep. ESP-NOW is reinitialized
  // by start() after a button wakes the CPU.
  WiFi.mode(WIFI_OFF);
  asleep = false;

  // Turn off the battery indicator LED while the remote is asleep.
  digitalWrite(config::BATTERY_LED_PIN, LOW);

  wifi_fpm_set_sleep_type(LIGHT_SLEEP_T);
  for (uint8_t i = 0; i < config::BUTTON_COUNT; ++i) {
    gpio_pin_wakeup_enable(
        GPIO_ID_PIN(config::BUTTON_PINS[i]), GPIO_PIN_INTR_LOLEVEL);
  }

  wifi_fpm_open();
  wifi_fpm_do_sleep(0xFFFFFFF);
  delay(10);  // Required by the ESP8266 core to enter forced light sleep.
  wifi_fpm_close();
}

void start() {
  if (powered) {
    return;
  }
  if (asleep) {
    WiFi.forceSleepWake();
    delay(1);
    asleep = false;
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  wifi_set_channel(config::RADIO_CHANNEL);
  powered = true;
  lastActivityMs = millis();

  if (esp_now_init() != 0) {
    return;
  }
  espNowReady = true;
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(onDataReceived);
  esp_now_add_peer(BROADCAST_MAC, ESP_NOW_ROLE_COMBO, config::RADIO_CHANNEL, nullptr, 0);
}

void update(uint32_t now, bool buttonDown) {
  const uint32_t accepted = acceptedPairId;
  if (accepted != 0) {
    acceptedPairId = 0;
    pairId = accepted;
    pairingNonce = 0;
    queueCount = 0;
    tries = 0;
    savePairId();
  }

  updateCommands(now);

  if (buttonDown || queueCount > 0) {
    lastActivityMs = now;
  }
  if (powered && now - lastActivityMs >= config::RADIO_IDLE_TIMEOUT_MS) {
    stop();
  }
}

void sendCommand(uint8_t button, PressType press) {
  if (pairId == 0 || queueCount >= config::COMMAND_QUEUE_SIZE) {
    return;
  }
  queue[queueCount++] = {button, press, nextSequence++};
}

void beginPairing() {
  pairingNonce = randomId();
}

void sendPairRequest(uint32_t now) {
  if (pairingNonce == 0) {
    return;  // no attempt in progress, or it already succeeded
  }
  protocol::Packet packet = protocol::makePacket(protocol::KIND_PAIR_REQUEST);
  packet.button = config::MODE_BUTTON_INDEX;
  packet.press = static_cast<uint8_t>(PressType::Long);
  packet.nonce = pairingNonce;
  lastPairRequestAtMs = now;
  send(packet);
}
}
