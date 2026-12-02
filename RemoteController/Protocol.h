#pragma once

#include <Arduino.h>

// Wire format shared with the scoreboard. Keep identical to src/RemoteProtocol.h.
//
// Pairing: the remote broadcasts KIND_PAIR_REQUEST with a random nonce. A scoreboard
// with an open pairing window picks a random pairId and answers KIND_PAIR_ACCEPTED
// (echoing the nonce). Afterwards every packet carries the pairId, so no MAC
// addresses are needed. Each command carries a sequence number and is resent
// until the scoreboard answers with KIND_COMMAND_ACK.
namespace protocol {
constexpr uint16_t MAGIC = 0x5042;
constexpr uint8_t VERSION = 2;
constexpr uint8_t KIND_COMMAND = 1;
constexpr uint8_t KIND_PAIR_REQUEST = 2;
constexpr uint8_t KIND_PAIR_ACCEPTED = 3;
constexpr uint8_t KIND_COMMAND_ACK = 4;

struct __attribute__((packed)) Packet {
  uint16_t magic;
  uint8_t version;
  uint8_t kind;
  uint8_t button;
  uint8_t press;
  uint8_t sequence;
  uint32_t pairId;
  uint32_t nonce;
};

inline Packet makePacket(uint8_t kind) {
  Packet packet = {};
  packet.magic = MAGIC;
  packet.version = VERSION;
  packet.kind = kind;
  return packet;
}
}

enum class PressType : uint8_t {
  Short = 1,
  Medium = 2,
  Long = 3
};
