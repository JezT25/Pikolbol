#include "ScoreController.h"

ScoreController::ScoreController()
  : scoreAButton_(
      cfg::SCORE_SWITCH_A_PIN,
      false,
      cfg::DIGITAL_SWITCH_USE_INTERNAL_PULLUP,
      cfg::DIGITAL_SWITCH_ACTIVE_LOW),
    scoreBButton_(
      cfg::SCORE_SWITCH_B_PIN,
      false,
      cfg::DIGITAL_SWITCH_USE_INTERNAL_PULLUP,
      cfg::DIGITAL_SWITCH_ACTIVE_LOW),
    setScoreAButton_(
      cfg::SET_SCORE_SWITCH_A_PIN,
      cfg::SET_SCORE_A_USE_ANALOG,
      cfg::DIGITAL_SWITCH_USE_INTERNAL_PULLUP,
      cfg::DIGITAL_SWITCH_ACTIVE_LOW),
    setScoreBButton_(
      cfg::SET_SCORE_SWITCH_B_PIN,
      false,
      cfg::DIGITAL_SWITCH_USE_INTERNAL_PULLUP,
      cfg::DIGITAL_SWITCH_ACTIVE_LOW),
      model_(ScoreModel::instance()),
      display_(DisplayDriver::instance()),
      mode_(ScoreboardMode::Pickleball),
      suppressScoreButtons_(false),
      pairingModeDisplayed_(false),
      pairingFeedbackActive_(false),
      pairingFeedbackUntilMs_(0) {}

ScoreController& ScoreController::instance() {
  static ScoreController controller;
  return controller;
}

void ScoreController::begin() {
  display_.begin();
  localWeb_.begin();
  remote_.begin();

  scoreAButton_.begin();
  scoreBButton_.begin();
  setScoreAButton_.begin();
  setScoreBButton_.begin();

  mode_ = (setScoreAButton_.isPressed() && setScoreBButton_.isPressed())
      ? ScoreboardMode::Universal
      : ScoreboardMode::Pickleball;

  model_.resetPowerOnState();
  refreshDisplay();
}

void ScoreController::refreshDisplay() {
  if (pairingFeedbackActive_) {
    display_.showPairingComplete();
    return;
  }
  if (remote_.isPairingWindowOpen()) {
    display_.showPairingMode();
    return;
  }
  display_.drawAll(model_.scoreA(), model_.scoreB(), model_.setScoreA(), model_.setScoreB());
}

void ScoreController::applyPostDisplayHold(PressType press, const ButtonInput& sourceButton) {
  if (press == PressType::Short) {
    display_.holdShortPress();
  } else if (press == PressType::Medium) {
    display_.holdMediumPress();
  } else if (press == PressType::Long) {
    display_.holdUntilReleased(sourceButton.pin(), sourceButton.isAnalogMode());
  }
}

void ScoreController::handleScoreAPress(PressType press, bool remote) {
  if (press == PressType::Short) {
    model_.incrementScoreA();
  } else if (press == PressType::Medium) {
    model_.decrementScoreA();
  } else if (press == PressType::Long) {
    model_.resetScoreA();
  } else {
    return;
  }

  refreshDisplay();
  if (!remote) {
    applyPostDisplayHold(press, scoreAButton_);
  }
}

void ScoreController::handleScoreBPress(PressType press, bool remote) {
  if (press == PressType::Short) {
    model_.incrementScoreB();
  } else if (press == PressType::Medium) {
    model_.decrementScoreB();
  } else if (press == PressType::Long) {
    model_.resetScoreB();
  } else {
    return;
  }

  refreshDisplay();
  if (!remote) {
    applyPostDisplayHold(press, scoreBButton_);
  }
}

void ScoreController::handleSetScoreAPress(PressType press, bool remote) {
  if (mode_ == ScoreboardMode::Pickleball) {
    handlePickleballSetScorePress(press, true);
    return;
  }

  if (press == PressType::Short) {
    model_.incrementSetScoreA();
  } else if (press == PressType::Medium) {
    model_.decrementSetScoreA();
  } else if (press == PressType::Long) {
    model_.resetSetScoreA();
  } else {
    return;
  }

  refreshDisplay();
  if (!remote) {
    applyPostDisplayHold(press, setScoreAButton_);
  }
}

void ScoreController::handleSetScoreBPress(PressType press, bool remote) {
  if (mode_ == ScoreboardMode::Pickleball) {
    handlePickleballSetScorePress(press, false);
    return;
  }

  if (press == PressType::Short) {
    model_.incrementSetScoreB();
  } else if (press == PressType::Medium) {
    model_.decrementSetScoreB();
  } else if (press == PressType::Long) {
    model_.resetSetScoreB();
  } else {
    return;
  }

  refreshDisplay();
  if (!remote) {
    applyPostDisplayHold(press, setScoreBButton_);
  }
}

void ScoreController::handlePickleballSetScorePress(PressType press, bool initialDisplayA) {
  if (press == PressType::None) {
    return;
  }

  model_.advancePickleballSetScore(initialDisplayA);
  refreshDisplay();
}

void ScoreController::update() {
  localWeb_.update();

  RemoteCommand webCommand;
  while (localWeb_.poll(webCommand)) {
    applyRemoteCommand(webCommand.button, webCommand.press);
  }

  const bool bothScoreButtonsPressed = scoreAButton_.isPressed() && scoreBButton_.isPressed();
  if (bothScoreButtonsPressed) {
    suppressScoreButtons_ = true;
  }

  RemoteCommand command;
  while (remote_.poll(bothScoreButtonsPressed, command)) {
    applyRemoteCommand(command.button, command.press);
  }

  const PressType scoreAPress = scoreAButton_.poll();
  const PressType scoreBPress = scoreBButton_.poll();
  if (!suppressScoreButtons_) {
    handleScoreAPress(scoreAPress);
    handleScoreBPress(scoreBPress);
  }
  if (!scoreAButton_.isPressed() && !scoreBButton_.isPressed()) {
    suppressScoreButtons_ = false;
  }
  handleSetScoreAPress(setScoreAButton_.poll());
  handleSetScoreBPress(setScoreBButton_.poll());

  const bool pairingComplete = remote_.consumePairingComplete();
  const bool pairingWindowOpen = remote_.isPairingWindowOpen();
  if (pairingWindowOpen != pairingModeDisplayed_) {
    pairingModeDisplayed_ = pairingWindowOpen;
    if (!pairingComplete && !pairingFeedbackActive_) {
      refreshDisplay();
    }
  }

  if (pairingComplete) {
    display_.showPairingComplete();
    pairingFeedbackActive_ = true;
    pairingFeedbackUntilMs_ = millis() + 1500;
  }

  if (pairingFeedbackActive_ &&
      static_cast<int32_t>(millis() - pairingFeedbackUntilMs_) >= 0) {
    pairingFeedbackActive_ = false;
    refreshDisplay();
  }

  localWeb_.setScoreState(
      model_.scoreA(), model_.scoreB(), model_.setScoreA(), model_.setScoreB(),
      mode_ == ScoreboardMode::Universal);
}

void ScoreController::applyRemoteCommand(uint8_t button, PressType press) {
  if (button == 4) {
    if (press == PressType::Short) {
      mode_ = mode_ == ScoreboardMode::Pickleball
          ? ScoreboardMode::Universal
          : ScoreboardMode::Pickleball;
    }
    return;
  }

  if (button == 0) {
    handleScoreAPress(press, true);
  } else if (button == 1) {
    handleScoreBPress(press, true);
  } else if (button == 2) {
    handleSetScoreAPress(press, true);
  } else if (button == 3) {
    handleSetScoreBPress(press, true);
  }
}
