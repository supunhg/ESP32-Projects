# MicroPython Firmware & Helpers

MicroPython firmware and OLED helper modules for `OLED/HyperCube.py`, `OLED/DemosceneSuite.py`, and `BoardDoctor/micropython/HardwareDiag.py`.

## Included Firmware

| File | Target | Version | SHA-256 |
|---|---|---|---|
| `Firmware/ESP32_GENERIC-20250415-v1.25.0.bin` | Classic ESP32 (WROOM / DevKit V1) | v1.25.0 (2025-04-15) | `1EB1A88473E32AA6A4D45DC1B5B6AD40BC1F06128E7AA8548E438CFA4633DA1B` |

For ESP32-S2, S3, C3, C6, or H2, download the matching `.bin` from [micropython.org/download](https://micropython.org/download/?mcu=esp32) and use the offset below.

## Flashing (`esptool`)

```bash
pip install esptool mpremote
esptool.py --port COM3 erase_flash
```

| Chip | Offset | Command |
|---|---|---|
| ESP32 | `0x1000` | `esptool.py --chip esp32 --port COM3 --baud 460800 write_flash -z 0x1000 Extras/MicroPython/Firmware/ESP32_GENERIC-20250415-v1.25.0.bin` |
| ESP32-S2 | `0x1000` | `esptool.py --chip esp32s2 --port COM3 write_flash -z 0x1000 <S2_FIRMWARE>.bin` |
| ESP32-S3 | `0x0` | `esptool.py --chip esp32s3 --port COM3 write_flash -z 0x0 <S3_FIRMWARE>.bin` |
| ESP32-C3 | `0x0` | `esptool.py --chip esp32c3 --port COM3 write_flash -z 0x0 <C3_FIRMWARE>.bin` |
| ESP32-C6 | `0x0` | `esptool.py --chip esp32c6 --port COM3 write_flash -z 0x0 <C6_FIRMWARE>.bin` |

(Replace `COM3` with `/dev/ttyUSB0` or `/dev/cu.usbserial-*` on Linux/macOS.)

## Helper Modules

Copy both helpers from `common/micropython/` (also mirrored in `OLED/lib/`) into `/lib/` on the board:

```bash
mpremote fs mkdir :lib
mpremote fs cp common/micropython/board_pins.py :lib/board_pins.py
mpremote fs cp common/micropython/ssd1306_compat.py :lib/ssd1306_compat.py
```

- `board_pins.py`: detects ESP32/S2/S3/C3/C6/H2 pinouts and scans `0x3C` / `0x3D`.
- `ssd1306_compat.py`: SSD1306 and SH1106 I2C driver with no external dependencies.
