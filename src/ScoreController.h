#pragma once

#include "ButtonInput.h"
#include "Controls.h"
#include "DisplayDriver.h"
#include "LocalWebControl.h"
#include "RemoteReceiver.h"
#include "ScoreModel.h"

// Turns presses from the local buttons, the paired remote and the web page into
// score changes, and keeps the display in sync.
class ScoreController {
public:
  ScoreController();

  void begin();
  void update();

private:
  enum class Mode : uint8_t {
    Pickleball,
    Universal
  };

  static constexpr uint8_t LOCAL_BUTTON_COUNT = 4;

  // Indexed by ControlButton (ScoreA, ScoreB, SetScoreA, SetScoreB).
  ButtonInput buttons_[LOCAL_BUTTON_COUNT];
  ScoreModel model_;
  DisplayDriver display_;
  RemoteReceiver remote_;
  LocalWebControl web_;

  Mode mode_ = Mode::Pickleball;
  bool suppressScoreButtons_ = false;
  bool pairingWindowShown_ = false;
  bool pairingFeedbackActive_ = false;
  uint32_t pairingFeedbackEndsAtMs_ = 0;

  ButtonInput& button(ControlButton id);
  void refreshDisplay();
  void updateLocalButtons();
  void updatePairingDisplay();

  // source is the local button that produced the press, or nullptr for remote and web.
  void applyPress(ControlButton button, PressType press, const ButtonInput* source);
  void applyScorePress(Side side, PressType press);
  void applySetScorePress(Side side, PressType press);
  void applyPostDisplayHold(PressType press, const ButtonInput& source);
  void toggleMode();
};
