#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include "RemoteReceiver.h"

class LocalWebControl {
public:
  LocalWebControl();

  void begin();
  void update();
  bool poll(RemoteCommand& command);
  void setScoreState(uint8_t scoreA, uint8_t scoreB, uint8_t setScoreA,
                     uint8_t setScoreB, bool universalMode);

private:
  static constexpr uint8_t QUEUE_CAPACITY = 8;

  DNSServer dnsServer_;
  ESP8266WebServer server_;
  RemoteCommand commandQueue_[QUEUE_CAPACITY];
  uint8_t queueHead_;
  uint8_t queueTail_;
  uint8_t scoreA_;
  uint8_t scoreB_;
  uint8_t setScoreA_;
  uint8_t setScoreB_;
  bool universalMode_;

  void enqueueCommand(uint8_t button, PressType press);
  void sendState();
};