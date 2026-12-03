#pragma once

#include <Arduino.h>
#include "Config.h"

class DisplayDriver {
public:
  void begin();

  // Draw complete scoreboard state.
  void drawAll(uint8_t scoreA, uint8_t scoreB, uint8_t setScoreA, uint8_t setScoreB);
  void showPairingMode();
  void showPairingComplete();

  // Post-action hold behavior from the specification.
  void holdShortPress();
  void holdMediumPress();
  void holdTriplePress();
  void holdLongPressFeedback();
  void holdUntilReleased(uint8_t releasePin, bool analogRelease = false);
  void startupTone();

private:
  void setDataBus(uint8_t value);
  void setDecoder(uint8_t decoderValue);
  void pushDigit(uint8_t decoderValue, uint8_t digitValue);
  void setLatchHighIdle();
};
