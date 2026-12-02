#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include "Controls.h"
#include "RingQueue.h"
#include "ScoreModel.h"

// Captive-portal web page that mirrors the score and sends button presses.
class LocalWebControl {
public:
  LocalWebControl();

  void begin();
  void update();
  bool poll(ControlCommand& command);
  void setState(const ScoreSnapshot& state);

private:
  DNSServer dnsServer_;
  ESP8266WebServer server_;
  RingQueue<ControlCommand, 8> commands_;
  ScoreSnapshot state_;

  void handlePress();
  void sendState();
};
