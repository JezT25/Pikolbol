#include "Battery.h"
#include "Buttons.h"
#include "Config.h"
#include "Radio.h"

namespace {
bool pairRequestSent = false;
uint32_t lastPairRequestAtMs = 0;
uint32_t lastUserActivityAtMs = 0;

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
  lastUserActivityAtMs = millis();
}

void loop() {
  uint32_t now = millis();
  uint8_t pressedMask = buttons::rawPressedMask();
  if (pressedMask != 0) {
    lastUserActivityAtMs = now;
  }

  if (pressedMask != 0 && !radio::isOn()) {
    radio::start();
    now = millis();
    buttons::registerWakePress(pressedMask, now);
  }

  buttons::poll(now, onButtonReleased);
  updatePairing(now);
  radio::update(now, pressedMask != 0);
  battery::update(now);

  // Do not sleep until queued commands have been acknowledged and the radio is off.
  if (config::REMOTE_IDLE_SLEEP_TIMEOUT_MS > 0 &&
      pressedMask == 0 &&
      radio::readyForLightSleep() &&
      now - lastUserActivityAtMs >= config::REMOTE_IDLE_SLEEP_TIMEOUT_MS) {
    radio::sleepUntilButtonPress();

    // The CPU resumes here when any configured button GPIO is pulled LOW.
    now = millis();
    pressedMask = buttons::rawPressedMask();
    lastUserActivityAtMs = now;
    radio::start();
    if (pressedMask != 0) {
      buttons::registerWakePress(pressedMask, now);
    }
  }

  delay(config::LOOP_INTERVAL_MS);
}
