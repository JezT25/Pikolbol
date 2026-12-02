#pragma once

// Wi-Fi setup shared by the web page and ESP-NOW: both run on the scoreboard's
// access point, so they must use the same radio channel (cfg::RADIO_CHANNEL).
namespace access_point {
void begin();
}
