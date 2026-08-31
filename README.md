# Pickleball Scoreboard (NodeMCU V3)

Professional, modular Arduino firmware for a multiplexed 7-segment pickleball scoreboard.

## Wiring Diagram

Wiring image moved into docs assets for a cleaner root folder:

![Pickleball scoreboard wiring](docs/wiring/scoreboard-wiring.jpg)

## Pin Map Used by Firmware

- Data bus: D0, D1, D2, D3
- 4028 decoder select bits: D5 (bit1/A), D6 (bit2/B), D7 (bit4/C)
- Latch or trigger pin: D4
- Switches: D8 score A, D9 score B, D10 set A, A1 set B

Note: The provided spec lists D8 for both score A and set-score A. The firmware uses D10 for set-score A so each switch has a unique input. On ESP8266 NodeMCU boards, A1 is aliased to A0 in code because typical boards expose only A0.

Note: A1/A0 is handled as analog input in code. If your resistor network is different, tune ANALOG_BUTTON_PRESSED_THRESHOLD in src/Config.h.

Digital switch wiring mode is configurable in src/Config.h:

- DIGITAL_SWITCH_USE_INTERNAL_PULLUP = true and DIGITAL_SWITCH_ACTIVE_LOW = true:
	switch connects pin to GND when pressed (recommended for digital switch inputs)
- DIGITAL_SWITCH_USE_INTERNAL_PULLUP = false and DIGITAL_SWITCH_ACTIVE_LOW = false:
	switch drives HIGH when pressed and uses external pull-down

## Project Architecture

- PickleballScoreboard.ino: Arduino entrypoint (setup, loop)
- src/Config.h: pin mapping, timing constants, decoder map, limits
- src/DisplayDriver.*: data bus and latch protocol implementation
- src/ButtonInput.*: debounced input with short or medium or long press classification
- src/ScoreModel.*: scoreboard state and bounded updates
- src/ScoreController.*: input-to-action orchestration
- src/ScoreboardApp.*: top-level singleton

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
- Universal set-score behavior:
- Set-score switches use the same short, medium, and long press behavior as score switches
- Value bounds:
- score_A and score_B: 0 to 99
- set_score_A and set_score_B in universal mode: 0 to 10, where 10 displays off

## Display Protocol (Per Digit)

1. Keep D4 HIGH as idle.
2. Set data bus D0-D3 with desired BCD value.
3. Set decoder select bits on D5, D6, D7.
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
6. Keep the board disconnected from high-current loads while first flashing.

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
3. Open PickleballScoreboard.ino.
4. Verify tabs for src files are visible in IDE, or keep this structure intact on disk.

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

### 7. Build and Flash

1. Click Verify first.
2. Wait for compile success.
3. Click Upload.
4. If upload starts but fails to sync:
5. Hold FLASH button on board.
6. Tap RESET once while holding FLASH.
7. Release FLASH when upload begins.
8. Wait until Done uploading appears.

### 8. First Boot Validation (Functional Test)

1. Power cycle board once after flashing.
2. Confirm startup display:
3. score_A shows 00.
4. score_B shows 00.
5. set_score_A and set_score_B are blank/off.
6. Press score A briefly (<0.5 s): score A increments by 1.
7. Press score A for about 1.2 s then release: score A decrements by 1.
8. Press score A for over 3 s: score A resets to 00 and D4 hold behavior occurs.
9. Repeat same pattern for score B.
10. In pickleball mode, press either set-score switch and confirm only one set-score display is active, starting with 2 on the pressed side.
11. Power up while holding both set-score switches to enter universal mode, then repeat the same short, medium, and long press checks for set A and set B.
12. Confirm value clamping:
13. score fields do not exceed 99 and do not go below 0.
14. set fields in universal mode do not exceed 10 and do not go below 0.

### 9. If Set-B (A0) Button Does Not Work Reliably

1. Measure A0 voltage at rest and when pressed.
2. Increase threshold if press value is above current threshold.
3. Decrease threshold if noise causes false triggers.
4. Reflash and retest.

### 10. Recommended Production Bring-Up Steps

1. Flash on bench power and USB only.
2. Validate all four button actions.
3. Validate each decoder channel by changing each displayed digit.
4. Run 20 to 30 random button interactions and verify no lockups.
5. After validation, close enclosure and re-run quick test.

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
2. Recheck decoder bit wiring D5, D6, D7.
3. Recheck D4 latch line.
4. Verify ground reference is common.

### Unexpected button behavior

1. Confirm each switch pin wiring against Pin Map section.
2. Confirm INPUT_PULLUP style wiring for D5, D6, D7 switches.
3. Tune ANALOG_BUTTON_PRESSED_THRESHOLD for A0 switch.

## Quick Run Summary

1. Connect board.
2. Select NodeMCU 1.0 and COM port.
3. Verify.
4. Upload.
5. Power cycle.
6. Validate startup and button actions.
