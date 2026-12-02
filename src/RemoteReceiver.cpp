#include "RemoteReceiver.h"

#include <EEPROM.h>
#include <espnow.h>
#include <cstring>
#include "Config.h"

// EEPROM layout and packet format must match RemoteController (see Protocol.h there).
namespace {
constexpr uint8_t EEPROM_SIZE = 16;
constexpr uint8_t EEPROM_PAIR_MAGIC = 0xB8;
constexpr uint8_t EEPROM_PAIR_MAGIC_OFFSET = 0;
constexpr uint8_t EEPROM_PAIR_ID_OFFSET = 1;
constexpr uint32_t PAIR_GESTURE_MS = 5000;
constexpr uint32_t PAIR_WINDOW_MS = 60000;
// A resend of the same command arrives within this time and must not count twice.
constexpr uint32_t DUPLICATE_WINDOW_MS = 1000;

uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

uint32_t randomId() {
  uint32_t id;
  do {
    id = os_random();
  } while (id == 0);
  return id;
}
}

RemoteReceiver* RemoteReceiver::activeReceiver_ = nullptr;

void RemoteReceiver::begin() {
  activeReceiver_ = this;
  EEPROM.begin(EEPROM_SIZE);
  loadPairing();

  if (esp_now_init() != 0) {
    return;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_add_peer(BROADCAST_MAC, ESP_NOW_ROLE_COMBO, cfg::RADIO_CHANNEL, nullptr, 0);
  esp_now_register_recv_cb(RemoteReceiver::handleDataReceived);
}

// Runs in the Wi-Fi task: only queue the packet; it is processed in update().
void RemoteReceiver::handleDataReceived(uint8_t*, uint8_t* data, uint8_t length) {
  if (activeReceiver_ == nullptr || length != sizeof(protocol::Packet)) {
    return;
  }

  protocol::Packet packet;
  memcpy(&packet, data, sizeof(packet));
  activeReceiver_->packets_.push(packet);
}

void RemoteReceiver::update(bool pairingGestureHeld) {
  const uint32_t now = millis();
  updatePairingWindow(pairingGestureHeld, now);

  protocol::Packet packet;
  while (packets_.pop(packet)) {
    handlePacket(packet, now);
  }
}

bool RemoteReceiver::poll(ControlCommand& command) {
  return commands_.pop(command);
}

bool RemoteReceiver::isPairingWindowOpen() const {
  return pairingWindowOpen_;
}

bool RemoteReceiver::consumePairingComplete() {
  const bool completed = pairingJustCompleted_;
  pairingJustCompleted_ = false;
  return completed;
}

void RemoteReceiver::updatePairingWindow(bool gestureHeld, uint32_t now) {
  if (!gestureHeld) {
    gestureActive_ = false;
    gestureHandled_ = false;
  } else if (!gestureActive_) {
    gestureActive_ = true;
    gestureStartedAtMs_ = now;
  } else if (!gestureHandled_ && now - gestureStartedAtMs_ >= PAIR_GESTURE_MS) {
    gestureHandled_ = true;
    pairingWindowOpen_ = true;
    pairingWindowEndsAtMs_ = now + PAIR_WINDOW_MS;
  }

  if (pairingWindowOpen_ && static_cast<int32_t>(now - pairingWindowEndsAtMs_) >= 0) {
    pairingWindowOpen_ = false;
  }
}

void RemoteReceiver::handlePacket(const protocol::Packet& packet, uint32_t now) {
  if (packet.magic != protocol::MAGIC || packet.version != protocol::VERSION) {
    return;
  }

  if (packet.kind == protocol::KIND_PAIR_REQUEST) {
    handlePairRequest(packet);
  } else if (packet.kind == protocol::KIND_COMMAND) {
    handleCommand(packet, now);
  }
}

void RemoteReceiver::handlePairRequest(const protocol::Packet& packet) {
  // The same nonce means the remote did not get our reply; answer again even
  // though the window has closed.
  const bool repeatedRequest = pairId_ != 0 && packet.nonce == lastPairNonce_;
  if (!repeatedRequest) {
    if (!pairingWindowOpen_) {
      return;
    }
    pairId_ = randomId();
    lastPairNonce_ = packet.nonce;
    savePairing();
    pairingJustCompleted_ = true;
    pairingWindowOpen_ = false;
  }

  protocol::Packet reply = protocol::makePacket(protocol::KIND_PAIR_ACCEPTED);
  reply.pairId = pairId_;
  reply.nonce = packet.nonce;
  broadcast(reply);
}

void RemoteReceiver::handleCommand(const protocol::Packet& packet, uint32_t now) {
  const bool validPress = packet.press >= static_cast<uint8_t>(PressType::Short) &&
                          packet.press <= static_cast<uint8_t>(PressType::Long);
  if (pairId_ == 0 || packet.pairId != pairId_ ||
      packet.button >= CONTROL_BUTTON_COUNT || !validPress) {
    return;
  }

  // Always acknowledge, so the remote stops resending even when we ignore a duplicate.
  protocol::Packet ack = protocol::makePacket(protocol::KIND_COMMAND_ACK);
  ack.pairId = pairId_;
  ack.sequence = packet.sequence;
  broadcast(ack);

  const bool duplicate = hasLastSequence_ && packet.sequence == lastSequence_ &&
                         now - lastSequenceAtMs_ < DUPLICATE_WINDOW_MS;
  hasLastSequence_ = true;
  lastSequence_ = packet.sequence;
  lastSequenceAtMs_ = now;
  if (!duplicate) {
    commands_.push({static_cast<ControlButton>(packet.button), static_cast<PressType>(packet.press)});
  }
}

void RemoteReceiver::broadcast(const protocol::Packet& packet) {
  esp_now_send(BROADCAST_MAC, const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(&packet)),
               sizeof(packet));
}

void RemoteReceiver::loadPairing() {
  if (EEPROM.read(EEPROM_PAIR_MAGIC_OFFSET) != EEPROM_PAIR_MAGIC) {
    return;
  }
  uint32_t id = 0;
  for (uint8_t i = 0; i < sizeof(id); ++i) {
    id |= static_cast<uint32_t>(EEPROM.read(EEPROM_PAIR_ID_OFFSET + i)) << (8 * i);
  }
  pairId_ = id;
}

void RemoteReceiver::savePairing() {
  EEPROM.write(EEPROM_PAIR_MAGIC_OFFSET, EEPROM_PAIR_MAGIC);
  for (uint8_t i = 0; i < sizeof(pairId_); ++i) {
    EEPROM.write(EEPROM_PAIR_ID_OFFSET + i, (pairId_ >> (8 * i)) & 0xFF);
  }
  EEPROM.commit();
}
