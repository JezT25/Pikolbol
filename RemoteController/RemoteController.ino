#include "Battery.h"
#include "Buttons.h"
#include "Config.h"
#include "Radio.h"

namespace {
bool pairRequestSent = false;
uint32_t lastPairRequestAtMs = 0;

void onButtonReleased(uint8_t index, uint32_t heldMs) {
  const PressType press = buttons::classify(heldMs);
  // The mode button also starts pairing when held, so only a short tap is a command.
  if (index == config::MODE_BUTTON_INDEX && press != PressType::Short) {
    return;
  }
  radio::sendCommand(index, press);
}

// Holding the mode button repeats the pairing request until the scoreboard answers.
void updatePairing(uint32_t now) {
  if (buttons::heldMs(config::MODE_BUTTON_INDEX, now) < config::PAIR_HOLD_MS) {
    pairRequestSent = false;
    return;
  }
  if (!pairRequestSent || now - lastPairRequestAtMs >= config::PAIR_SEND_INTERVAL_MS) {
    if (!pairRequestSent) {
      radio::beginPairing();
    }
    pairRequestSent = true;
    lastPairRequestAtMs = now;
    radio::sendPairRequest(now);
  }
}
}

void setup() {
  buttons::begin();
  battery::begin();
  radio::begin();
}

void loop() {
  uint32_t now = millis();
  const uint8_t pressedMask = buttons::rawPressedMask();
  if (pressedMask != 0 && !radio::isOn()) {
    radio::start();
    now = millis();
    buttons::registerWakePress(pressedMask, now);
  }

  buttons::poll(now, onButtonReleased);
  updatePairing(now);
  radio::update(now, pressedMask != 0);
  battery::update(now);
  delay(config::LOOP_INTERVAL_MS);
}
