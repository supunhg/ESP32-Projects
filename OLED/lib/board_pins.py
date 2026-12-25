"""
board_pins.py - Cross-chip MicroPython pin & I2C OLED helper for ESP32-Projects.

Supports: ESP32, ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2.
Tested with MicroPython v1.20+ (including v1.25.0 bundled in Extras/MicroPython).
"""

import os
import sys
from machine import I2C, Pin


def detect_chip():
    """Return a normalized target string based on os.uname().machine."""
    try:
        machine_str = os.uname().machine.upper()
    except AttributeError:
        machine_str = sys.platform.upper()

    for chip in ("ESP32-S3", "ESP32S3", "ESP32-S2", "ESP32S2",
                 "ESP32-C6", "ESP32C6", "ESP32-C3", "ESP32C3",
                 "ESP32-H2", "ESP32H2"):
        if chip in machine_str:
            return chip.replace("ESP32", "ESP32-").replace("--", "-")
    return "ESP32"


PIN_PROFILES = {
    "ESP32":    {"sda": 21, "scl": 22, "button": 0, "led": 2,  "i2c_id": 0},
    "ESP32-S2": {"sda": 8,  "scl": 9,  "button": 0, "led": 15, "i2c_id": 0},
    "ESP32-S3": {"sda": 8,  "scl": 9,  "button": 0, "led": -1, "i2c_id": 0},
    "ESP32-C3": {"sda": 4,  "scl": 5,  "button": 9, "led": 8,  "i2c_id": 0},
    "ESP32-C6": {"sda": 6,  "scl": 7,  "button": 9, "led": -1, "i2c_id": 0},
    "ESP32-H2": {"sda": 12, "scl": 22, "button": 9, "led": -1, "i2c_id": 0},
}


def get_pins(chip=None):
    """Return default safe pin mapping dictionary for the active ESP32 chip."""
    target = chip or detect_chip()
    return dict(PIN_PROFILES.get(target, PIN_PROFILES["ESP32"]))


def create_i2c(sda=None, scl=None, freq=400000, bus_id=None):
    """Create a hardware I2C instance compatible with modern & older MicroPython."""
    pins = get_pins()
    sda_pin = pins["sda"] if sda is None else sda
    scl_pin = pins["scl"] if scl is None else scl
    i2c_id = pins["i2c_id"] if bus_id is None else bus_id

    try:
        return I2C(i2c_id, scl=Pin(scl_pin), sda=Pin(sda_pin), freq=freq)
    except TypeError:
        return I2C(scl=Pin(scl_pin), sda=Pin(sda_pin), freq=freq)


def scan_oled_address(i2c, candidates=(0x3C, 0x3D)):
    """Return first responding OLED I2C address, or None if not attached."""
    found = i2c.scan()
    for addr in candidates:
        if addr in found:
            return addr
    return None


def init_oled(width=128, height=64, driver="auto", sda=None, scl=None, freq=400000):
    """
    Initialize an SSD1306 or SH1106 I2C OLED display with auto address detection.

    Returns (oled, i2c, addr, chip). Raises RuntimeError if no display responds.
    """
    chip = detect_chip()
    i2c = create_i2c(sda=sda, scl=scl, freq=freq)
    addr = scan_oled_address(i2c)
    if addr is None:
        devices = [hex(d) for d in i2c.scan()]
        raise RuntimeError(
            "No OLED found at 0x3C/0x3D on {} (found: {})".format(chip, devices)
        )

    if driver == "sh1106":
        from ssd1306_compat import SH1106_I2C
        oled = SH1106_I2C(width, height, i2c, addr=addr)
    else:
        try:
            from ssd1306 import SSD1306_I2C
            oled = SSD1306_I2C(width, height, i2c, addr=addr)
        except ImportError:
            from ssd1306_compat import SSD1306_I2C
            oled = SSD1306_I2C(width, height, i2c, addr=addr)

    return oled, i2c, addr, chip


def init_button(pin_num=None):
    """Return active-low BOOT/action Pin configured with internal pull-up."""
    if pin_num is None:
        pin_num = get_pins()["button"]
    return Pin(pin_num, Pin.IN, Pin.PULL_UP)
