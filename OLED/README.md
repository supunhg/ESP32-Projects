# OLED Graphics & Math Visualizers (MicroPython + C++)

Real-time mathematical animations for 128x64 I2C OLED displays (SSD1306 & SH1106), available in both MicroPython and C++.

## Contents

| File / Folder | Language | Visuals | Approx. FPS (ESP32) |
|---|---|---|---:|
| [`HyperCube.py`](HyperCube.py) | MicroPython | 4D Tesseract, particles, Glitch/Hyper/Hold modes | ~15-25 FPS |
| [`DemosceneSuite.py`](DemosceneSuite.py) | MicroPython | 6 scenes: Tesseract, Torus, Starfield, Matrix Rain, Plasma, Lissajous | ~12-28 FPS |
| [`OLED_Demoscene/OLED_Demoscene.ino`](OLED_Demoscene/OLED_Demoscene.ino) | C++ (Arduino / PIO) | 5 scenes: Tesseract, Octahedron+Cube, Starfield, Plasma, Boids | ~35-60 FPS |
| [`lib/`](lib/) | MicroPython | `board_pins.py` (chip pins + I2C scan) and `ssd1306_compat.py` (SSD1306 + SH1106) | - |

## Fixes in v2.0
- Fixed the `HyperCube.py` FPS counter bug (previously computed `1 / uptime`; now uses `ticks_diff` EMA).
- Replaced deprecated `I2C(scl=..., sda=...)` with `board_pins.py` supporting ESP32, S2, S3, C3, C6, and H2 with automatic `0x3C` / `0x3D` scan.
- Bundled `ssd1306_compat.py` so no external `ssd1306` download is needed.

## Wiring

Default I2C pins per chip (full table in [docs/PINOUT_GUIDE.md](../docs/PINOUT_GUIDE.md)):
- **ESP32**: `SDA=21`, `SCL=22`, `BOOT=0`
- **ESP32-S2 / S3**: `SDA=8`, `SCL=9`, `BOOT=0`
- **ESP32-C3**: `SDA=4`, `SCL=5`, `BOOT=9`
- **ESP32-C6**: `SDA=6`, `SCL=7`, `BOOT=9`

## Controls
- **Short press `BOOT`**: Switch mode / next scene
- **Long press `BOOT` (> 0.9 s)** (`DemosceneSuite` & `OLED_Demoscene`): Toggle `*` auto-cycle
- **Serial (`OLED_Demoscene`)**: `n` = next scene, `a` = toggle auto-cycle

## Running MicroPython
```bash
mpremote fs mkdir :lib
mpremote fs cp OLED/lib/board_pins.py :lib/board_pins.py
mpremote fs cp OLED/lib/ssd1306_compat.py :lib/ssd1306_compat.py

mpremote run OLED/DemosceneSuite.py
```

Firmware guide: [Extras/MicroPython/](../Extras/MicroPython/).

## Running C++ / Arduino
- **Arduino IDE**: Open `OLED/OLED_Demoscene/OLED_Demoscene.ino`, install `Adafruit GFX Library` and `Adafruit SSD1306` (or `Adafruit SH110X` with `#define OLED_DRIVER_SH1106 1`), and upload.
- **PlatformIO**:
  ```bash
  pio run -e oled_demoscene_esp32dev -t upload
  ```
