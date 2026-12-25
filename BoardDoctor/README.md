# BoardDoctor - ESP32 Hardware Diagnostic & Benchmarker

Runs over USB Serial (115200 baud) with no extra hardware required. If an SSD1306 or SH1106 OLED is attached, summaries are mirrored to the screen automatically.

## Features
- **Chip & Memory Report**: Model, revision, core count, CPU MHz, Flash size/speed, PSRAM, Free/Min/Max-block Heap, internal silicon temperature, MAC address, IDF & Arduino core versions, and reset reason (flags brownouts).
- **I2C Bus Scanner** (`0x01-0x7F`): Lookup table covering 28+ common modules (OLEDs, BME280/BMP280, AHT20, SHT3x, MPU6050, DS3231, ADS1115, BH1750, VL53L0X, INA219, PN532, MAX30102, etc.).
- **MicroSD Test**: Reports card type and size, then writes, reads back, and deletes a temporary 16 KB file with KB/s throughput.
- **WiFi Radio Test**: AP count, scan latency, strongest networks (skipped on ESP32-H2).
- **ADC1 Check**: 64-sample min/avg/max/jitter mV readout.
- **CPU Benchmark**: Integer LCG, floating-point loop, CRC32 over 8 KB, and composite score.
- **JSON Export (`json`)**: Outputs a single-line JSON report suitable for bug reports.
- **MicroPython Version**: [`micropython/HardwareDiag.py`](micropython/HardwareDiag.py)

## Quick Start

### Arduino IDE
1. Open `BoardDoctor/BoardDoctor.ino`.
2. Optional: set `#define ENABLE_OLED 0` to compile with no external libraries.
3. Upload and open Serial Monitor at 115200 baud.

### PlatformIO
```bash
pio run -e board_doctor_esp32dev -t upload
pio device monitor -b 115200
```

### MicroPython
```bash
mpremote run BoardDoctor/micropython/HardwareDiag.py
```

## Serial Commands
`info` (`1`) · `i2c` (`2`) · `sd` (`3`) · `wifi` (`4`) · `adc` (`5`) · `bench` (`6`) · `all` (`7`) · `json` (`8`) · `help` (`h`)
