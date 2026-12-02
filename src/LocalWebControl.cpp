#include "LocalWebControl.h"

#include <ESP8266WiFi.h>
#include "WebPage.h"

LocalWebControl::LocalWebControl()
    : server_(80),
      state_{0, 0, cfg::DISPLAY_OFF_VALUE, cfg::DISPLAY_OFF_VALUE, false} {}

void LocalWebControl::begin() {
  dnsServer_.start(53, "*", WiFi.softAPIP());

  const auto sendPage = [this]() { server_.send_P(200, "text/html", PAGE_HTML); };
  server_.on("/", HTTP_GET, sendPage);
  // Captive-portal probes used by Android, iOS and Windows.
  server_.on("/generate_204", HTTP_GET, sendPage);
  server_.on("/hotspot-detect.html", HTTP_GET, sendPage);
  server_.on("/connecttest.txt", HTTP_GET, sendPage);
  server_.on("/ncsi.txt", HTTP_GET, sendPage);
  server_.onNotFound(sendPage);
  server_.on("/api/state", HTTP_GET, [this]() { sendState(); });
  server_.on("/api/press", HTTP_POST, [this]() { handlePress(); });
  server_.begin();
}

void LocalWebControl::update() {
  dnsServer_.processNextRequest();
  server_.handleClient();
}

bool LocalWebControl::poll(ControlCommand& command) {
  return commands_.pop(command);
}

void LocalWebControl::setState(const ScoreSnapshot& state) {
  state_ = state;
}

void LocalWebControl::handlePress() {
  if (!server_.hasArg("button") || !server_.hasArg("press")) {
    server_.send(400, "text/plain", "Missing button or press");
    return;
  }

  const int button = server_.arg("button").toInt();
  const int press = server_.arg("press").toInt();
  if (button < 0 || button >= CONTROL_BUTTON_COUNT ||
      press < static_cast<int>(PressType::Short) || press > static_cast<int>(PressType::Long)) {
    server_.send(400, "text/plain", "Invalid button or press");
    return;
  }

  commands_.push({static_cast<ControlButton>(button), static_cast<PressType>(press)});
  server_.send(202, "text/plain", "Accepted");
}

void LocalWebControl::sendState() {
  char json[96];
  snprintf(json, sizeof(json),
           "{\"scoreA\":%u,\"scoreB\":%u,\"setScoreA\":%u,\"setScoreB\":%u,\"universal\":%s}",
           state_.scoreA, state_.scoreB, state_.setScoreA, state_.setScoreB,
           state_.universalMode ? "true" : "false");
  server_.send(200, "application/json", json);
}
