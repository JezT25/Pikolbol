#pragma once

#include <Arduino.h>

namespace config {
// Button order matches the scoreboard's button numbers.
constexpr uint8_t BUTTON_COUNT = 5;
const uint8_t BUTTON_PINS[BUTTON_COUNT] = {D1, D2, D5, D6, D7};  // score A, score B, set A, set B, mode
constexpr uint8_t MODE_BUTTON_INDEX = 4;
constexpr uint8_t BATTERY_LED_PIN = D0;

constexpr uint16_t DEBOUNCE_MS = 30;
constexpr uint32_t SHORT_PRESS_MAX_MS = 500;
constexpr uint32_t MEDIUM_PRESS_MAX_MS = 3000;
constexpr uint8_t LOOP_INTERVAL_MS = 5;

constexpr uint32_t PAIR_HOLD_MS = 5000;
constexpr uint32_t PAIR_SEND_INTERVAL_MS = 500;
// A pairing reply is only accepted this long after the last pairing request was sent.
constexpr uint32_t PAIR_REPLY_WINDOW_MS = 2000;

// Each command is resent until the scoreboard acknowledges it.
constexpr uint8_t COMMAND_QUEUE_SIZE = 4;
constexpr uint32_t COMMAND_RETRY_MS = 80;
constexpr uint8_t COMMAND_MAX_TRIES = 8;

// Must match cfg::RADIO_CHANNEL on the scoreboard.
constexpr uint8_t RADIO_CHANNEL = 1;
// The radio is switched off after 3 seconds without activity.
constexpr uint32_t RADIO_IDLE_TIMEOUT_MS = 3000;

// After this many idle minutes, suspend the CPU in forced light sleep.
// Any of the five existing active-low button inputs wakes the remote.
// Set to 0 to disable automatic light sleep.
constexpr uint16_t REMOTE_IDLE_SLEEP_TIMEOUT_MINUTES = 3;
constexpr uint32_t REMOTE_IDLE_SLEEP_TIMEOUT_MS =
    static_cast<uint32_t>(REMOTE_IDLE_SLEEP_TIMEOUT_MINUTES) * 60UL * 1000UL;

constexpr uint16_t BATTERY_SAMPLE_INTERVAL_MS = 500;
constexpr uint16_t BATTERY_SLOW_BLINK_MS = 1000;
constexpr uint16_t BATTERY_FAST_BLINK_MS = 200;
constexpr float BATTERY_ADC_MAX_VOLTS = 3.3f;
// Measured: 4.2 V battery -> 2.36 V at A0, 3.5 V -> 1.98 V, 3.4 V -> 1.94 V.
constexpr float BATTERY_DIVIDER_RATIO = 1.77f;
constexpr float BATTERY_STEADY_MIN_VOLTS = 3.6f;  // at or above: LED steady on
constexpr float BATTERY_SLOW_MIN_VOLTS = 3.3f;    // at or above: slow flash, below: fast flash
constexpr float BATTERY_HYSTERESIS_VOLTS = 0.05f;
constexpr float BATTERY_FILTER_ALPHA = 0.2f;
}
