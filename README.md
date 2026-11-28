# BioSymphonic BioElectric Integrated

Firmware for the **BioElectric Sensor board v0.4**, built around a **Seeed Studio XIAO ESP32C3**
(PlatformIO, Arduino framework, Arduino-ESP32 core 2.0.17).

- KiCad project: `../BioSymphonic_BioElectric_Node/` (not copied here).
- `docs/SD_CARD_KICAD_BRIEF.md`: brief for adding a microSD slot in the next board revision.
- `tools/`: OTA upload scripts.
- VS Code workspace: `BioElectric_Integrated.code-workspace`.

The previous Lolin D32 Pro / PurpleBacteria codebase was removed (a backup is kept separately).

## Projects
One codebase, one PlatformIO environment per project. Pick the env in the VS Code status bar, or run
`pio run -e <env> -t upload`. Each project's settings live in `include/projects/<Project>.h`, and `include/Config.h`
selects one.

| Env | Project | Version | Inputs | Display | SD logging | WiFi + OSC + OSC LEDs | ADC range |
|---|---|---|---|---|---|---|---|
| `data_logger` (default) | DataLogger | 0.01 | 1–4 | 4 lines, volts | yes (button) | **no**: WiFi never starts | ±0.512 V |
| `bacterial_beats` | Bacterial Beats | 0.01 | 1 only | `Volts:` + value (old layout) | no (button does nothing) | yes, WiFi required | ±1.024 V (as old code) |
| `four_sensors` | Four Sensors | 0.01 | 1–4 | 4 lines, volts | yes (button) | yes, WiFi required | ±0.512 V |

Each project has its own `FIRMWARE_VERSION`, `PROJECT_LINE1`/`PROJECT_LINE2` (startup screen), `NUM_INPUTS`,
`ADS_GAIN`, `USE_WIFI`, `USE_SD_LOGGING` and `USE_OSC_LEDS`.

To add a project, copy a header in `include/projects/`, add an `#elif` in `Config.h`, and add an `[env:...]` with
`-DPROJECT_...` in `platformio.ini`.

## Behavior (all projects)
- **Startup:** the OLED shows the project name on 2 lines and `v<version>` on the third, for 2 s. NeoPixels light red for 1 s.
  The power LED (D3) stays on at 50% PWM.
- **Display (SSD1306, 128×64):** inputs in **volts, 6 decimals**, one per line, as in the old BacterialBeats display.
  Single-input projects use the old `Volts:` / value layout. Shows "Bad ADC" if the ADS1115 stops answering, and
  "REC" in the corner while logging.
- **Sampling:** the inputs are read in turn with non-blocking single-shot conversions (~9 ms each). Values update every 50 ms.
- **Timing:** everything is timer-driven with `MSTimer`, with no `delay()`. Timers that fall behind resync rather than
  firing catch-up bursts.
- **Serial (115200):** boot info, one line per second with the input averages (mV) and loop timing, plus
  `Screen: ...` and `OLED: ...` when they change.
  - Serial output **never blocks**: if no computer is reading the USB port, lines are dropped.
  - Don't use `Serial.setTxTimeoutMs(0)` on this core: it makes prints hang until a computer reads the port,
    which froze the display. Use `logf()` in `main.cpp`.

### SD logging (DataLogger, Four Sensors)
- **Button (D1):**
  - First press: shows "ON", overwrites `/data.csv`, then appends `time,input1,...` every 50 ms
    (`time` = ms since logging started, inputs in mV).
  - Second press: shows "OFF" and closes the file.
- **No SD card,** or a board without one (v0.4 has no SD slot): pressing the button shows "No SD Card" for 2 s.
- **The card is checked only at boot.** After inserting a card, reset the board. The card must be FAT32 (MBR).

### WiFi and OSC (Bacterial Beats, Four Sensors)
- **WiFi is required.** Until the board joins the network in `include/wifiCredentials.h`, the screen shows
  "No WiFi" and nothing else runs.
  - A drop must last 5 s before the board falls back to "No WiFi" (logging stops). It nudges a reconnect every
    30 s (non-blocking).
  - `wifiCredentials.h` is git-ignored. Copy `include/wifiCredentials.example.h` to create it.
  - The XIAO ESP32C3 is **2.4 GHz only** and needs its U.FL antenna attached.
- **OSC out (same as the old BacterialBeats):** every 50 ms, multicast to **239.0.0.1:9090**, one float per input
  in **volts**: `/data/<chipID>/v1`, `/data/<chipID>/v2`, and so on.
  - `chipID` = `hashMacAddress(ESP.getEfuseMac())` from the shared `ChipUtils`, printed on Serial at boot
    (this board: 1159).
- **OSC in (NeoPixels, as in the old code):**
  - `/<chipID>/led`: flashes the base color for 250 ms.
  - `/<chipID>/on [0-4]`: slow pulse in color 1–4.
  - `/<chipID>/off`: turns the pixels off.

Pin map: `include/Pins.h`.

Libraries:
- `MSTimer` and `ChipUtils` from `../BioSymphonic_Sensor_Libs`.
- CNMAT OSC in `lib/OSC`.
- Adafruit SSD1306, GFX, ADS1X15 and NeoPixel from the PlatformIO registry.

## Hardware notes

### SD card (breadboard test 2026-11-27: working)
- **Wiring:** Adafruit microSD Card BFF (#5683) on SPI. SCK→D8, MISO→D9, MOSI→D10, CS→D6 (BFF TX pad), plus 3V3 and GND.
- **Power:** the BFF has no regulator, so power it from 3V3 only.
- **Test:** 4 MHz SPI, logging to `/data.csv`.
- **Board v0.4 has no SD slot.** See `docs/SD_CARD_KICAD_BRIEF.md` for the next revision.

### Input shunt resistors (R5–R8)
Each input has a shunt resistor to GND: Input 1 = J1/A0/R5, Input 2 = J5/A1/R6, Input 3 = J4/A2/R7, Input 4 = J3/A3/R8.
**1M is currently fitted on all four.**

- **Always fit a resistor.** Without one, an open input floats to a voltage set by the ADC (see below).
- **It's a load on the source:** reading = V_true × R_shunt / (R_source + R_shunt).
  - High-impedance sources (plants with surface electrodes) read low.
  - Shape and timing survive, so normalize each channel to its own baseline.
- **Suggested values:** 10M for plants and mycelium, 1M for soil and bacteria.
  Above about 10M gains nothing without a buffer amplifier.
- **Finding R_source:** read the same source with two shunt values and compute
  R_source = (V1 − V2) / (V2/R2 − V1/R1).

Next board revision ideas:
- Sockets (or a switch) per input, so the shunt can be swapped.
- Bias the reference electrode to mid-supply (about 1.65 V), or use differential inputs, so negative potentials can be read.
- A low-bias op-amp buffer per input, for over 1 GΩ input impedance.
- The XIAO ESP32C3 and ESP32S3 are pin-compatible on this footprint.

### ADC range (gain) and open-input readings
The inputs are single-ended (against GND), so they **can't read below 0 V**. Small negative values mean the probe sits
slightly below GND.

| Range | Step | ADS1115 input impedance | Open input, no shunt | Open input, 1M shunt |
|---|---|---|---|---|
| ±6.144 V / ±4.096 V | 0.19 / 0.125 mV | ~6 MΩ | ~605 mV | — |
| ±2.048 V | 0.0625 mV | ~6 MΩ | ~285 mV | — |
| ±1.024 V | 0.031 mV | ~3 MΩ | ~285 mV | **~0.1 V** |
| ±0.512 V / ±0.256 V | 0.016 / 0.008 mV | ~100 MΩ | ~0.6 mV | **~0.05 mV** |

Measured 2026-11-27 on board v0.4.

- **Why open inputs read high:** the ADS1115's switched-capacitor input injects a little charge on every conversion.
  The shunt drains it, completely at ±0.512 V, but only partly at ±1.024 V.
- **±0.512 V** (DataLogger, Four Sensors): best resolution. The ~100 MΩ input means the shunt alone sets the load.
  Readings above 512 mV clip.
- **±1.024 V** (Bacterial Beats): matches the old firmware. It puts a little extra load on the source, and an open
  input reads about 0.1 V.
