# Build the Touigs handheld

[Back to Touigs](../README.md) · [French hardware notes](carte.md) · [Bluetooth updates](updates.md)

Touigs targets the [Waveshare ESP32-S3-Touch-LCD-1.54](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.54). Check the model before you start. The firmware expects this board’s display, touch controller, microphones, buttons and motion sensor.

We painted the three top buttons on our prototype by hand. With the screen facing you, they are 🔴 **red** (left, MINUS / BOOT), 🔵 **blue** (center, PWR) and 🟢 **green** (right, PLUS). On an unpainted device, use the same positions.

## First installation

Start with a USB data cable and the battery disconnected. The commands below assume a Mac with Git, Make, the C++ command-line tools and Homebrew. Run the build commands from the repository root.

```sh
git clone https://github.com/olup/touigs.git
cd touigs
brew install uv
make check-board
make cactus-firmware
```

These steps leave the board untouched. The Makefile runs PlatformIO through `uvx` and downloads the required toolchain on the first build.

**The next command replaces the program on the connected board.** Use it for a new board. If you already have a Touigs save, follow the [update guide](updates.md) first.

```sh
make cactus-flash
```

If the port is missing, close the serial monitor, hold **BOOT** (the red **MINUS** button on the left) while connecting USB, release it and retry. Open `make cactus-monitor` at 115200 baud to inspect the boot log. Close the monitor before uploading again.

Choose a sun or [sync the clock](updates.md). Look for two eyes over the rim of the pot, then tap to meet Mousse.

## Check the controls

- **Touch** — Stroke Mousse’s face and look for a heart. Press the **green button (PLUS)**, swipe up and down and tap the center to choose an item.
- **Motion** — Tilt the cup to offer a sip. Rock the device, then try a separate gentle shake. Place it face down for 30 seconds to put Mousse to bed.
- **Audio** — Wait for a quiet moment. Blow toward either corner along the button edge for a second. Try Bubbles and check that a brief tap or clap doesn’t launch a new set.
- **Sleep** — Hold the **red button (MINUS)** for two seconds to change the sound setting. Tap the **blue button (PWR)**, wait for the screen to go dark, then wake with **green PLUS**. Repeat with **blue PWR**. The setting and clock should survive both wakes. The USB port can disappear during deep sleep. Reopen it after waking.

## Read the serial output

The firmware prints numeric diagnostics every five seconds when the USB serial connection is active. The labels are in French.

| Field | What to check |
|---|---|
| `heure_connue` | 1 after setting the clock. Ignore the timestamp when it is 0. |
| `utc` | Advances during deep sleep. After manual sun selection, this represents approximate local time until the next phone sync. |
| `micro_pic` | Peak microphone level for the interval. The firmware sends no audio samples over USB. |
| `souffle_pic` | Peak breath score. A sustained puff should cross 55. |
| `EXT1` | Wake mask 0x10 for green PLUS or 0x20 for blue PWR. |

On battery power, holding the **blue button (PWR)** for two seconds saves the game and cuts power. USB power can keep the board alive. After a genuine power loss, the game should return with its save and ask for the time.

The game writes and reads back the `world9` key in the `cactus` NVS namespace. If it’s missing, the game looks for `world8` and then `world`. A read error disables writes for that session. Preserve the partition before investigating. If a save is unreadable, the game attempts to archive it.

## Diagnostic builds

These are optional tools for a development board. Uploading either build replaces the running application.

| Environment | Build | Purpose |
|---|---|---|
| `cactus-stub` | `make cactus-stub` | Test pattern and inputs. It leaves the game save alone. |
| `cactus-diag` | `make cactus-diag` | Full game with timing and sensor measurements. |

For example, to upload the test pattern, run `uvx --with pip --from platformio==6.1.19 pio run -e cactus-stub -t upload`. Substitute `cactus-diag` for the instrumented game.

**Display and touch.** Expect red, green, blue and white bands with a moving horizontal line. A black dot should follow your finger and disappear on release. Check `doigt=-1,-1` after release. The touch controller uses I²C address 0x15 and GPIO48 for interrupts. The backlight uses GPIO46. The SPI bus runs at 32 MHz.

**Sensors.** The QMI8658 is at 0x6B, the ES8311 at 0x18 and the ES7210 at 0x40. SDA is GPIO42 and SCL is GPIO41. Leave the screen face up for one second, then tilt the right and bottom edges in turn. Look for changes on the corresponding axes. Turning the screen over should report `bas=1`.

**Sound.** The boot log should show `Audio ES8311=OK ES7210=OK`. Press the green button (PLUS) in the test pattern to play a sound. The detector ignores its own audio and a short interval afterward. If the microphone level stays at zero, check I²S clocks and data before changing detection thresholds. MCLK, BCLK and LRCK use GPIO8, GPIO9 and GPIO10. Microphone data uses GPIO11 and speaker data uses GPIO12.

**Performance.** Check that `capteurs_ms_max` stays near 20 ms and `lectures_perdues` stays at zero. Compare `rendu_us` and `SPI_us` to separate rendering from transfer time. The targets are 10 frames per second or better and under 150 ms from gesture to visible response. Measure on the board.

**Battery.** Check the connector polarity against the [board schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.54/ESP32-S3-LCD-1.54-Schematic.pdf) before connecting a compatible battery. The estimated voltage is three times the reading on GPIO1. Three consecutive samples at or below 3.55 V turn on the red dot. Three at or above 3.70 V clear it. These are provisional thresholds. Battery life still needs measurement.

## Testing the panda in Wokwi

This separate demo exercises the Jet renderer and SPI driver. Run `make panda-wokwi`, create an [ESP32-S3 project](https://wokwi.com/projects/new/esp32-s3) and replace its diagram with [diagram.json](../sim/wokwi/diagram.json). Press **F1**, choose **Upload Firmware and Start Simulation…** and select `build/panda-spi-wokwi.bin`.

The demo uses the board’s Adafruit ST7789 driver, initialization and SPI pins. Wokwi displays the panda on an ILI9341 with inverted colors. Serial output reports render and transfer times in simulated microseconds for groups of 30 frames. At 5% simulation speed, 10 simulated frames per second appear as one frame every two seconds in the browser.
