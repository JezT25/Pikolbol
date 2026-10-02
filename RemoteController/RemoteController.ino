#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <espnow.h>

namespace {
constexpr uint16_t PACKET_MAGIC = 0x5042;
constexpr uint8_t PACKET_VERSION = 1;
constexpr uint8_t PACKET_COMMAND = 1;
constexpr uint8_t PACKET_PAIR_REQUEST = 2;
constexpr uint8_t PACKET_PAIR_ACCEPTED = 3;
constexpr uint8_t EEPROM_PAIR_MAGIC = 0xB7;
constexpr uint8_t EEPROM_PAIR_MAGIC_OFFSET = 0;
constexpr uint8_t EEPROM_PAIR_MAC_OFFSET = 1;
constexpr uint8_t BUTTON_COUNT = 5;
constexpr uint8_t PAIR_BUTTON_INDEX = 4;
constexpr uint8_t BATTERY_OUTPUT_PIN = D0;
constexpr uint16_t DEBOUNCE_MS = 30;
constexpr uint32_t PAIR_HOLD_MS = 5000;
constexpr uint32_t PAIR_SEND_INTERVAL_MS = 500;
constexpr uint16_t BATTERY_SLOW_BLINK_MS = 1000;
constexpr uint16_t BATTERY_FAST_BLINK_MS = 200;
constexpr float BATTERY_ADC_MAX_VOLTS = 3.3f;
constexpr float BATTERY_DIVIDER_RATIO = 2.0f;
constexpr float BATTERY_EMPTY_VOLTS = 3.3f;
constexpr float BATTERY_FULL_VOLTS = 4.2f;

const uint8_t BUTTON_PINS[BUTTON_COUNT] = {D1, D2, D5, D6, D7};
const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

enum class PressType : uint8_t {
  Short = 1,
  Medium = 2,
  Long = 3
};

struct __attribute__((packed)) RemotePacket {
  uint16_t magic;
  uint8_t version;
  uint8_t kind;
  uint8_t button;
  uint8_t press;
};

struct ButtonState {
  bool stablePressed = false;
  bool lastRawPressed = false;
  uint32_t rawChangedAtMs = 0;
  uint32_t pressedAtMs = 0;
  uint32_t lastPairRequestAtMs = 0;
};

ButtonState buttons[BUTTON_COUNT];
uint8_t pairedScoreboardMac[6] = {0};
bool paired = false;
bool espNowReady = false;
bool batteryOutputHigh = false;
uint32_t lastBatteryBlinkAtMs = 0;
volatile bool pairAcknowledged = false;

void saveScoreboardMac() {
  EEPROM.write(EEPROM_PAIR_MAGIC_OFFSET, EEPROM_PAIR_MAGIC);
  for (uint8_t i = 0; i < sizeof(pairedScoreboardMac); ++i) {
    EEPROM.write(EEPROM_PAIR_MAC_OFFSET + i, pairedScoreboardMac[i]);
  }
  EEPROM.commit();
}

void onDataReceived(uint8_t* senderMac, uint8_t* data, uint8_t length) {
  if (length != sizeof(RemotePacket)) {
    return;
  }

  RemotePacket packet;
  memcpy(&packet, data, sizeof(packet));
  if (packet.magic == PACKET_MAGIC && packet.version == PACKET_VERSION &&
      packet.kind == PACKET_PAIR_ACCEPTED) {
    memcpy(pairedScoreboardMac, senderMac, sizeof(pairedScoreboardMac));
    pairAcknowledged = true;
  }
}

void sendPacket(uint8_t kind, uint8_t button, PressType press, bool broadcast) {
  if (!espNowReady) {
    return;
  }
  RemotePacket packet = {
    PACKET_MAGIC,
    PACKET_VERSION,
    kind,
    button,
    static_cast<uint8_t>(press)
  };
  const uint8_t* destination = broadcast ? BROADCAST_MAC : pairedScoreboardMac;
  esp_now_send(const_cast<uint8_t*>(destination), reinterpret_cast<uint8_t*>(&packet), sizeof(packet));
}

void sendCommand(uint8_t button, PressType press) {
  if (paired) {
    sendPacket(PACKET_COMMAND, button, press, false);
  }
}

void pollButton(uint8_t index, uint32_t now) {
  ButtonState& state = buttons[index];
  const bool rawPressed = digitalRead(BUTTON_PINS[index]) == LOW;
  if (rawPressed != state.lastRawPressed) {
    state.lastRawPressed = rawPressed;
    state.rawChangedAtMs = now;
  }
  if (now - state.rawChangedAtMs < DEBOUNCE_MS || rawPressed == state.stablePressed) {
    return;
  }

  state.stablePressed = rawPressed;
  if (rawPressed) {
    state.pressedAtMs = now;
    state.lastPairRequestAtMs = 0;
    return;
  }

  const uint32_t heldMs = now - state.pressedAtMs;
  if (index == PAIR_BUTTON_INDEX) {
    if (heldMs < 500) {
      sendCommand(index, PressType::Short);
    }
    return;
  }

  const PressType press = heldMs < 500
      ? PressType::Short
      : (heldMs <= 3000 ? PressType::Medium : PressType::Long);
  sendCommand(index, press);
}

void updatePairing(uint32_t now) {
  const ButtonState& modeButton = buttons[PAIR_BUTTON_INDEX];
  if (modeButton.stablePressed && now - modeButton.pressedAtMs >= PAIR_HOLD_MS &&
      (modeButton.lastPairRequestAtMs == 0 ||
       now - modeButton.lastPairRequestAtMs >= PAIR_SEND_INTERVAL_MS)) {
    sendPacket(PACKET_PAIR_REQUEST, PAIR_BUTTON_INDEX, PressType::Long, true);
    buttons[PAIR_BUTTON_INDEX].lastPairRequestAtMs = now;
  }

  if (pairAcknowledged) {
    pairAcknowledged = false;
    paired = true;
    esp_now_add_peer(pairedScoreboardMac, ESP_NOW_ROLE_COMBO, 1, nullptr, 0);
    saveScoreboardMac();
  }
}

uint8_t readBatteryPercent() {
  const float adcVolts = analogRead(A0) * (BATTERY_ADC_MAX_VOLTS / 1023.0f);
  const float batteryVolts = adcVolts * BATTERY_DIVIDER_RATIO;
  const float percentage = (batteryVolts - BATTERY_EMPTY_VOLTS) *
      (100.0f / (BATTERY_FULL_VOLTS - BATTERY_EMPTY_VOLTS));
  return static_cast<uint8_t>(constrain(percentage, 0.0f, 100.0f));
}

void updateBatteryIndicator(uint32_t now) {
  const uint8_t percent = readBatteryPercent();
  if (percent >= 90) {
    batteryOutputHigh = true;
    digitalWrite(BATTERY_OUTPUT_PIN, HIGH);
    return;
  }

  const uint16_t interval = percent >= 80 ? BATTERY_SLOW_BLINK_MS : BATTERY_FAST_BLINK_MS;
  if (now - lastBatteryBlinkAtMs >= interval) {
    lastBatteryBlinkAtMs = now;
    batteryOutputHigh = !batteryOutputHigh;
    digitalWrite(BATTERY_OUTPUT_PIN, batteryOutputHigh ? HIGH : LOW);
  }
}
}

void setup() {
  EEPROM.begin(16);
  for (uint8_t index = 0; index < BUTTON_COUNT; ++index) {
    pinMode(BUTTON_PINS[index], INPUT_PULLUP);
  }
  pinMode(BATTERY_OUTPUT_PIN, OUTPUT);
  digitalWrite(BATTERY_OUTPUT_PIN, LOW);

  if (EEPROM.read(EEPROM_PAIR_MAGIC_OFFSET) == EEPROM_PAIR_MAGIC) {
    for (uint8_t i = 0; i < sizeof(pairedScoreboardMac); ++i) {
      pairedScoreboardMac[i] = EEPROM.read(EEPROM_PAIR_MAC_OFFSET + i);
    }
    paired = true;
  }

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (esp_now_init() != 0) {
    return;
  }
  espNowReady = true;
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(onDataReceived);
  esp_now_add_peer(const_cast<uint8_t*>(BROADCAST_MAC), ESP_NOW_ROLE_COMBO, 1, nullptr, 0);
  if (paired) {
    esp_now_add_peer(pairedScoreboardMac, ESP_NOW_ROLE_COMBO, 1, nullptr, 0);
  }
}

void loop() {
  const uint32_t now = millis();
  for (uint8_t index = 0; index < BUTTON_COUNT; ++index) {
    pollButton(index, now);
  }
  updatePairing(now);
  updateBatteryIndicator(now);
}