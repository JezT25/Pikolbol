#include "ScoreController.h"

#include "AccessPoint.h"

namespace {
constexpr uint32_t PAIRING_FEEDBACK_MS = 1500;

ButtonInput makeButton(uint8_t pin, bool analog = false) {
  return ButtonInput(
      pin, analog, cfg::DIGITAL_SWITCH_USE_INTERNAL_PULLUP, cfg::DIGITAL_SWITCH_ACTIVE_LOW);
}

Side sideOf(ControlButton button) {
  return (button == ControlButton::ScoreA || button == ControlButton::SetScoreA) ? Side::A : Side::B;
}
}

ScoreController::ScoreController()
    : buttons_{
          makeButton(cfg::SCORE_SWITCH_A_PIN),
          makeButton(cfg::SCORE_SWITCH_B_PIN),
          makeButton(cfg::SET_SCORE_SWITCH_A_PIN, cfg::SET_SCORE_A_USE_ANALOG),
          makeButton(cfg::SET_SCORE_SWITCH_B_PIN)} {}

ButtonInput& ScoreController::button(ControlButton id) {
  return buttons_[static_cast<uint8_t>(id)];
}

void ScoreController::begin() {
  display_.begin();
  access_point::begin();
  if (cfg::ENABLE_LOCAL_WEB) {
    web_.begin();
  }
  remote_.begin();

  for (ButtonInput& input : buttons_) {
    input.begin();
  }

  // Holding both set-score switches at power-up selects universal mode.
  mode_ = (button(ControlButton::SetScoreA).isPressed() && button(ControlButton::SetScoreB).isPressed())
      ? Mode::Universal
      : Mode::Pickleball;

  model_.reset();
  refreshDisplay();
}

void ScoreController::update() {
  if (cfg::ENABLE_LOCAL_WEB) {
    web_.update();
  }

  ControlCommand command;
  if (cfg::ENABLE_LOCAL_WEB) {
    while (web_.poll(command)) {
      applyPress(command.button, command.press, nullptr);
    }
  }

  // Poll and debounce the local buttons before evaluating the pairing gesture.
  // A brief raw GPIO fluctuation must not restart the five-second timer.
  PressType localPresses[LOCAL_BUTTON_COUNT];
  for (uint8_t i = 0; i < LOCAL_BUTTON_COUNT; ++i) {
    localPresses[i] = buttons_[i].poll();
  }

  // Holding both debounced score buttons opens the remote pairing window.
  const bool pairingGesture =
      button(ControlButton::ScoreA).isStablePressed() &&
      button(ControlButton::ScoreB).isStablePressed();
  if (pairingGesture) {
    suppressScoreButtons_ = true;
  }
  remote_.update(pairingGesture);
  while (remote_.poll(command)) {
    applyPress(command.button, command.press, nullptr);
  }

  updateLocalButtons(localPresses);
  updatePairingDisplay();

  if (cfg::ENABLE_LOCAL_WEB) {
    web_.setState({model_.score(Side::A), model_.score(Side::B),
                   model_.setScore(Side::A), model_.setScore(Side::B),
                   mode_ == Mode::Universal});
  }
}

void ScoreController::updateLocalButtons(const PressType* presses) {

  // The pairing gesture must not also count as score presses.
  const uint8_t firstSetButton = static_cast<uint8_t>(ControlButton::SetScoreA);
  if (!suppressScoreButtons_) {
    for (uint8_t i = 0; i < firstSetButton; ++i) {
      applyPress(static_cast<ControlButton>(i), presses[i], &buttons_[i]);
    }
  }
  if (!button(ControlButton::ScoreA).isStablePressed() &&
      !button(ControlButton::ScoreB).isStablePressed()) {
    suppressScoreButtons_ = false;
  }
  for (uint8_t i = firstSetButton; i < LOCAL_BUTTON_COUNT; ++i) {
    applyPress(static_cast<ControlButton>(i), presses[i], &buttons_[i]);
  }
}

void ScoreController::updatePairingDisplay() {
  const bool pairingComplete = remote_.consumePairingComplete();
  const bool windowOpen = remote_.isPairingWindowOpen();
  if (windowOpen != pairingWindowShown_) {
    pairingWindowShown_ = windowOpen;
    if (!pairingComplete && !pairingFeedbackActive_) {
      refreshDisplay();
    }
  }

  if (pairingComplete) {
    display_.showPairingComplete();
    pairingFeedbackActive_ = true;
    pairingFeedbackEndsAtMs_ = millis() + PAIRING_FEEDBACK_MS;
  }

  if (pairingFeedbackActive_ && static_cast<int32_t>(millis() - pairingFeedbackEndsAtMs_) >= 0) {
    pairingFeedbackActive_ = false;
    refreshDisplay();
  }
}

void ScoreController::refreshDisplay() {
  if (pairingFeedbackActive_) {
    display_.showPairingComplete();
  } else if (remote_.isPairingWindowOpen()) {
    display_.showPairingMode();
  } else {
    display_.drawAll(model_.score(Side::A), model_.score(Side::B),
                     model_.setScore(Side::A), model_.setScore(Side::B));
  }
}

void ScoreController::applyPress(ControlButton button, PressType press, const ButtonInput* source) {
  if (press == PressType::None) {
    return;
  }

  if (button == ControlButton::Mode) {
    if (press == PressType::Short) {
      toggleMode();
      display_.holdMediumPress();
    }
    return;
  }

  const Side side = sideOf(button);
  const bool isSetScore = button == ControlButton::SetScoreA || button == ControlButton::SetScoreB;
  if (isSetScore) {
    applySetScorePress(side, press);
  } else {
    applyScorePress(side, press);
  }
  refreshDisplay();

  // Pickleball set presses get a short confirmation beep. All other presses
  // use the standard local or remote feedback behavior.
  const bool pickleballSetPress = isSetScore && mode_ == Mode::Pickleball;
  if (pickleballSetPress) {
    display_.holdShortPress();
  } else if (source != nullptr) {
    applyPostDisplayHold(press, *source);
  } else if (press == PressType::Short) {
    display_.holdShortPress();
  } else if (press == PressType::Medium) {
    display_.holdMediumPress();
  } else if (press == PressType::Long) {
    display_.holdLongPressFeedback();
  }
}

void ScoreController::applyScorePress(Side side, PressType press) {
  if (press == PressType::Short) {
    model_.incrementScore(side);
  } else if (press == PressType::Medium) {
    model_.decrementScore(side);
  } else {
    model_.resetScore(side);
  }
}

void ScoreController::applySetScorePress(Side side, PressType press) {
  if (mode_ == Mode::Pickleball) {
    // Any press advances the display; holding for over 3 seconds clears it for the next game.
    if (press == PressType::Long) {
      model_.resetPickleballSetScore();
    } else {
      model_.advancePickleballSetScore(side);
    }
  } else if (press == PressType::Short) {
    model_.incrementSetScore(side);
  } else if (press == PressType::Medium) {
    model_.decrementSetScore(side);
  } else {
    model_.resetSetScore(side);
  }
}

void ScoreController::applyPostDisplayHold(PressType press, const ButtonInput& source) {
  if (press == PressType::Short) {
    display_.holdShortPress();
  } else if (press == PressType::Medium) {
    display_.holdMediumPress();
  } else if (press == PressType::Long) {
    display_.holdUntilReleased(source.pin(), source.isAnalogMode());
  }
}

void ScoreController::toggleMode() {
  mode_ = mode_ == Mode::Pickleball ? Mode::Universal : Mode::Pickleball;
}
