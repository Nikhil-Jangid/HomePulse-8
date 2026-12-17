# HomePulse-8

8-channel smart home controller using an ESP32 DevKit V1 and ESP RainMaker. Control 8 relays from the phone app, by voice or from wall switches.

![Assembled board](images/assembled-top.jpg)

*Assembled prototype. Its printed labels differ from the v1.0 PCB files, and the optional push buttons are not fitted.*

| PCB render, top | PCB render, bottom |
|---|---|
| ![PCB render, top](images/board-top.png) | ![PCB render, bottom](images/board-bottom.png) |

*Renders of the v1.0 PCB files.*

## Features

- Control 8 relays from the ESP RainMaker app with real-time feedback
- Voice control with Amazon Alexa and Google Assistant, through ESP RainMaker
- 8 wall switch inputs that keep working without Wi-Fi
- Schedules and over-the-air updates
- Wi-Fi status LED
- Hold the BOOT button for 3 seconds to reset Wi-Fi, or 10 seconds for a factory reset

### New in this version

- **Power cut recovery:** relays return to their last state when power comes back
- **One-flip control:** every switch flip toggles the relay, even after it was changed from the app
- **Push button support:** each channel can use a wall switch or an on-board button (S1 to S8)
- **Debounced inputs:** 50 ms filtering prevents false triggers
- **Faster response:** inputs are checked about every 10 ms instead of every 100 ms
- **Cleaner startup:** relay levels are set before the pins are enabled, to avoid clicks at power-on
- **Unique pairing name:** each board gets its own Bluetooth name, so several boards can be told apart
- **Non-blocking reset button:** switches keep working while it is held
- **Simpler code:** all 8 channels share the same code, with settings grouped at the top

## Files

| File | Description |
|---|---|
| `HomePulse8_RainMaker_8Relay.ino` | Firmware |
| `HomePulse-8_gerbers.zip` | PCB Gerber files |
| `HomePulse-8_BOM.xlsx` | Parts list |

## Getting started

1. Open the `.ino` file in the Arduino IDE with ESP32 board support installed.
2. Select the board **DOIT ESP32 DEVKIT V1** and the partition scheme **RainMaker**, then upload.
3. Open the Serial Monitor at 115200 baud and scan the QR code with the ESP RainMaker app.
4. For voice control, link your ESP RainMaker account in the Amazon Alexa or Google Home app.

Wall switches are enabled by default. To use an on-board button, set its channel to `PUSH_BUTTON` in `inputMode[]`.

## PCB

| Top copper | Bottom copper |
|---|---|
| ![Top copper](images/top-copper.png) | ![Bottom copper](images/bottom-copper.png) |

| Top silkscreen | Assembled board, solder side |
|---|---|
| ![Top silkscreen](images/top-silkscreen.png) | ![Solder side](images/assembled-bottom.jpg) |

> **Warning:** Relay outputs may carry mains voltage. Disconnect power before touching the board.

## Credits

Developed by **Nikhilesh Jangid**, using the 8-relay ESP32 board and tutorial video published by Tech StudyCell 5 to 6 years ago as the reference, with my own improvements.

## AI assistance

This repository is AI-assisted. AI was used to proofread the code and write the comments in it. The documentation was created entirely by AI, based on the work done in this project.
