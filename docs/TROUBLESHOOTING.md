# Troubleshooting Guide

Common ESP32 wiring, flashing, and runtime issues.

## 1. Upload Fails: `Failed to connect to ESP32: No serial data received`
- Hold `BOOT` when `Connecting...` appears, then release once flashing starts.
- Confirm your USB cable carries data (not charge-only).
- Install drivers for CP2102 (Silicon Labs) or CH340/CH9102 (WCH).

## 2. Blank Serial Monitor on ESP32-S2 / S3 / C3 / C6
- Native USB chips need `USB CDC On Boot = Enabled` in Arduino IDE (*Tools -> USB CDC On Boot -> Enabled*), or in `platformio.ini`:
  ```ini
  -DARDUINO_USB_MODE=1
  -DARDUINO_USB_CDC_ON_BOOT=1
  ```

## 3. OLED Stays Blank
- Run `BoardDoctor`. It scans `0x01-0x7F` and prints the responding address (`0x3C` vs `0x3D`) and likely controller name.
- Check SDA/SCL aren't swapped (ESP32: 21/22, S3: 8/9, C3: 4/5).
- Verify 3.3V and GND continuity.

## 4. OLED Shows Garbage or Shifted Columns
- You likely have a 1.3" SH1106 instead of a 0.96" SSD1306.
- In Arduino sketches, set `#define OLED_DRIVER_SH1106 1` and install `Adafruit SH110X`.
- In MicroPython, pass `driver="sh1106"` to `init_oled()`.

## 5. MicroSD Fails to Mount (`SD init failed`)
- Format the card as FAT32 (cards larger than 32 GB default to exFAT; use 32 GB or smaller, or reformat to FAT32).
- Breakouts with an onboard AMS1117 3.3V regulator often brown out when fed 3.3V; only use 5V/VIN if the module includes a 3.3V level shifter.
- Keep SPI jumper wires short (under 15 cm).

## 6. Reboot Loop (`Brownout detector was triggered`)
- WiFi TX bursts pull 250-400 mA spikes.
- Try a shorter/better USB cable or add a 100-470 uF electrolytic capacitor between `3V3` and `GND`.

## 7. `Guru Meditation Error: Core 1 panic'ed`
- Common causes: calling blocking I/O (like `SD.open()`) inside an ISR or WiFi RX callback, indexing an empty array, or stack overflow.
- Decode backtraces with ESP Exception Decoder or PlatformIO's `esp32_exception_decoder` filter.

## 8. `analogRead()` Returns Bad Values With WiFi Active
- On classic ESP32, ADC2 cannot be used while WiFi is enabled. Use ADC1 pins (`GPIO 32-39` on ESP32, `GPIO 1-10` on S3, `GPIO 0-4` on C3).

## 9. `MacroPadBLE` Fails to Compile on ESP32-S2
- ESP32-S2 does not include Bluetooth hardware. Use ESP32, ESP32-S3, ESP32-C3, or ESP32-C6.

## 10. Arduino-ESP32 v3.x Errors (`ledcSetup`, `std::string`, etc.)
- The new and updated sketches here support both v2.x and v3.x.
- For older third-party libraries (such as `ESP32-BLE-Keyboard`), either use `MacroPadBLE` or downgrade the ESP32 core to `2.0.17`.

## 11. `ImportError: no module named 'ssd1306'` in MicroPython
- Copy `OLED/lib/board_pins.py` and `OLED/lib/ssd1306_compat.py` to `/lib/` on the board using Thonny or `mpremote cp`.

## 12. ESP32-C3 / S3 Fails to Boot With Breadboard Attached
- Make sure strapping pins aren't held low/high during reset (for example, don't hold keypad buttons during reset on C3). See [PINOUT_GUIDE.md](PINOUT_GUIDE.md).

## 13. Web UI Does Not Open Automatically
- Connect to the ESP32 SoftAP and open `http://192.168.4.1` directly (mobile phones often skip captive redirect when offline; disable mobile data temporarily if needed).

## 14. `sketch too big` / `text section exceeds available space`
- In Arduino IDE pick *Tools -> Partition Scheme -> Huge APP (3MB No OTA/1MB SPIFFS)* (especially for BLE + OLED builds on 4 MB flash).
- In PlatformIO add `board_build.partitions = huge_app.csv`.

## 15. Still Stuck?
1. Flash `BoardDoctor` and run `all` in Serial Monitor (115200 baud).
2. Run `json` and copy the output.
3. Open a [Bug Report](../.github/ISSUE_TEMPLATE/bug_report.yml) and paste the JSON block.
