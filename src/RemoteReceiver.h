#pragma once

#include <Arduino.h>
#include "ButtonInput.h"

struct RemoteCommand {
  uint8_t button;
  PressType press;
};

class RemoteReceiver {
public:
  RemoteReceiver();

  void begin();
  bool poll(bool pairingGestureHeld, RemoteCommand& command);
  bool isPairingWindowOpen() const;
  bool consumePairingComplete();
  static void handleDataReceived(uint8_t* senderMac, uint8_t* data, uint8_t length);

private:
  struct PendingPacket {
    uint8_t senderMac[6];
    uint8_t data[8];
    uint8_t length;
  };

  static RemoteReceiver* activeReceiver_;
  static constexpr uint8_t QUEUE_CAPACITY = 8;

  PendingPacket queue_[QUEUE_CAPACITY];
  volatile uint8_t queueHead_;
  volatile uint8_t queueTail_;
  uint8_t pairedRemoteMac_[6];
  bool hasPairedRemote_;
  bool pairingJustCompleted_;
  bool pairingGestureOpened_;
  uint32_t pairingGestureStartedAtMs_;
  uint32_t pairingWindowUntilMs_;

  bool popPacket(PendingPacket& packet);
  bool senderIsPaired(const uint8_t* senderMac) const;
  void acceptPairingRequest(const uint8_t* senderMac);
  void savePairedRemote();
};