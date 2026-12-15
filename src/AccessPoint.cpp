#include "AccessPoint.h"

#include <ESP8266WiFi.h>
extern "C" {
#include <user_interface.h>
}
#include "Config.h"

namespace access_point {
namespace {
constexpr char WIFI_PASSWORD[] = "Scoreboard24";
}

void begin() {
  WiFi.persistent(false);
  WiFi.mode(cfg::ENABLE_LOCAL_WEB ? WIFI_AP_STA : WIFI_STA);

  if (cfg::ENABLE_LOCAL_WEB) {
    String mac = WiFi.softAPmacAddress();
    mac.replace(":", "");
    const String ssid = String("Pickleball Scoreboard ") + mac.substring(mac.length() - 4);
    WiFi.softAP(ssid.c_str(), WIFI_PASSWORD, cfg::RADIO_CHANNEL);
  }

  // Keep the station disconnected and ESP-NOW on the configured channel.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  wifi_set_channel(cfg::RADIO_CHANNEL);
}
}
