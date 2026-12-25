# TelemetryHub - Offline IoT Dashboard & Sensor Auto-Detect

ESP32 environment and system monitor with a local web UI, SVG sparklines, NVS-saved alert thresholds, and a built-in AHT20 I2C driver. Runs in clearly labeled `[SIM]` demo mode if no ambient sensor is wired.

## Features
- Always reports real ESP32 die temperature, free heap, uptime, and optional battery ADC. Uses simulated ambient temperature/humidity (`[SIM]`) until an AHT20 (`0x38`) is detected.
- Built-in AHT20 I2C readout (no external sensor library needed). Probes `0x76`/`0x77` for Bosch BME/BMP sensors.
- Offline dark-mode web UI at `http://192.168.4.1` (or `http://esp32-hub.local`).
- Rolling 40-sample SVG sparkline charts for temperature, humidity, and free heap.
- Editable alert threshold persisted in NVS flash (`Preferences.h`), lights onboard LED when exceeded.
- JSON API and CSV export: `GET /api/telemetry`, `POST /api/config?alertTemp=30.5`.
- Optional auto-detected OLED (SSD1306 / SH1106), cycle pages with `BOOT`.

## Quick Start
1. Flash `TelemetryHub/TelemetryHub.ino` (Arduino IDE or `pio run -e telemetry_hub_esp32dev -t upload`).
2. Connect to WiFi `ESP32-Telemetry` (password: `telemetry123`).
3. Open `http://192.168.4.1`.

Set `STA_SSID` / `STA_PASS` to connect to a home router instead of running SoftAP mode.
