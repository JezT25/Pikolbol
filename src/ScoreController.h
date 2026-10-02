#pragma once

#include "ButtonInput.h"
#include "DisplayDriver.h"
#include "LocalWebControl.h"
#include "RemoteReceiver.h"
#include "ScoreModel.h"

class ScoreController {
public:
  static ScoreController& instance();

  void begin();
  void update();
  void applyRemoteCommand(uint8_t button, PressType press);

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
  RemoteReceiver remote_;
  LocalWebControl localWeb_;

  ScoreModel& model_;
  DisplayDriver& display_;
  ScoreboardMode mode_;
  bool suppressScoreButtons_;
  bool pairingModeDisplayed_;
  bool pairingFeedbackActive_;
  uint32_t pairingFeedbackUntilMs_;

  void refreshDisplay();

  void handleScoreAPress(PressType press, bool remote = false);
  void handleScoreBPress(PressType press, bool remote = false);
  void handleSetScoreAPress(PressType press, bool remote = false);
  void handleSetScoreBPress(PressType press, bool remote = false);
  void handlePickleballSetScorePress(PressType press, bool initialDisplayA);

  void applyPostDisplayHold(PressType press, const ButtonInput& sourceButton);
};
