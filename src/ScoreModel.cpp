#include "ScoreModel.h"

namespace {
uint8_t index(Side side) {
  return side == Side::A ? 0 : 1;
}

Side other(Side side) {
  return side == Side::A ? Side::B : Side::A;
}
}

void ScoreModel::reset() {
  scores_[0] = 0;
  scores_[1] = 0;
  resetPickleballSetScore();
}

uint8_t ScoreModel::score(Side side) const { return scores_[index(side)]; }
uint8_t ScoreModel::setScore(Side side) const { return setScores_[index(side)]; }

void ScoreModel::incrementScore(Side side) {
  uint8_t& value = scores_[index(side)];
  if (value < cfg::SCORE_MAX) {
    ++value;
  }
}

void ScoreModel::decrementScore(Side side) {
  uint8_t& value = scores_[index(side)];
  if (value > cfg::SCORE_MIN) {
    --value;
  }
}

void ScoreModel::resetScore(Side side) { scores_[index(side)] = 0; }

// A blank set score becomes 0 on the first press in either direction.
void ScoreModel::incrementSetScore(Side side) {
  uint8_t& value = setScores_[index(side)];
  if (value >= cfg::DISPLAY_OFF_VALUE) {
    value = cfg::SET_SCORE_MIN;
  } else if (value < cfg::SET_SCORE_MAX) {
    ++value;
  }
}

void ScoreModel::decrementSetScore(Side side) {
  uint8_t& value = setScores_[index(side)];
  if (value >= cfg::DISPLAY_OFF_VALUE) {
    value = cfg::SET_SCORE_MIN;
  } else if (value > cfg::SET_SCORE_MIN) {
    --value;
  }
}

void ScoreModel::resetSetScore(Side side) { setScores_[index(side)] = cfg::SET_SCORE_MIN; }

void ScoreModel::advancePickleballSetScore(Side initialSide) {
  if (!pickleballSetStarted_) {
    pickleballSetStarted_ = true;
    pickleballSetSide_ = initialSide;
    pickleballSetValue_ = 2;
  } else if (pickleballSetValue_ == 1) {
    pickleballSetValue_ = 2;
  } else {
    pickleballSetSide_ = other(pickleballSetSide_);
    pickleballSetValue_ = 1;
  }

  setScores_[index(pickleballSetSide_)] = pickleballSetValue_;
  setScores_[index(other(pickleballSetSide_))] = cfg::DISPLAY_OFF_VALUE;
}

void ScoreModel::resetPickleballSetScore() {
  setScores_[0] = cfg::DISPLAY_OFF_VALUE;
  setScores_[1] = cfg::DISPLAY_OFF_VALUE;
  pickleballSetStarted_ = false;
  pickleballSetSide_ = Side::A;
  pickleballSetValue_ = 2;
}
