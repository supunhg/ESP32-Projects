<div align="center">

![ESP32 Projects Banner](assets/banner.svg)

<p>
  <a href="https://github.com/supunhg/ESP32-Projects/actions/workflows/ci.yml"><img src="https://github.com/supunhg/ESP32-Projects/actions/workflows/ci.yml/badge.svg" alt="CI"/></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-34d399.svg" alt="MIT License"/></a>
  <img src="https://img.shields.io/badge/targets-ESP32%20%7C%20S2%20%7C%20S3%20%7C%20C3%20%7C%20C6%20%7C%20H2-38bdf8.svg" alt="ESP32 Targets"/>
  <img src="https://img.shields.io/badge/Arduino--ESP32-v2.x%20%26%20v3.x-00979D.svg" alt="Arduino ESP32"/>
  <img src="https://img.shields.io/badge/PlatformIO-Ready-FF7F00.svg" alt="PlatformIO"/>
  <img src="https://img.shields.io/badge/MicroPython-v1.25.0-F7DF1E.svg" alt="MicroPython"/>
  <a href="https://github.com/supunhg/ESP32-Projects/stargazers"><img src="https://img.shields.io/github/stars/supunhg/ESP32-Projects?style=social" alt="GitHub Stars"/></a>
</p>

A collection of 8 ESP32 projects for Arduino IDE, PlatformIO, and MicroPython.<br>
Each sketch auto-selects safe GPIOs across ESP32, S2, S3, C3, C6, and H2, auto-detects SSD1306/SH1106 OLEDs (`0x3C` / `0x3D`), and handles Arduino-ESP32 v2.x and v3.x API differences.

[Projects](#projects) · [Shared Wiring](#shared-breadboard-wiring) · [Quick Start](#quick-start) · [Compatibility Matrix](docs/COMPATIBILITY_MATRIX.md) · [Pinout Guide](docs/PINOUT_GUIDE.md) · [Troubleshooting](docs/TROUBLESHOOTING.md)

</div>

---

## Projects

| Project | Summary | Stack | Minimum Hardware | Wokwi | Level |
|---|---|---|---|:---:|:---:|
| **[BoardDoctor](BoardDoctor/)** | Chip/Flash/PSRAM/Heap readout, I2C scanner with 28+ device names, SD speed test, WiFi & ADC check, CPU benchmark, JSON export | C++ & MicroPython | Bare ESP32 | Yes | Beginner |
| **[WiFiSpectrumAnalyzer](WiFiSpectrumAnalyzer/)** | Passive 2.4 GHz channel overlap graph with offline web UI, best-channel recommendation (1/6/11), security summary (0-100), JSON API & CSV export | C++ (Web + OLED) | Bare ESP32 | - | Intermediate |
| **[PocketArcade](PocketArcade/)** | 5-in-1 OLED game console (Snake, Pong, Flappy Fox, Breakout, Astro Run) with NVS high scores, optional buzzer audio, and Serial WASD input | C++ | ESP32 + OLED | Yes | Beginner |
| **[TelemetryHub](TelemetryHub/)** | Offline IoT dashboard with SVG sparkline charts, dependency-free AHT20 driver, `[SIM]` demo mode, NVS alert thresholds, and CSV download | C++ (Web + OLED) | Bare ESP32 | - | Intermediate |
| **[MacroPadBLE](MacroPadBLE/)** | BLE HID macro keypad and media deck (Media, Coding, Browser, Stream F13-F16) built on ESP32's native `BLEHIDDevice` (no third-party BLE keyboard lib) | C++ (BLE) | ESP32/S3/C3/C6 + Keys | - | Intermediate |
| **[FileExplorer v2.0](FileExplorer/)** | SD card browser with subdirectory navigation, folders-first sorting, scrollable text viewer, binary HEX dump, create/delete, and Serial fallback | C++ | ESP32 + SD (OLED optional) | Yes | Beginner |
| **[OLED Demoscene](OLED/)** | 6-scene MicroPython script (4D Tesseract, Torus, Starfield, Matrix Rain, Plasma, Lissajous) plus a faster C++ version with Boids flocking | MicroPython & C++ | ESP32 + OLED | Yes | Beginner |
| **[PhantomFox Mk.I](PhantomFox.MkI/)** | Archived wireless auditing reference (v2.3.1 compile/stability fixes; authorized lab use only) | C++ | ESP32 + OLED + Keypad + SD | - | Advanced |

If you are setting up a new board, start with **[BoardDoctor](BoardDoctor/)**. It runs over USB Serial with no extra parts and checks your pins, power reset reason, and I2C modules.

---

## Shared Breadboard Wiring

Wire the **[breadboard rig](docs/WIRING_QUICKSTART.md)** once and run most projects in this repo without moving jumpers:

![Shared Breadboard Rig](assets/rig.svg)

Using an ESP32-S2, S3, C3, C6, or H2? [`common/esp32_board_config.h`](common/esp32_board_config.h) remaps defaults to avoid flash, PSRAM, and native USB pins. Full table in **[docs/PINOUT_GUIDE.md](docs/PINOUT_GUIDE.md)**.

---

## Quick Start

### Arduino IDE
1. Clone the repo:
   ```bash
   git clone https://github.com/supunhg/ESP32-Projects.git
   ```
2. Install the ESP32 core in **Boards Manager** (v2.x or v3.x).
3. Install the libraries needed by the sketch you pick:
   - `Adafruit GFX Library` and `Adafruit SSD1306` (or `Adafruit SH110X` when setting `#define OLED_DRIVER_SH1106 1`)
   - `Keypad` (skip this and set `#define INPUT_MODE_BUTTONS 1` if using 4 push buttons)
4. Open any `<Project>/<Project>.ino` file directly. Each sketch folder contains its own synced copy of `esp32_board_config.h`.

### PlatformIO
```bash
pio run -e board_doctor_esp32dev -t upload
pio run -e wifi_spectrum_esp32s3 -t upload
pio run -e telemetry_hub_esp32c3 -t upload
pio run -e pocket_arcade_esp32dev -t upload
pio run -e macropad_ble_esp32dev -t upload
pio run -e file_explorer_esp32dev -t upload
pio run -e oled_demoscene_esp32dev -t upload

pio device monitor -b 115200
```

### MicroPython
MicroPython v1.25.0 firmware for classic ESP32 is included in [`Extras/MicroPython/`](Extras/MicroPython/). After flashing MicroPython, copy the bundled helpers and run a script:
```bash
mpremote fs mkdir :lib
mpremote fs cp common/micropython/board_pins.py :lib/board_pins.py
mpremote fs cp common/micropython/ssd1306_compat.py :lib/ssd1306_compat.py

mpremote run OLED/DemosceneSuite.py
# or
mpremote run BoardDoctor/micropython/HardwareDiag.py
```

---

## Compatibility Summary

| Target Chip | Arduino v2.x | Arduino v3.x | PlatformIO | MicroPython | Notes |
|---|:---:|:---:|:---:|:---:|---|
| ESP32 | Yes | Yes | Yes | Yes (`.bin` included) | Runs all 8 projects |
| ESP32-S2 | Yes | Yes | Yes | Yes | No Bluetooth (`MacroPadBLE` guarded) |
| ESP32-S3 | Yes | Yes | Yes | Yes | Avoids Octal PSRAM (26-37) and USB (19-20) |
| ESP32-C3 | Yes | Yes | Yes | Yes | Compact GPIO budget noted in pinout guide |
| ESP32-C6 | Yes | Yes | Yes | Yes | WiFi 6 + BLE 5.3 defaults |
| ESP32-H2 | Yes | Yes | Yes | Yes | No WiFi (WiFi sketches guarded) |

Detailed per-project table: **[docs/COMPATIBILITY_MATRIX.md](docs/COMPATIBILITY_MATRIX.md)**

---

## Repository Layout

```text
ESP32-Projects/
├── BoardDoctor/              # Hardware diagnostic & I2C scanner (+ MicroPython & Wokwi)
├── WiFiSpectrumAnalyzer/     # Passive 2.4 GHz channel radar & offline web dashboard
├── PocketArcade/             # 5-in-1 retro OLED games (+ NVS high scores & Wokwi)
├── TelemetryHub/             # IoT dashboard w/ SVG sparklines, AHT20 driver & [SIM] mode
├── MacroPadBLE/              # Native BLE HID macro deck (Arduino v2.x & v3.x)
├── FileExplorer/             # SD browser v2.0 w/ subdirs, HEX viewer & Wokwi
├── OLED/                     # HyperCube v2.0, DemosceneSuite.py & C++ OLED_Demoscene
├── PhantomFox.MkI/           # Archived lab auditing suite (v2.3.1 bug fixes)
├── common/                   # Canonical cross-chip header & MicroPython OLED helpers
├── docs/                     # Compatibility matrix, pinout guide, wiring, troubleshooting
├── Extras/MicroPython/       # Bundled ESP32 MicroPython v1.25.0 firmware & flash commands
├── tools/sync_common.py      # Header sync + syntax/AST/JSON/link checker
├── assets/                   # SVG banner and wiring overview
├── platformio.ini            # Multi-project, multi-board PlatformIO config
└── .github/                  # CI workflow, issue templates, PR template
```

---

## Roadmap
- [ ] ESP-NOW peer-to-peer chat and sensor relay
- [ ] LoRa field messenger (SX1278 / SX1262)
- [ ] E-paper weather and GitHub stats display (deep-sleep)
- [ ] Browser flasher via ESP Web Tools / GitHub Pages

---

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Before opening a PR, run:
```bash
python tools/sync_common.py --sync
python tools/sync_common.py --check
```
If you test on another board (XIAO, Feather, M5Stack, Heltec), feel free to open a [Board Compatibility Report](.github/ISSUE_TEMPLATE/board_compatibility.yml) with your `BoardDoctor` JSON output.

## License & Responsible Use

- Licensed under the [MIT License](LICENSE).
- Archived security-lab code in [`PhantomFox.MkI/`](PhantomFox.MkI/) is for isolated learning and authorized testing only. See [SECURITY.md](SECURITY.md).

Maintained by [Supun Hewagamage](https://github.com/supunhg).
