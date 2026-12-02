#include "AccessPoint.h"

#include <ESP8266WiFi.h>
#include "Config.h"

namespace access_point {
namespace {
constexpr char WIFI_PASSWORD[] = "Scoreboard24";
}

void begin() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);

  String mac = WiFi.softAPmacAddress();
  mac.replace(":", "");
  const String ssid = String("Pickleball Scoreboard ") + mac.substring(mac.length() - 4);
  WiFi.softAP(ssid.c_str(), WIFI_PASSWORD, cfg::RADIO_CHANNEL);

  // The station side is unused; stop it from scanning and changing channels.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
}
}
