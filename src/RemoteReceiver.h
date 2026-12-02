#pragma once

#include <Arduino.h>
#include "Controls.h"
#include "RemoteProtocol.h"
#include "RingQueue.h"

// Receives button commands from the paired ESP-NOW remote and handles pairing.
// Wi-Fi must already be running (see access_point::begin) before begin() is called.
class RemoteReceiver {
public:
  void begin();

  // Call every loop. While pairingGestureHeld stays true long enough, a pairing
  // window opens during which a remote's pairing request is accepted.
  void update(bool pairingGestureHeld);
  bool poll(ControlCommand& command);

  bool isPairingWindowOpen() const;
  bool consumePairingComplete();

private:
  static void handleDataReceived(uint8_t* senderMac, uint8_t* data, uint8_t length);
  static RemoteReceiver* activeReceiver_;

  RingQueue<protocol::Packet, 8> packets_;
  RingQueue<ControlCommand, 8> commands_;

  uint32_t pairId_ = 0;            // 0 = not paired
  uint32_t lastPairNonce_ = 0;     // lets the remote repeat a request whose reply was lost
  bool pairingJustCompleted_ = false;
  bool pairingWindowOpen_ = false;
  uint32_t pairingWindowEndsAtMs_ = 0;
  bool gestureActive_ = false;
  bool gestureHandled_ = false;
  uint32_t gestureStartedAtMs_ = 0;
  bool hasLastSequence_ = false;
  uint8_t lastSequence_ = 0;
  uint32_t lastSequenceAtMs_ = 0;

  void updatePairingWindow(bool gestureHeld, uint32_t now);
  void handlePacket(const protocol::Packet& packet, uint32_t now);
  void handlePairRequest(const protocol::Packet& packet);
  void handleCommand(const protocol::Packet& packet, uint32_t now);
  void broadcast(const protocol::Packet& packet);
  void loadPairing();
  void savePairing();
};
