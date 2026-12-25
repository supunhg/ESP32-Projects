# Shared Breadboard Rig

Wire this breadboard layout once and run most projects in this repository without rewiring jumpers.

## Parts
- 1x ESP32 DevKit V1 (or S2 / S3 / C3 / C6 using [PINOUT_GUIDE.md](PINOUT_GUIDE.md))
- 1x 0.96" SSD1306 or 1.3" SH1106 I2C OLED (128x64)
- 1x 2x2 matrix keypad or 4 momentary push buttons
- 1x MicroSD card module (SPI, 3.3V logic) + FAT32 card (32 GB or smaller)
- Optional: 1x passive piezo buzzer (used by `PocketArcade` and `MacroPadBLE`)

## Schematic (Classic ESP32 DevKit V1)

```text
                        +----------------------+
                        |    ESP32 DevKit V1   |
                        |                      |
  OLED VCC -------------| 3V3              GND |------------- Common GND
  OLED GND -------------| GND           GPIO22 |------------- OLED SCL
  OLED SDA -------------| GPIO21        GPIO18 |------------- SD SCK
                        |               GPIO19 |------------- SD MISO
  Buzzer (+) -----------| GPIO25        GPIO23 |------------- SD MOSI
  Keypad Row 0 (U/D) ---| GPIO26         GPIO5 |------------- SD CS
  Keypad Row 1 (L/R) ---| GPIO27        GPIO32 |------------- Keypad Col 0 (U/L)
                        |               GPIO33 |------------- Keypad Col 1 (D/R)
                        +----------------------+
```

### 2x2 Keypad Layout
```text
  [ U ] [ D ]   <- Row 0 (GPIO 26)
  [ L ] [ R ]   <- Row 1 (GPIO 27)
    ^     ^
  Col 0  Col 1
 (GPIO32)(GPIO33)
```

Using 4 individual push buttons instead of a matrix? Wire one leg of each button to GND and the other to `GPIO 26` (UP), `GPIO 27` (DOWN), `GPIO 32` (LEFT), `GPIO 33` (RIGHT), then set `#define INPUT_MODE_BUTTONS 1`.

## Voltage Notes
- Power the OLED from 3.3V.
- Many MicroSD breakouts have a 5V-to-3.3V regulator on `VCC`; only power `VCC` from 5V/VIN if the board also has a 3.3V level shifter.
- ESP32 GPIOs are 3.3V only.

## Compatible Projects on This Rig
1. **BoardDoctor**: checks I2C, SD, WiFi, ADC, and CPU.
2. **FileExplorer v2.0**: browse folders, view text and hex dumps.
3. **PocketArcade**: 5 games with optional buzzer audio.
4. **OLED Demoscene**: 4D tesseract, torus, starfield, plasma, matrix rain, boids.
5. **WiFiSpectrumAnalyzer**: channel graph on OLED + web UI.
6. **TelemetryHub**: sensor/system dashboard on OLED + web UI.
7. **MacroPadBLE**: BLE HID macro deck.
8. **PhantomFox Mk.I**: archived lab auditing suite.
