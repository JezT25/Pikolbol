#include "src/ScoreController.h"

ScoreController controller;

void setup() {
  controller.begin();
}

void loop() {
  controller.update();
}
