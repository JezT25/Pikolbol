# Pickleball Scoreboard (NodeMCU V3)

Professional, modular Arduino firmware for a multiplexed 7-segment pickleball scoreboard.

## Pin Map Used by Firmware

- Data bus: D0, D1, D2, D3
- 4028 decoder select bits: D8 (bit1/A), D9 (bit2/B), D10 (bit4/C)
- Latch or trigger pin: D4
- Switches: D5 score A, D6 score B, A0 set A, D7 set B

Note: Set-A on A0 is read as an analog input. If your resistor network is different, tune ANALOG_BUTTON_PRESSED_THRESHOLD in src/Config.h.

Digital switch wiring mode is configurable in src/Config.h:

- DIGITAL_SWITCH_USE_INTERNAL_PULLUP = true and DIGITAL_SWITCH_ACTIVE_LOW = true:
	switch connects pin to GND when pressed (recommended for digital switch inputs)
- DIGITAL_SWITCH_USE_INTERNAL_PULLUP = false and DIGITAL_SWITCH_ACTIVE_LOW = false:
	switch drives HIGH when pressed and uses external pull-down

## Project Architecture

Scoreboard firmware (`PickleballScoreboard.ino` plus `src/`):

- PickleballScoreboard.ino: Arduino entrypoint (setup, loop)
- src/Config.h: pin mapping, timing constants, decoder map, limits, radio channel
- src/Controls.h: shared press types and button numbering used by every input source
- src/ScoreController.*: turns local, remote and web presses into score changes and updates the display
- src/ScoreModel.*: scoreboard state and bounded updates
- src/DisplayDriver.*: data bus and latch protocol implementation
- src/ButtonInput.*: debounced input with short or medium or long press classification
- src/AccessPoint.*: Wi-Fi access point setup shared by the web page and ESP-NOW
- src/LocalWebControl.*, src/WebPage.h: captive-portal web controller and its page
- src/RemoteReceiver.*, src/RemoteProtocol.h: ESP-NOW receiver, pairing and the packet format
- src/RingQueue.h: small queue used to hand commands from callbacks to the main loop

Remote firmware (`RemoteController/`, a separate sketch):

- RemoteController.ino: setup, loop and pairing hold logic
- Config.h: pins, timings and battery thresholds
- Protocol.h: ESP-NOW packet format (must match the scoreboard's `src/RemoteProtocol.h`)
- Buttons.*: debouncing and press classification
- Radio.*: ESP-NOW, saved pairing and radio power saving
- Battery.*: battery voltage monitor and status LED

## Functional Behavior

- Power-on defaults:
- score_A = 0
- score_B = 0
- set_score_A = OFF (data value >= 10)
- set_score_B = OFF (data value >= 10)
- Startup mode selection:
- Default mode is pickleball mode
- Hold both set-score switches during power-up or reboot to use universal scoreboard mode
- score_A and score_B start at 0 in both modes
- set_score_A and set_score_B start OFF in both modes
- Score press behavior:
- Press under 0.5 second: increment
- Press 0.5 second or longer and under 3 seconds: decrement
- Press 3 seconds or longer: reset to 0
- Post-update D4 behavior:
- Short press: LOW 150 ms then HIGH
- Medium press: LOW 150 ms, HIGH 150 ms, LOW 150 ms, then HIGH
- Long press: LOW until release, then HIGH
- Pickleball set-score behavior:
- The first set-score press displays 2 on the pressed side and blanks the other side
- Later set-score presses advance the active display through the alternating sequence 1, 2, then the opposite side 1, 2
- Holding either set-score switch for 3 seconds or longer clears both set displays for the next game
- Universal set-score behavior:
- Set-score switches use the same short, medium, and long press behavior as score switches
- Value bounds:
- score_A and score_B: 0 to 99
- set_score_A and set_score_B in universal mode: 0 to 10, where 10 displays off

## Buzzer Feedback

- The buzzer shares D4 with the display latch.
- Power-up: ascending 600 Hz, 900 Hz, and 1200 Hz startup tones.
- Short press: one 150 ms beep.
- Medium press: two 150 ms beeps.
- Long local press: buzzer stays active until the physical button is released.
- Remote long press: 300 ms beep.
- Pickleball set-score press: one short beep.
- Mode change: two-beep feedback.
- Pairing started: two-beep feedback.
- Pairing completed: three-beep feedback.

Because D4 is shared by the buzzer and display latch, normal display updates
continue to use D4 as the latch signal. The startup pitch sequence runs before
normal display operation begins.

## ESP-NOW Remote Controller

The standalone remote firmware is in `RemoteController/RemoteController.ino`.
Flash it to a second NodeMCU using the same ESP8266 board package and NodeMCU
board selection. The scoreboard and remote are two separate sketches and must
be uploaded to their respective NodeMCU boards. The remote button assignments
are:

- D1: score A
- D2: score B
- D5: set score A
- D6: set score B
- D7: operating mode (short press toggles pickleball/universal mode)
- D0: battery-status output
- A0: battery voltage sense

Wire each button between its pin and GND. Measure the battery through an
external voltage divider; the default firmware assumes the measured divider
ratio of about 1.77 (4.2 V at the battery reads about 2.36 V at A0) for a
single-cell Li-ion battery. Never connect
a battery directly to A0. Wire the divider with battery positive to the upper
resistor network, the midpoint to A0, and the
lower resistor to GND. Connect NodeMCU and battery grounds together. Confirm
that the divider output stays below the A0 maximum for your specific board.
Adjust `BATTERY_DIVIDER_RATIO`, `BATTERY_STEADY_MIN_VOLTS`, and
`BATTERY_SLOW_MIN_VOLTS` in `RemoteController/Config.h` to match the battery and divider.
The D0 output is HIGH continuously at 3.6 V or above, blinks slowly from 3.3 V
up to 3.6 V, and blinks quickly below 3.3 V. The reading is smoothed and uses
`BATTERY_HYSTERESIS_VOLTS` so the LED does not flip modes at a threshold. For a
status
LED, wire D0 through a current-limiting resistor to the LED and then GND; D0 is
a logic output, not a power supply for a buzzer or other load.

To save battery, the remote switches its radio off after 3 seconds without
button activity (`RADIO_IDLE_TIMEOUT_MS`). After a further idle period set by
`REMOTE_IDLE_SLEEP_TIMEOUT_MINUTES` (3 minutes by default; 0 disables it), the
CPU enters forced light sleep. Any of the five existing active-low button inputs
wakes the remote, with no rewiring; the button press that wakes it is retained
and sent normally. This is light sleep, not ESP8266 deep sleep: timed deep-sleep
wake requires GPIO16 connected to RST, and deep sleep cannot wake directly from
these buttons without extra hardware.

To pair, hold the scoreboard's local score-A and score-B buttons together for
five seconds to open a 60-second pairing window. During that window, hold the
remote's mode button for at least five seconds. The remote repeats the pairing
request until the scoreboard answers. The scoreboard replies with a random
pairing ID that both sides store in flash, so the pairing survives power cycles.
Every later packet carries that ID, so a remote only controls the scoreboard it
paired with, and the remote only accepts a pairing reply to its own request.
Each remote command is acknowledged by the scoreboard and resent for up to
about 0.6 seconds until it is, so a dropped packet does not lose a score press.
After updating from older firmware, pair the remote again.

The remote's four score buttons use
the same short (<0.5 s), medium (0.5-3 s), and long (>3 s) actions as the
scoreboard; set-score actions retain their pickleball-mode behavior. The
scoreboard displays `1111` across the four score digits while pairing is open.
When it accepts a remote, it briefly displays `8888`, then restores the current
scores. If pairing times out, the normal scores return. The display interface
is BCD-based, so pairing feedback uses digits rather than spelling letters.

## Local Wi-Fi Controls

The scoreboard also starts a WPA2-protected local access point while ESP-NOW
remains active, so you can use the paired remote, a phone, or both. Connect a
phone to `Pickleball Scoreboard ` followed by the
last four characters of the scoreboard's Wi-Fi MAC address. The shared Wi-Fi
password is `Scoreboard24`. Most phones open the control page automatically;
otherwise browse to `http://192.168.4.1` while connected.

The page mirrors the current score and provides touch controls for both scores,
set scores, and mode switching. Tap a score button to increment, hold it for
0.5 to 3 seconds to decrement, or hold it for over 3 seconds to reset. In
pickleball mode, each set-score press advances the set display, and
holding either set button for over 3 seconds clears it for the next game. The set
buttons follow the active scoreboard mode. Web and ESP-NOW inputs use the same
score controller, and the access point uses Wi-Fi channel 1 (`cfg::RADIO_CHANNEL`)
so it matches the ESP-NOW radio channel.

For a scoreboard battery test without the hotspot and phone web page, set
`ENABLE_LOCAL_WEB = false` in `src/Config.h`. ESP-NOW remote control remains
active on the configured channel. Set it back to `true` to restore the hotspot.

## Display Protocol (Per Digit)

1. Keep D4 HIGH as idle.
2. Set data bus D0-D3 with desired BCD value.
3. Set decoder select bits on D8, D9, D10.
4. Pull D4 LOW for 1 ms.
5. Return D4 HIGH.

Decoder values:

- 001: set_score_A
- 010: score_B ones
- 011: score_A ones
- 100: score_A tens
- 101: set_score_B
- 111: score_B tens

OFF digit rule:

- Any value >= 10 on data bus blanks that digit.

## Very Detailed Flashing and Run Instructions

### 1. Hardware Checklist Before Connecting USB

1. Confirm board is NodeMCU V3 (ESP8266 based).
2. Confirm USB data cable is used (not charge-only cable).
3. Confirm shared ground between NodeMCU and display-driver hardware.
4. Confirm 4028 decoder and display power rails are correct for your hardware design.
5. Confirm the pin map above matches your physical wiring exactly.
6. Prepare two NodeMCU boards: one for the scoreboard and one for the remote.
7. Keep the boards disconnected from high-current loads while first flashing.

### 2. Install USB Driver (Windows)

1. Plug NodeMCU into USB.
2. Open Device Manager.
3. Check Ports (COM and LPT).
4. If board is not recognized, install the matching USB-UART driver:
5. CH340 driver if your board uses CH340.
6. CP210x driver if your board uses Silicon Labs interface.
7. Reconnect board and note COM port number, for example COM5.

### 3. Install Arduino IDE and ESP8266 Board Package

1. Install Arduino IDE 2.x.
2. Open File > Preferences.
3. In Additional boards manager URLs add:
4. http://arduino.esp8266.com/stable/package_esp8266com_index.json
5. Open Tools > Board > Boards Manager.
6. Search for esp8266 by ESP8266 Community.
7. Install latest stable version.

### 4. Open the Project

1. Open Arduino IDE.
2. Open folder containing this project.
3. Open `PickleballScoreboard.ino` for the scoreboard firmware.
4. Keep the project folder structure intact so Arduino IDE can find the `src` files.
5. The remote sketch is a separate file at `RemoteController/RemoteController.ino`;
	open it separately when flashing the remote board.

### 5. Select Correct Arduino IDE Settings

1. Tools > Board: NodeMCU 1.0 (ESP-12E Module).
2. Tools > Port: choose your COM port.
3. Tools > Upload Speed: 115200 (safe default).
4. Tools > CPU Frequency: 80 MHz.
5. Tools > Flash Size: 4MB (FS: disabled or default).
6. Tools > Debug Port: Disabled.
7. Tools > Debug Level: None.
8. Tools > Erase Flash: Only Sketch (or All Flash for clean first deployment).

### 6. Optional Configuration Before First Flash

1. Open src/Config.h.
2. If A0 button is too sensitive or not detected, adjust ANALOG_BUTTON_PRESSED_THRESHOLD.
3. If your board variant remaps D9 or D10, verify those definitions in your board package.
4. For the remote, open `RemoteController/RemoteController.ino` and check the
	battery divider ratio and voltage threshold constants in `Config.h` against your battery
	and resistor values.

### 7. Build and Flash Both Boards

#### Scoreboard NodeMCU

1. Connect the scoreboard NodeMCU over USB and select its COM port.
2. Open `PickleballScoreboard.ino` and select NodeMCU 1.0 (ESP-12E Module).
3. Click Verify, then Upload.
4. Wait until upload completes.

#### Remote NodeMCU

1. Disconnect the scoreboard board and connect the remote NodeMCU over USB.
2. Select the remote board's COM port. Keep NodeMCU 1.0 (ESP-12E Module) selected.
3. Open `RemoteController/RemoteController.ino` in Arduino IDE.
4. Click Verify, then Upload; wait until upload completes.
5. Reconnect each board to its normal power source. Both sketches run
	independently after power-up.

If either upload fails to sync, hold that board's FLASH button, tap RESET,
then release FLASH when the upload begins.

### 8. First Boot and Pairing Test

1. Power up both boards and confirm the scoreboard starts with score A/B at 00
	and both set-score displays blank.
2. On the scoreboard, hold local score A and score B together for five seconds.
	`1111` on the four score digits means the 60-second pairing window is open.
3. While `1111` is displayed, hold the remote's D7 mode button for at least
	five seconds. The remote repeats its pairing request while the button is held.
4. Confirm the scoreboard briefly displays `8888`; this means it accepted the
	remote. The saved scores then return to the display. If the window expires,
	the display returns to the scores without pairing.
5. Tap remote D1 and D2 to increment score A and B. Hold either for 0.5 to 3
	seconds to decrement; hold for over 3 seconds to reset that score.
6. Tap remote D7 briefly to switch between pickleball and universal mode. In
	pickleball mode, test D5/D6 set-score sequence; in universal mode, verify
	short, medium, and long set-score actions.
7. Repeat the score and set-score tests using the scoreboard's original local
	buttons; they remain active when a remote is paired.
8. Power cycle both boards and test a remote button again to confirm pairing
	persists across reboot.
	Also wait over 3 seconds without touching the remote (its radio sleeps), then
	press a button to confirm the wake-up press still reaches the scoreboard.
9. Confirm values stay in range: scores 0-99 and universal set scores 0-10.
10. Check the remote's battery-status output at representative battery levels:
	 steady HIGH at 3.6 V+, slow blink from 3.3 V to 3.6 V, and fast blink below 3.3 V.

### 9. If Set-A (A0) Button Does Not Work Reliably

1. Measure A0 voltage at rest and when pressed.
2. Increase threshold if press value is above current threshold.
3. Decrease threshold if noise causes false triggers.
4. Reflash and retest.

### 10. Recommended Production Bring-Up Steps

1. Flash each NodeMCU separately and validate the scoreboard and remote before
	installing them in their enclosures.
2. Validate all four local and remote button actions, mode switching, and pairing
	feedback.
3. Validate each decoder channel by changing each displayed digit.
4. Run 20 to 30 random local and remote button interactions and verify no lockups.
5. Test the battery divider and D0 status output across the intended battery range.
6. After validation, close both enclosures and re-run the pairing and quick tests.

## Troubleshooting

### Board not detected on COM port

1. Change USB cable.
2. Change USB port.
3. Install CH340 or CP210x driver.
4. Reboot Windows after driver install.

### Upload error: Failed to connect to ESP8266

1. Lower upload speed to 74880 or 57600.
2. Use FLASH plus RESET manual boot sequence.
3. Disconnect external circuitry from boot-sensitive pins temporarily if needed.

### Display flicker or wrong digit updates

1. Recheck D0-D3 order.
2. Recheck decoder bit wiring D8, D9, D10.
3. Recheck D4 latch line.
4. Verify ground reference is common.

### Unexpected button behavior

1. Confirm each switch pin wiring against Pin Map section.
2. Confirm INPUT_PULLUP style wiring for D5, D6, D7 switches.
3. Tune ANALOG_BUTTON_PRESSED_THRESHOLD for A0 switch.

## Quick Run Summary

1. Upload `PickleballScoreboard.ino` to the scoreboard NodeMCU.
2. Upload `RemoteController/RemoteController.ino` to the remote NodeMCU.
3. Power up both boards; open pairing with scoreboard score A+B, then hold
	remote D7 for five seconds.
4. Confirm `1111` while waiting and `8888` on successful pairing.
5. Test local and remote buttons, mode toggle, and battery-status output.
