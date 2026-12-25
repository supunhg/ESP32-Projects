# MacroPadBLE - Native BLE HID Macro Keypad

Turns a 2x2 keypad (or 4 push buttons) into a Bluetooth Low Energy keyboard and media controller for Windows, macOS, Linux, Android, and iOS.

## Notes
- Built directly on ESP32's native `BLEHIDDevice` APIs, so no third-party BLE keyboard library is needed.
- Includes a small macro shim for Arduino-ESP32 v2.x (`std::string`) and v3.x (`String`).
- 4 switchable profiles (press `BOOT` or send `p` over Serial):
  - **MEDIA**: Play/Pause, Next Track, Vol+, Vol-
  - **CODING**: Copy (`Ctrl+C`), Paste (`Ctrl+V`), Undo (`Ctrl+Z`), Comment (`Ctrl+/`)
  - **BROWSER**: New Tab, Close Tab, Reload, DevTools (`F12`)
  - **STREAM**: `F13`, `F14`, `F15`, `F16` (for OBS or custom global hotkeys)
- Optional OLED shows active profile, 2x2 key labels, BLE connection status, and last triggered key.

## Chip Compatibility
- Supported: ESP32, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2
- Not supported: ESP32-S2 (no Bluetooth hardware)

## Quick Start
1. Flash `MacroPadBLE/MacroPadBLE.ino` (in Arduino IDE select **Huge APP** partition on 4 MB flash; in PlatformIO run `pio run -e macropad_ble_esp32dev -t upload`).
2. Pair your computer or phone with `ESP32-MacroPad`.
3. Press keypad buttons (or send `1`-`4` over Serial Monitor to test).
4. On macOS, change `#define MOD_CTRL MOD_GUI` if you want `Cmd` shortcuts instead of `Ctrl`.
