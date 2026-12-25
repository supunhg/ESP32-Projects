# PocketArcade - 5-in-1 Retro OLED Console

ESP32 mini-game console for 128x64 I2C OLED displays with 5 classic games, persistent NVS high scores, and optional piezo buzzer audio.

## Games
1. **Snake**: Classic growing snake with scaling speed.
2. **Pong**: AI opponent with paddle-angle bounce (first to 5).
3. **Flappy Fox**: Tap to flap through scrolling pipes.
4. **Breakout**: 4x8 brick wall, spin bounce, 3 lives, stage reset.
5. **Astro Run**: Dodge asteroids and fire lasers (`U` or `BOOT` to shoot).

## Features
- High scores stored in ESP32 NVS flash (`Preferences.h`), no SD card needed.
- Optional passive buzzer audio (default `GPIO 25` on classic ESP32; silently disabled when unset).
- Input options: 2x2 matrix keypad (supports key hold), 4 individual push buttons (`#define INPUT_MODE_BUTTONS 1`), or USB Serial (`W/A/S/D/E` + `Space`).
- Auto-detects SSD1306 / SH1106 at `0x3C` or `0x3D`.
- Supports ESP32, S2, S3, C3, C6, H2 (Arduino-ESP32 v2.x & v3.x).

## Wiring
Uses the [shared breadboard rig](../docs/WIRING_QUICKSTART.md) without the MicroSD module.

## Build & Flash
- **Arduino IDE**: Open `PocketArcade/PocketArcade.ino`, install `Adafruit GFX Library`, `Adafruit SSD1306`, and `Keypad`, then upload.
- **PlatformIO**:
  ```bash
  pio run -e pocket_arcade_esp32dev -t upload
  ```
- **Wokwi**: Use `pio run -e pocket_arcade_wokwi` (enables `-DINPUT_MODE_BUTTONS=1` to match `diagram.json`).
