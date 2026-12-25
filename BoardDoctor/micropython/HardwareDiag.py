"""
HardwareDiag.py - MicroPython Companion to BoardDoctor

Works on ESP32, ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2 with zero
external hardware! Prints chip specs, memory/flash usage, I2C bus scan with
module identification, and an optional 2.4 GHz WiFi radio quick scan.
"""

import gc
import os
import sys
import time

for _p in ("/lib", "lib"):
    if _p not in sys.path:
        sys.path.append(_p)

from board_pins import detect_chip, get_pins, create_i2c

I2C_NAMES = {
    0x23: "BH1750 Light Sensor",
    0x27: "LCD I2C Backpack",
    0x29: "VL53L0X ToF",
    0x38: "AHT10/AHT20 Temp+Hum",
    0x3C: "SSD1306 / SH1106 OLED",
    0x3D: "SSD1306 / SH1106 OLED (alt)",
    0x40: "INA219 / Si7021",
    0x44: "SHT3x/SHT4x Temp+Hum",
    0x48: "ADS1115 ADC",
    0x57: "MAX30102 / EEPROM",
    0x68: "MPU6050 IMU / DS3231 RTC",
    0x76: "BME280 / BMP280",
    0x77: "BME280 / BMP280 (alt)",
}


def run():
    chip = detect_chip()
    pins = get_pins(chip)
    print("\n=== MicroPython HardwareDiag ===")
    print("Target   :", chip)
    print("Machine  :", os.uname().machine)
    print("Firmware :", os.uname().version)
    print("Defaults : SDA={} SCL={} BOOT={} LED={}".format(
        pins["sda"], pins["scl"], pins["button"], pins["led"]))

    gc.collect()
    free_ram = gc.mem_free()
    alloc_ram = gc.mem_alloc()
    print("RAM      : {:.1f} KB free / {:.1f} KB total".format(
        free_ram / 1024, (free_ram + alloc_ram) / 1024))

    try:
        st = os.statvfs("/")
        free_fs = st[0] * st[3]
        total_fs = st[0] * st[2]
        print("Flash FS : {:.1f} KB free / {:.1f} KB total".format(
            free_fs / 1024, total_fs / 1024))
    except OSError:
        print("Flash FS : unavailable")

    print("\n--- I2C Scan (SDA={}, SCL={}) ---".format(pins["sda"], pins["scl"]))
    i2c = create_i2c(freq=100000)
    found = i2c.scan()
    if not found:
        print("  No I2C devices found.")
    else:
        for addr in found:
            print("  0x{:02X} -> {}".format(addr, I2C_NAMES.get(addr, "Unknown device")))

    if chip != "ESP32-H2":
        print("\n--- WiFi Quick Scan ---")
        try:
            import network
            sta = network.WLAN(network.STA_IF)
            sta.active(True)
            t0 = time.ticks_ms()
            nets = sta.scan()
            dt = time.ticks_diff(time.ticks_ms(), t0)
            print("  Found {} AP(s) in {} ms".format(len(nets), dt))
            nets.sort(key=lambda n: n[3], reverse=True)
            for n in nets[:6]:
                ssid = n[0].decode("utf-8", "ignore") or "<hidden>"
                print("    Ch {:2d} | {:4d} dBm | {}".format(n[2], n[3], ssid))
        except Exception as exc:
            print("  WiFi scan skipped:", exc)

    print("\nDone.")


if __name__ == "__main__":
    run()
