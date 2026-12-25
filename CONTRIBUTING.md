# Contributing to ESP32-Projects

Contributions, bug reports, and board compatibility tests are welcome.

## Ways to Contribute
- **Add a new project** (Arduino C++ or MicroPython)
- **Test & report board compatibility** (ESP32-S2, S3, C3, C6, H2, XIAO, Feather, M5Stack, etc.)
- **Improve docs, wiring diagrams, or Wokwi simulations**
- **Fix bugs or add Arduino-ESP32 v2.x/v3.x compatibility guards**

## Project Checklist (New Submissions)
1. Place your project in a dedicated top-level folder (`MyProject/MyProject.ino` or `MyProject/main.py`).
2. Include `esp32_board_config.h` for cross-chip pin defaults instead of hardcoding GPIOs.
3. Run the sync & validation script before opening a PR:
   ```bash
   python tools/sync_common.py --sync
   python tools/sync_common.py --check
   ```
4. Add a concise `README.md` inside your project folder covering wiring, dependencies, and controls.
5. Keep projects educational, safe, and lawful (offensive network attack payloads will not be accepted).
6. Add your project to `platformio.ini`, `.github/workflows/ci.yml`, and [`docs/COMPATIBILITY_MATRIX.md`](docs/COMPATIBILITY_MATRIX.md).

## Submitting a Bug Report
Flash **[`BoardDoctor`](BoardDoctor/)**, run `json` in the Serial Monitor (115200 baud), and paste the JSON block into the bug report template!
