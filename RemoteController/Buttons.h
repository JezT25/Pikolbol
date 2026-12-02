#pragma once

#include <Arduino.h>
#include "Protocol.h"

namespace buttons {
using ReleaseHandler = void (*)(uint8_t index, uint32_t heldMs);

void begin();

// Bit n is set while button n is physically down (no debouncing).
uint8_t rawPressedMask();

// Treat the buttons that woke the radio as already debounced, so a quick tap
// is not lost while the radio starts.
void registerWakePress(uint8_t pressedMask, uint32_t pressedAtMs);

// Debounces all buttons and calls onRelease once for each completed press.
void poll(uint32_t now, ReleaseHandler onRelease);

// How long the button has been held down, or 0 if it is not pressed.
uint32_t heldMs(uint8_t index, uint32_t now);

PressType classify(uint32_t heldMs);
}
