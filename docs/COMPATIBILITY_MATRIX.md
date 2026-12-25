# Compatibility Matrix

Board, core, and display compatibility across all projects in `ESP32-Projects`.

## Board & Framework Matrix

| Project | ESP32 | ESP32-S2 | ESP32-S3 | ESP32-C3 | ESP32-C6 | ESP32-H2 | Arduino v2.x | Arduino v3.x | PlatformIO | MicroPython |
|---|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| BoardDoctor | Yes | Yes | Yes | Yes | Yes | No WiFi | Yes | Yes | Yes | Yes (`HardwareDiag.py`) |
| WiFiSpectrumAnalyzer | Yes | Yes | Yes | Yes | Yes | No | Yes | Yes | Yes | - |
| PocketArcade | Yes | Yes | Yes | Yes | Yes | Yes | Yes | Yes | Yes | - |
| TelemetryHub | Yes | Yes | Yes | Yes | Yes | No | Yes | Yes | Yes | - |
| MacroPadBLE | Yes | No BLE | Yes | Yes | Yes | Yes | Yes | Yes | Yes | - |
| FileExplorer v2.0 | Yes | Yes | Yes | Shared pins | Yes | Yes | Yes | Yes | Yes | - |
| OLED Demoscene | Yes | Yes | Yes | Yes | Yes | Yes | Yes | Yes | Yes | Yes (`HyperCube.py`, `DemosceneSuite.py`) |
| PhantomFox Mk.I | Yes | Limited | Limited | Limited | Limited | No | Yes | API caveats | Yes | - |

Pin defaults and `#if ESP_ARDUINO_VERSION_MAJOR >= 3` guards live in [`common/esp32_board_config.h`](../common/esp32_board_config.h). Physical pin labels differ between devkit boards, so check your silkscreen and [PINOUT_GUIDE.md](PINOUT_GUIDE.md).

## Display Support

| Controller | Typical Size | I2C Address | Arduino | MicroPython |
|---|---|---|---|---|
| SSD1306 | 0.96" 128x64 | `0x3C` / `0x3D` (auto) | Default (`OLED_DRIVER_SH1106=0`) | Auto (`ssd1306` or `ssd1306_compat.py`) |
| SH1106G / SH1106 | 1.3" 128x64 | `0x3C` / `0x3D` (auto) | `-DOLED_DRIVER_SH1106=1` + `Adafruit SH110X` | `driver="sh1106"` via `ssd1306_compat.py` |
| None (headless) | - | - | Serial / Web UI fallback | Prints I2C scan results and exits |

## Minimum Hardware

| Project | Runs on Bare ESP32? | Optional Hardware | Wokwi Files |
|---|:---:|---|:---:|
| BoardDoctor | Yes (Serial CLI) | OLED, MicroSD | Yes |
| WiFiSpectrumAnalyzer | Yes (Web UI) | OLED, BOOT button | - |
| TelemetryHub | Yes (`[SIM]` + Web UI) | OLED, AHT20, battery divider | - |
| OLED Demoscene | Needs OLED | BOOT button cycles modes | Yes |
| PocketArcade | Needs OLED (Serial WASD works) | 2x2 keypad or 4 buttons, buzzer | Yes |
| FileExplorer v2.0 | Serial + SD works | OLED, 2x2 keypad | Yes |
| MacroPadBLE | Keys or Serial test | 2x2 keypad, OLED | - |
| PhantomFox Mk.I | Needs OLED + Keypad + SD | - | - |

## Arduino-ESP32 v2.x vs v3.x Handling

| v3.x Change | Handling |
|---|---|
| `ledcSetup` / `ledcAttachPin` removed | Uses `tone()` / `noTone()` via `buzzerPlay()` / `buzzerStop()` |
| BLE `std::string` changed to `String` | `#if ESP32_PROJECTS_CORE_MAJOR >= 3` shim in `MacroPadBLE` |
| `entry.name()` path format differences | Normalized with `baseFileName()` in `esp32_board_config.h` |
| `hallRead()` removed | Not used anywhere in the repo |
| `temperatureRead()` IDF v5 driver | Wrapped by `readChipTemperatureC()` |
| USB CDC `Serial` on S2/S3/C3/C6 | `beginBoardSerial()` waits up to 1.5 s when `ARDUINO_USB_CDC_ON_BOOT=1` |
| `WIFI_AUTH_WPA3_PSK` / `WIFI_AUTH_WPA2_WPA3_PSK` | Guarded with `#ifdef` in `WiFiSpectrumAnalyzer` |
