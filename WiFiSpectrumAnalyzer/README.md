# WiFiSpectrumAnalyzer - 2.4 GHz Channel Scanner & Web Dashboard

Passive WiFi scanner and channel congestion tool with a self-contained dark-mode web UI and an optional OLED readout. Runs on a bare ESP32 with no external parts required.

## Features
- **2.4 GHz Channel Overlap Graph**: Plots energy envelopes across channels 1-14.
- **Best Channel Check**: Compares congestion across non-overlapping channels 1, 6, and 11.
- **Security Audit (0-100)**: Counts Open, WEP, and legacy WPA networks vs WPA2/WPA3.
- **Offline Web UI**: Served directly from flash at `http://192.168.4.1` (or `http://esp32-spectrum.local`), no CDN assets required.
- **JSON API & CSV Export**: `/api/scan`, `/api/system`, and browser CSV download.
- **Optional OLED UI**: Auto-detected (`0x3C` / `0x3D`), cycles 3 screens with `BOOT` (channel bars, strongest APs, security summary/IP).
- **Targets**: ESP32, S2, S3, C3, C6 on Arduino-ESP32 v2.x and v3.x (ESP32-H2 has no WiFi).

## Quick Start
1. Flash `WiFiSpectrumAnalyzer/WiFiSpectrumAnalyzer.ino` (Arduino IDE or `pio run -e wifi_spectrum_esp32dev -t upload`).
2. Optional: set `#define ENABLE_OLED 0` to compile without display libraries.
3. Connect to WiFi `ESP32-Spectrum` (password: `spectrum123`).
4. Open `http://192.168.4.1`.

To join an existing WiFi network instead of starting a SoftAP, set `STA_SSID` and `STA_PASS` at the top of the sketch or via PlatformIO `build_flags`.

## Note
Uses standard `WiFi.scanNetworks()` discovery only. No deauth injection or packet sniffing.
