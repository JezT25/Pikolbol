#include "ButtonInput.h"

ButtonInput::ButtonInput(uint8_t pin, bool analogMode, bool useInternalPullup, bool activeLow)
    : pin_(pin),
      analogMode_(analogMode),
      useInternalPullup_(useInternalPullup),
      activeLow_(activeLow),
      lastRawState_(HIGH),
      stablePressed_(false),
      longPressFired_(false),
      lastDebounceAtMs_(0),
      pressedAtMs_(0),
      analogPressed_(false),
      analogSampled_(false),
      lastAnalogReadAtMs_(0) {}

void ButtonInput::begin() {
  if (!analogMode_) {
    pinMode(pin_, useInternalPullup_ ? INPUT_PULLUP : INPUT);
  }
  lastRawState_ = readPressedRaw();
  stablePressed_ = lastRawState_;
  pressedAtMs_ = millis();
}

bool ButtonInput::readPressedRaw() const {
  if (analogMode_) {
    // analogRead() briefly shuts down the ESP8266 radio, so reading it on every
    // loop pass starves Wi-Fi/ESP-NOW reception. Sample at a limited rate.
    const unsigned long now = millis();
    if (!analogSampled_ || (now - lastAnalogReadAtMs_) >= cfg::ANALOG_SAMPLE_INTERVAL_MS) {
      analogPressed_ = analogRead(pin_) <= cfg::ANALOG_BUTTON_PRESSED_THRESHOLD;
      lastAnalogReadAtMs_ = now;
      analogSampled_ = true;
    }
    return analogPressed_;
  }
  const int rawLevel = digitalRead(pin_);
  return activeLow_ ? (rawLevel == LOW) : (rawLevel == HIGH);
}

PressType ButtonInput::poll() {
  const bool rawPressed = readPressedRaw();

  if (rawPressed != lastRawState_) {
    lastDebounceAtMs_ = millis();
    lastRawState_ = rawPressed;
  }

  if ((millis() - lastDebounceAtMs_) < cfg::DEBOUNCE_MS) {
    return PressType::None;
  }

  if (rawPressed && !stablePressed_) {
    stablePressed_ = true;
    longPressFired_ = false;
    pressedAtMs_ = millis();
    return PressType::None;
  }

  if (rawPressed && stablePressed_ && !longPressFired_) {
    const unsigned long heldMs = millis() - pressedAtMs_;
    if (heldMs >= cfg::LONG_PRESS_MIN_MS) {
      longPressFired_ = true;
      return PressType::Long;
    }
  }

  if (!rawPressed && stablePressed_) {
    stablePressed_ = false;

    if (longPressFired_) {
      longPressFired_ = false;
      return PressType::None;
    }

    const unsigned long heldMs = millis() - pressedAtMs_;

    if (heldMs >= cfg::SHORT_PRESS_MAX_MS) {
      return PressType::Medium;
    }
    return PressType::Short;
  }

  return PressType::None;
}

bool ButtonInput::isPressed() const {
  return readPressedRaw();
}

uint8_t ButtonInput::pin() const {
  return pin_;
}

bool ButtonInput::isAnalogMode() const {
  return analogMode_;
}
