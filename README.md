# HomePulse-8

8-channel smart home controller using an ESP32 DevKit V1 and ESP RainMaker. Control 8 relays from the phone app, by voice or from wall switches.

> **In daily use:** HomePulse-8 has been running 24/7 in my home for the past 6–7 months.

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

## System overview

![System block diagram](images/block-diagram.png)

## Pin map

| Channel | Relay GPIO | Status LED | Switch input GPIO | On-board button |
|---:|---:|---|---:|---|
| 1 | 23 | IN1 | 13 | S1 |
| 2 | 22 | IN2 | 12 | S2 |
| 3 | 21 | IN3 | 14 | S3 |
| 4 | 19 | IN4 | 27 | S4 |
| 5 | 18 | IN5 | 33 | S5 |
| 6 | 5 | IN6 | 32 | S6 |
| 7 | 25 | IN7 | 15 | S7 |
| 8 | 26 | IN8 | 4 | S8 |

| Other function | GPIO |
|---|---:|
| Wi-Fi LED | 2 |
| BOOT button (reset) | 0 |
| DHT11 data* | 16 |
| CMODE button* | 17 |
| LDR* | 34 |
| IR receiver* | 35 |

Relay outputs are active-low. Each status LED is in series with its relay signal, so it needs no extra GPIO. Switches and buttons connect their input to GND.

\* Wired on the PCB but not used by firmware v1.0.

## Files

| File | Description |
|---|---|
| `HomePulse8_RainMaker_8Relay.ino` | Firmware |
| `HomePulse-8_gerbers.zip` | PCB Gerber files |
| `HomePulse-8_BOM.xlsx` | Parts list |
| `LICENSE` | MIT license |

## Getting started

**Power:** use a 5 V DC, 2 to 3 A adapter connected to DCIN1. Use the ESP32's USB port for uploading code, not for running the relays. Unplug the adapter before connecting USB.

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

## Hardware design notes

**Relay driver.** Each channel works in two stages:

1. VCC → resistor → PC817 LED → status LED → GPIO. The channel turns on when the GPIO goes low.
2. The PC817 output drives a BC547 through a base resistor, and the BC547 switches the 5 V relay coil. A diode across the coil absorbs the voltage spike at turn-off.

Only the relay's normally open contact is wired to the terminals, so loads stay off when the board has no power.

**Isolation.** The relay is the barrier between mains and the control circuit. The PC817 separates the ESP32 from the coil circuit only when both JD jumpers are removed and the ESP32 has its own supply. With the jumpers fitted, both sides share 5 V and GND.

**Power supply.** The board runs on 5 V DC. Power it through DCIN1 with a regulated 5 V, 2 to 3 A adapter, and follow the + and - markings because there is no reverse-polarity protection. Never connect mains directly to DCIN1. The relays have 5 V coils; all eight draw about 0.6 A together, and the rest covers the ESP32 and its Wi-Fi peaks. Fit both JD jumpers so the adapter also powers the ESP32.

**Mains tracks.** The relay contact tracks are 2.5 mm wide, on the bottom layer only. With standard 1 oz copper, the IPC-2221 formula gives about 4.6 A for a 10 °C rise, or 6.3 A for 20 °C. The relays are marked 10 A, but the board should not be used at that current.

**Fuse and safety.** There is no fuse or surge protection on the board. Add a fuse sized for the wiring and load, and use a closed, insulated enclosure.

> **Warning:** Mains voltage can kill. Copper gaps measured from the PCB files are as small as 2.0 mm between relay contacts and the control circuit, and 2.3 mm between contacts. At 230 V, about 5 mm is typically required for reinforced insulation, so this board should not be treated as safely isolated from mains. It is not safety certified. Disconnect power before touching it.

## Bugs I found and fixed

I started from the Tech StudyCell reference code. While working with it I found these problems, and this is how I solved each one in HomePulse-8:

| Problem I found | Why it happened | How I solved it |
|---|---|---|
| Relays could turn on by themselves at power-up | The reference code assumed every switch was open at boot, so a closed switch looked like a new action | I read the real switch positions at boot, after the pull-ups settle |
| Wall switches stopped working while the reset button was held | The reset code waited in a loop until the button was released | I time the button press without blocking the main loop |
| Switch bounce and noise could trigger a relay | The reference code had no debounce. My first fix, in a 4-relay version, still reacted to short noise spikes | I accept a change only after the input is stable for 50 ms |
| Relays could click at startup | Pins became outputs before their level was set, and low means on | I set the level first, then enable the output |
| A wall switch sometimes needed two flips after app use | The relay followed the switch position, not its movement | I toggle the relay on every flip |
| Boards could not be told apart during pairing | Every board used the same Bluetooth name | I build the name from the chip's MAC address |
| Time sync restarted about 10 times per second | `configTime()` was called on every loop while online | I removed the repeated call |

## Credits

Developed by **Nikhilesh Jangid**, using the 8-relay ESP32 board and tutorial video published by Tech StudyCell 5 to 6 years ago as the reference, with my own improvements.

## AI assistance

This repository is AI-assisted. AI was used to proofread the code and write the comments in it. The documentation was created entirely by AI, based on the work done in this project.

## License

The firmware and documentation written for this project are released under the [MIT License](LICENSE). The license does not cover material that belongs to Tech StudyCell, including the original PCB design.
