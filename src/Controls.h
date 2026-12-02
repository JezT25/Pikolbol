#pragma once

#include <Arduino.h>

enum class PressType : uint8_t {
  None,
  Short,
  Medium,
  Long
};

// Values match the button numbers sent by the remote and the web page.
enum class ControlButton : uint8_t {
  ScoreA = 0,
  ScoreB = 1,
  SetScoreA = 2,
  SetScoreB = 3,
  Mode = 4
};

constexpr uint8_t CONTROL_BUTTON_COUNT = 5;

struct ControlCommand {
  ControlButton button;
  PressType press;
};
