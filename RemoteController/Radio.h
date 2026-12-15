#pragma once

#include <Arduino.h>
#include "Protocol.h"

namespace radio {
// Loads the saved pairing and starts the radio.
void begin();

bool isOn();
void start();

// True only after the radio is off and no command is waiting for acknowledgement.
bool readyForLightSleep();

// Suspend the CPU until any existing active-low button GPIO is pressed.
void sleepUntilButtonPress();

// Call every loop. Resends unacknowledged commands, completes pairing when the
// scoreboard replies, and switches the radio off after it has been idle (no
// button down, nothing waiting to be sent) for RADIO_IDLE_TIMEOUT_MS.
void update(uint32_t now, bool buttonDown);

// Queues a command; it is resent until the scoreboard acknowledges it.
void sendCommand(uint8_t button, PressType press);

// Starts a new pairing attempt. Call once when the pairing hold begins, then
// sendPairRequest() repeatedly while it continues.
void beginPairing();
void sendPairRequest(uint32_t now);
}
