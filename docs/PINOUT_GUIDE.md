# Pinout Guide Across ESP32 Variants

Each sketch includes `esp32_board_config.h` (synced from [`common/esp32_board_config.h`](../common/esp32_board_config.h)) to pick safe default GPIOs for the active chip target at compile time.

## Default Pin Matrix

| Signal | ESP32 (Classic) | ESP32-S2 | ESP32-S3 | ESP32-C3 | ESP32-C6 | ESP32-H2 |
|---|---:|---:|---:|---:|---:|---:|
| I2C SDA (OLED / Sensors) | 21 | 8 | 8 | 4 | 6 | 12 |
| I2C SCL (OLED / Sensors) | 22 | 9 | 9 | 5 | 7 | 22 |
| SPI SCK (MicroSD) | 18 | 36 | 12 | 6 | 19 | 4 |
| SPI MISO (MicroSD) | 19 | 37 | 13 | 2* | 20 | 0 |
| SPI MOSI (MicroSD) | 23 | 35 | 11 | 7 | 18 | 5 |
| SD CS | 5 | 34 | 10 | 10 | 21 | 1 |
| Keypad Row 0 / Btn UP | 26 | 4 | 4 | 0 | 2 | 2 |
| Keypad Row 1 / Btn DOWN | 27 | 5 | 5 | 1 | 3 | 3 |
| Keypad Col 0 / Btn LEFT | 32 | 6 | 6 | 3 | 4 | 10 |
| Keypad Col 1 / Btn RIGHT | 33 | 7 | 7 | 8* | 5 | 11 |
| ACTION / BOOT | 0 | 0 | 0 | 9 | 9 | 9 |
| Passive Buzzer | 25 | 16 | 14 | -1 (disabled) | 15 | 25 |
| Status LED | 2 | 15 | -1 (NeoPixel) | 8* (active low) | -1 (NeoPixel) | -1 |
| Battery ADC (ADC1) | 34 | 1 | 1 | 0 | 0 | -1 |

`*` ESP32-C3 has fewer non-strapping GPIOs exposed. GPIO 2 and GPIO 8 are strapping pins; leave buttons unpressed during reset or boot.

## Pins to Avoid

| Chip | Avoid | Reason |
|---|---|---|
| ESP32 | 6-11 | Internal SPI Flash |
| ESP32 | 34, 35, 36, 39 | Input-only (no internal pull-up/pull-down) |
| ESP32 | 0, 2, 12, 15 | Strapping pins (GPIO 12 pulled high breaks boot) |
| ESP32-S2 | 26-32 | Internal SPI Flash / PSRAM |
| ESP32-S2 | 19, 20 | Native USB D- / D+ |
| ESP32-S3 | 26-37 | Internal Flash / Octal PSRAM (N16R8 / N8R8) |
| ESP32-S3 | 19, 20 | Native USB D- / D+ |
| ESP32-C3 | 11-17 | Internal SPI Flash |
| ESP32-C3 | 18, 19 | Native USB D- / D+ |
| ESP32-C6 | 12, 13 | Native USB D- / D+ |
| ESP32-C6 | 16, 17 | Default UART0 TX/RX |

## Overriding Pins

### PlatformIO
```ini
build_flags =
    -DPIN_I2C_SDA=17
    -DPIN_I2C_SCL=18
    -DOLED_DRIVER_SH1106=1
```

### Arduino IDE
Add `#define` overrides above `#include "esp32_board_config.h"` in the sketch (or edit the sketch's local `esp32_board_config.h`):
```cpp
#define PIN_I2C_SDA 17
#define PIN_I2C_SCL 18
#define OLED_DRIVER_SH1106 1
#include "esp32_board_config.h"
```
