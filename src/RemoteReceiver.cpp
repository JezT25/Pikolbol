#include "RemoteReceiver.h"

#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <espnow.h>
#include <cstring>

namespace {
constexpr uint16_t PACKET_MAGIC = 0x5042;
constexpr uint8_t PACKET_VERSION = 1;
constexpr uint8_t PACKET_COMMAND = 1;
constexpr uint8_t PACKET_PAIR_REQUEST = 2;
constexpr uint8_t PACKET_PAIR_ACCEPTED = 3;
constexpr uint8_t EEPROM_PAIR_MAGIC = 0xB7;
constexpr uint8_t EEPROM_PAIR_MAGIC_OFFSET = 0;
constexpr uint8_t EEPROM_PAIR_MAC_OFFSET = 1;
constexpr uint32_t PAIR_GESTURE_MS = 5000;
constexpr uint32_t PAIR_WINDOW_MS = 60000;

struct __attribute__((packed)) RemotePacket {
  uint16_t magic;
  uint8_t version;
  uint8_t kind;
  uint8_t button;
  uint8_t press;
};

}

RemoteReceiver* RemoteReceiver::activeReceiver_ = nullptr;

RemoteReceiver::RemoteReceiver()
    : queueHead_(0),
      queueTail_(0),
      pairedRemoteMac_{0},
      hasPairedRemote_(false),
      pairingJustCompleted_(false),
      pairingGestureOpened_(false),
      pairingGestureStartedAtMs_(0),
      pairingWindowUntilMs_(0) {}

void RemoteReceiver::begin() {
  activeReceiver_ = this;
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  EEPROM.begin(16);

  const bool hasSavedRemote = EEPROM.read(EEPROM_PAIR_MAGIC_OFFSET) == EEPROM_PAIR_MAGIC;
  if (hasSavedRemote) {
    for (uint8_t i = 0; i < sizeof(pairedRemoteMac_); ++i) {
      pairedRemoteMac_[i] = EEPROM.read(EEPROM_PAIR_MAC_OFFSET + i);
    }
    hasPairedRemote_ = true;
  }

  if (esp_now_init() != 0) {
    return;
  }

  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  if (hasPairedRemote_) {
    esp_now_add_peer(pairedRemoteMac_, ESP_NOW_ROLE_COMBO, 1, nullptr, 0);
  }
  esp_now_register_recv_cb(RemoteReceiver::handleDataReceived);
}

void RemoteReceiver::handleDataReceived(uint8_t* senderMac, uint8_t* data, uint8_t length) {
  if (activeReceiver_ == nullptr || length > sizeof(activeReceiver_->queue_[0].data)) {
    return;
  }

  const uint8_t nextHead = (activeReceiver_->queueHead_ + 1) % QUEUE_CAPACITY;
  if (nextHead == activeReceiver_->queueTail_) {
    return;
  }

  PendingPacket& packet = activeReceiver_->queue_[activeReceiver_->queueHead_];
  memcpy(packet.senderMac, senderMac, sizeof(packet.senderMac));
  memcpy(packet.data, data, length);
  packet.length = length;
  activeReceiver_->queueHead_ = nextHead;
}

bool RemoteReceiver::popPacket(PendingPacket& packet) {
  if (queueTail_ == queueHead_) {
    return false;
  }

  packet = queue_[queueTail_];
  queueTail_ = (queueTail_ + 1) % QUEUE_CAPACITY;
  return true;
}

bool RemoteReceiver::senderIsPaired(const uint8_t* senderMac) const {
  return hasPairedRemote_ && memcmp(senderMac, pairedRemoteMac_, sizeof(pairedRemoteMac_)) == 0;
}

void RemoteReceiver::savePairedRemote() {
  EEPROM.write(EEPROM_PAIR_MAGIC_OFFSET, EEPROM_PAIR_MAGIC);
  for (uint8_t i = 0; i < sizeof(pairedRemoteMac_); ++i) {
    EEPROM.write(EEPROM_PAIR_MAC_OFFSET + i, pairedRemoteMac_[i]);
  }
  EEPROM.commit();
}

void RemoteReceiver::acceptPairingRequest(const uint8_t* senderMac) {
  memcpy(pairedRemoteMac_, senderMac, sizeof(pairedRemoteMac_));
  hasPairedRemote_ = true;
  pairingJustCompleted_ = true;
  pairingWindowUntilMs_ = 0;
  esp_now_add_peer(pairedRemoteMac_, ESP_NOW_ROLE_COMBO, 1, nullptr, 0);
  savePairedRemote();

  const RemotePacket response = {PACKET_MAGIC, PACKET_VERSION, PACKET_PAIR_ACCEPTED, 0, 0};
  esp_now_send(pairedRemoteMac_, reinterpret_cast<const uint8_t*>(&response), sizeof(response));
}

bool RemoteReceiver::consumePairingComplete() {
  const bool completed = pairingJustCompleted_;
  pairingJustCompleted_ = false;
  return completed;
}

bool RemoteReceiver::isPairingWindowOpen() const {
  return pairingWindowUntilMs_ != 0;
}

bool RemoteReceiver::poll(bool pairingGestureHeld, RemoteCommand& command) {
  const uint32_t now = millis();
  if (pairingGestureHeld) {
    if (!pairingGestureOpened_ && pairingGestureStartedAtMs_ == 0) {
      pairingGestureStartedAtMs_ = now;
    }
    if (!pairingGestureOpened_ && now - pairingGestureStartedAtMs_ >= PAIR_GESTURE_MS) {
      pairingWindowUntilMs_ = now + PAIR_WINDOW_MS;
      pairingGestureOpened_ = true;
    }
  } else {
    pairingGestureStartedAtMs_ = 0;
    pairingGestureOpened_ = false;
  }

  if (pairingWindowUntilMs_ != 0 && static_cast<int32_t>(now - pairingWindowUntilMs_) >= 0) {
    pairingWindowUntilMs_ = 0;
  }

  PendingPacket pending;
  while (popPacket(pending)) {
    if (pending.length != sizeof(RemotePacket)) {
      continue;
    }

    RemotePacket packet;
    memcpy(&packet, pending.data, sizeof(packet));
    if (packet.magic != PACKET_MAGIC || packet.version != PACKET_VERSION) {
      continue;
    }

    if (packet.kind == PACKET_PAIR_REQUEST && pairingWindowUntilMs_ != 0) {
      acceptPairingRequest(pending.senderMac);
      continue;
    }

    if (packet.kind != PACKET_COMMAND || !senderIsPaired(pending.senderMac) || packet.button > 4) {
      continue;
    }

    if (packet.press < static_cast<uint8_t>(PressType::Short) ||
        packet.press > static_cast<uint8_t>(PressType::Long)) {
      continue;
    }

    command.button = packet.button;
    command.press = static_cast<PressType>(packet.press);
    return true;
  }

  return false;
}