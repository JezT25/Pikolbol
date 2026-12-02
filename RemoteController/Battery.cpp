#include "Battery.h"

#include "Config.h"

namespace battery {
namespace {
enum class Level : uint8_t {
  Good,
  Low,
  Critical
};

bool sampled = false;
float volts = 0.0f;
Level level = Level::Good;
bool ledHigh = false;
uint32_t lastSampleAtMs = 0;
uint32_t lastBlinkAtMs = 0;

float readVolts() {
  const float adcVolts = analogRead(A0) * (config::BATTERY_ADC_MAX_VOLTS / 1023.0f);
  return adcVolts * config::BATTERY_DIVIDER_RATIO;
}

// Moving to a better level needs BATTERY_HYSTERESIS_VOLTS of margin so the LED
// does not flip modes while the voltage hovers at a threshold.
Level nextLevel(Level current, float v) {
  const float h = config::BATTERY_HYSTERESIS_VOLTS;
  if (v < config::BATTERY_SLOW_MIN_VOLTS) {
    return Level::Critical;
  }
  if (v < config::BATTERY_STEADY_MIN_VOLTS) {
    const bool stayCritical =
        current == Level::Critical && v < config::BATTERY_SLOW_MIN_VOLTS + h;
    return stayCritical ? Level::Critical : Level::Low;
  }
  const bool stayBelowGood =
      current != Level::Good && v < config::BATTERY_STEADY_MIN_VOLTS + h;
  return stayBelowGood ? Level::Low : Level::Good;
}

void setLed(bool high) {
  ledHigh = high;
  digitalWrite(config::BATTERY_LED_PIN, high ? HIGH : LOW);
}
}

void begin() {
  pinMode(config::BATTERY_LED_PIN, OUTPUT);
  digitalWrite(config::BATTERY_LED_PIN, LOW);
}

void update(uint32_t now) {
  // analogRead() briefly shuts down the ESP8266 radio, so sample it sparingly
  // to keep ESP-NOW transmit/receive working.
  if (!sampled || now - lastSampleAtMs >= config::BATTERY_SAMPLE_INTERVAL_MS) {
    const float sample = readVolts();
    lastSampleAtMs = now;
    volts = sampled ? volts + config::BATTERY_FILTER_ALPHA * (sample - volts) : sample;
    sampled = true;
    level = nextLevel(level, volts);
  }

  if (level == Level::Good) {
    setLed(true);
    return;
  }

  const uint16_t interval = level == Level::Low
      ? config::BATTERY_SLOW_BLINK_MS
      : config::BATTERY_FAST_BLINK_MS;
  if (now - lastBlinkAtMs >= interval) {
    lastBlinkAtMs = now;
    setLed(!ledHigh);
  }
}
}
