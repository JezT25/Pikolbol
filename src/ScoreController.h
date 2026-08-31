#pragma once

#include "ButtonInput.h"
#include "DisplayDriver.h"
#include "ScoreModel.h"

class ScoreController {
public:
  static ScoreController& instance();

  void begin();
  void update();

private:
  enum class ScoreboardMode : uint8_t {
    Pickleball,
    Universal
  };

  ScoreController();

  ButtonInput scoreAButton_;
  ButtonInput scoreBButton_;
  ButtonInput setScoreAButton_;
  ButtonInput setScoreBButton_;

  ScoreModel& model_;
  DisplayDriver& display_;
  ScoreboardMode mode_;

  void refreshDisplay();

  void handleScoreAPress(PressType press);
  void handleScoreBPress(PressType press);
  void handleSetScoreAPress(PressType press);
  void handleSetScoreBPress(PressType press);
  void handlePickleballSetScorePress(PressType press, bool initialDisplayA);

  void applyPostDisplayHold(PressType press, const ButtonInput& sourceButton);
};
