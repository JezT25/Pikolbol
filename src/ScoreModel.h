#pragma once

#include <Arduino.h>
#include "Config.h"

enum class Side : uint8_t {
  A,
  B
};

struct ScoreSnapshot {
  uint8_t scoreA;
  uint8_t scoreB;
  uint8_t setScoreA;
  uint8_t setScoreB;
  bool universalMode;
};

class ScoreModel {
public:
  void reset();

  uint8_t score(Side side) const;
  uint8_t setScore(Side side) const;

  void incrementScore(Side side);
  void decrementScore(Side side);
  void resetScore(Side side);

  // Universal mode set scores: 0 to SET_SCORE_MAX, where DISPLAY_OFF_VALUE is blank.
  void incrementSetScore(Side side);
  void decrementSetScore(Side side);
  void resetSetScore(Side side);

  // Pickleball mode set display: cycles 2, 1, then the same on the other side.
  void advancePickleballSetScore(Side initialSide);
  void resetPickleballSetScore();

private:
  uint8_t scores_[2] = {0, 0};
  uint8_t setScores_[2] = {cfg::DISPLAY_OFF_VALUE, cfg::DISPLAY_OFF_VALUE};
  bool pickleballSetStarted_ = false;
  Side pickleballSetSide_ = Side::A;
  uint8_t pickleballSetValue_ = 2;
};
