# FileExplorer v2.0 - ESP32 SD Card Browser & Hex Viewer

Cross-chip SD card file browser with subdirectory navigation, scrollable text viewer, binary HEX dump, file metadata, create/delete actions, and Serial fallback when no OLED is wired.

## Changes in v2.0
- Auto board pinout via `esp32_board_config.h` (ESP32, S2, S3, C3, C6, H2)
- SSD1306 & SH1106 support with auto I2C address detection (`0x3C` / `0x3D`)
- Headless Serial fallback (115200 baud) when no OLED is attached
- Subdirectory navigation with folders-first alphabetical sorting and `..` parent entry
- Automatic binary check that opens binary files in HEX dump mode
- Quick Actions menu (`BOOT` button or `M` in Serial): Text View, Hex View, File Info, New Note, Delete (with confirm), Refresh SD
- Fixes empty-SD crash (`fileCount == 0`), OLED init infinite loop, and `entry.name()` path differences across Arduino-ESP32 v2.x & v3.x

## Wiring (Classic ESP32 Default)

Uses the [shared breadboard rig](../docs/WIRING_QUICKSTART.md). See [docs/PINOUT_GUIDE.md](../docs/PINOUT_GUIDE.md) for S2/S3/C3/C6/H2 pins.

| Module | Pins |
|---|---|
| SSD1306 / SH1106 OLED (I2C) | `SDA=21`, `SCL=22`, `VCC=3.3V`, `GND=GND` |
| MicroSD Module (SPI) | `SCK=18`, `MISO=19`, `MOSI=23`, `CS=5` |
| 2x2 Keypad (or 4 Buttons) | `Row0=26`, `Row1=27`, `Col0=32`, `Col1=33` |
| Actions Button | `GPIO 0` (`BOOT`) |

Set `#define INPUT_MODE_BUTTONS 1` for 4 push buttons wired to GND. Set `#define OLED_DRIVER_SH1106 1` for 1.3" SH1106 OLEDs.

## Controls

| Keypad / Button | Serial Key | Action |
|---|---|---|
| `U` / `D` | `w`/`u`, `s`/`d` | Move selection / scroll text / page hex |
| `R` | `r` / `Enter` | Open folder or file, toggle Text/Hex |
| `L` | `l` / `a` / `q` | Back / parent folder |
| `BOOT` | `m` / `i` | Quick Actions menu |
| - | `n` | Create timestamped `.txt` note |
| - | `h` | Open selected file in HEX viewer |
| - | `x` | Delete selected file (with confirm) |

## Build & Flash

### Arduino IDE
1. Install `Adafruit GFX Library`, `Adafruit SSD1306` (or `Adafruit SH110X`), and `Keypad`.
2. Open `FileExplorer/FileExplorer.ino` (includes synced `esp32_board_config.h`).
3. Select your ESP32 board and upload.

### PlatformIO
```bash
pio run -e file_explorer_esp32dev -t upload
pio device monitor -b 115200
```

Wokwi button-mode build: `pio run -e file_explorer_wokwi`.
