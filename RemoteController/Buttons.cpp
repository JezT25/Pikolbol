#include "Buttons.h"

#include "Config.h"

namespace buttons {
namespace {
struct State {
  bool stablePressed = false;
  bool lastRawPressed = false;
  uint32_t rawChangedAtMs = 0;
  uint32_t pressedAtMs = 0;
};

State states[config::BUTTON_COUNT];
}

void begin() {
  for (uint8_t i = 0; i < config::BUTTON_COUNT; ++i) {
    pinMode(config::BUTTON_PINS[i], INPUT_PULLUP);
  }
}

uint8_t rawPressedMask() {
  uint8_t mask = 0;
  for (uint8_t i = 0; i < config::BUTTON_COUNT; ++i) {
    if (digitalRead(config::BUTTON_PINS[i]) == LOW) {
      mask |= 1 << i;
    }
  }
  return mask;
}

void registerWakePress(uint8_t pressedMask, uint32_t pressedAtMs) {
  for (uint8_t i = 0; i < config::BUTTON_COUNT; ++i) {
    State& state = states[i];
    if ((pressedMask & (1 << i)) && !state.stablePressed) {
      state.stablePressed = true;
      state.lastRawPressed = true;
      state.rawChangedAtMs = pressedAtMs;
      state.pressedAtMs = pressedAtMs;
    }
  }
}

void poll(uint32_t now, ReleaseHandler onRelease) {
  for (uint8_t i = 0; i < config::BUTTON_COUNT; ++i) {
    State& state = states[i];
    const bool rawPressed = digitalRead(config::BUTTON_PINS[i]) == LOW;
    if (rawPressed != state.lastRawPressed) {
      state.lastRawPressed = rawPressed;
      state.rawChangedAtMs = now;
    }
    if (now - state.rawChangedAtMs < config::DEBOUNCE_MS || rawPressed == state.stablePressed) {
      continue;
    }

    state.stablePressed = rawPressed;
    if (rawPressed) {
      state.pressedAtMs = now;
    } else {
      onRelease(i, now - state.pressedAtMs);
    }
  }
}

uint32_t heldMs(uint8_t index, uint32_t now) {
  const State& state = states[index];
  return state.stablePressed ? now - state.pressedAtMs : 0;
}

PressType classify(uint32_t heldMs) {
  if (heldMs < config::SHORT_PRESS_MAX_MS) {
    return PressType::Short;
  }
  return heldMs <= config::MEDIUM_PRESS_MAX_MS ? PressType::Medium : PressType::Long;
}
}
