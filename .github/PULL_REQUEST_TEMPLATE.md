## Summary
<!-- What does this PR add, fix, or improve? -->

## Type of Change
- [ ] New ESP32 project (C++ / MicroPython)
- [ ] Bug fix or stability improvement
- [ ] Board / Core compatibility update (ESP32, S2, S3, C3, C6, H2, Arduino v2/v3)
- [ ] Documentation / Wiring / Wokwi update

## Hardware Tested
- **Board**: <!-- e.g. ESP32 DevKit V1 / S3 DevKitC-1 / C3 SuperMini -->
- **Framework / Core**: <!-- e.g. Arduino-ESP32 v3.x / PlatformIO / MicroPython v1.25.0 -->
- **Display / Peripherals**: <!-- e.g. SSD1306 0x3C / SH1106 / Headless -->

## Checklist
- [ ] `python tools/sync_common.py --check` passes cleanly
- [ ] No hardcoded chip-unsafe GPIOs (uses `esp32_board_config.h` or `board_pins.py`)
- [ ] Project README & Compatibility Matrix updated (if applicable)
- [ ] Safe, educational, and authorized-use compliant
