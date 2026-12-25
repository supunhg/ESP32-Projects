"""
HyperCube.py - v2.0.0 - 4D Tesseract Visualization for MicroPython OLEDs

Upgrades in v2.0:
- Fixed broken FPS counter (uses ticks_diff EMA instead of 1/uptime!)
- Cross-chip board detection + I2C address auto-scan (0x3C / 0x3D)
- Works with bundled ssd1306_compat.py (no external mip install needed!)
- Proper depth-based perspective + screen bounds clipping
- Optional BOOT button cycles presets (normal / hyper / glitch / paused)
- Clean KeyboardInterrupt shutdown
"""

import math
import random
import sys
import time

# Allow importing helpers from ./lib when copied to ESP32 root
for _p in ("/lib", "lib"):
    if _p not in sys.path:
        sys.path.append(_p)

from board_pins import init_oled, init_button

# Initialize display & optional BOOT button
oled, i2c, addr, chip = init_oled(128, 64, driver="auto")
btn = init_button()
print("HyperCube v2.0 ready on {} (OLED @ 0x{:02X})".format(chip, addr))

# 16 vertices of a 4D hypercube (tesseract)
VERTICES = [
    (x, y, z, w)
    for x in (-1, 1)
    for y in (-1, 1)
    for z in (-1, 1)
    for w in (-1, 1)
]

# 32 edges connecting vertices that differ in exactly one coordinate
EDGES = [
    (i, j)
    for i in range(16)
    for j in range(i + 1, 16)
    if sum(1 for a, b in zip(VERTICES[i], VERTICES[j]) if a != b) == 1
]

# Particle field in 3D space
particles = [
    [
        random.uniform(-2.0, 2.0),
        random.uniform(-2.0, 2.0),
        random.uniform(-2.0, 2.0),
        random.uniform(-0.025, 0.025),
        random.uniform(-0.025, 0.025),
        random.uniform(-0.025, 0.025),
        random.randint(40, 160),
    ]
    for _ in range(24)
]

MODES = ("NORMAL", "HYPER", "GLITCH", "HOLD")
mode_idx = 0
last_btn_ms = 0

angle = 0.0
fps_ema = 0.0
last_frame = time.ticks_ms()

try:
    while True:
        now = time.ticks_ms()
        dt_ms = time.ticks_diff(now, last_frame)
        last_frame = now
        if dt_ms > 0:
            inst_fps = 1000.0 / dt_ms
            fps_ema = inst_fps if fps_ema == 0.0 else (fps_ema * 0.85 + inst_fps * 0.15)

        # Debounced BOOT button cycles speed/effect mode
        if btn.value() == 0 and time.ticks_diff(now, last_btn_ms) > 280:
            last_btn_ms = now
            mode_idx = (mode_idx + 1) % len(MODES)

        mode = MODES[mode_idx]
        oled.fill(0)

        # Ambient particles
        for p in particles:
            p[0] += p[3]
            p[1] += p[4]
            p[2] += p[5]
            p[6] -= 1
            if p[6] <= 0 or abs(p[0]) > 3.0 or abs(p[1]) > 3.0 or abs(p[2]) > 3.0:
                p[0] = random.uniform(-1.2, 1.2)
                p[1] = random.uniform(-1.2, 1.2)
                p[2] = random.uniform(-1.2, 1.2)
                p[6] = random.randint(40, 160)
            fz = 3.2 / (3.2 - p[2] * 0.6)
            px = int(64 + p[0] * fz * 26)
            py = int(32 + p[1] * fz * 26)
            if 0 <= px < 128 and 0 <= py < 64:
                oled.pixel(px, py, 1)

        # Advance rotation
        if mode == "HYPER":
            angle += 0.075
        elif mode == "HOLD":
            pass
        else:
            angle += 0.03

        s_xy, c_xy = math.sin(angle), math.cos(angle)
        s_xw, c_xw = math.sin(angle * 0.7), math.cos(angle * 0.7)
        s_zw, c_zw = math.sin(angle * 0.5), math.cos(angle * 0.5)

        projected = []
        for x, y, z, w in VERTICES:
            # XY plane rotation
            x, y = x * c_xy - y * s_xy, x * s_xy + y * c_xy
            # XW plane rotation (the "inside-out" 4D morph!)
            x, w = x * c_xw - w * s_xw, x * s_xw + w * c_xw
            # ZW plane rotation
            z, w = z * c_zw - w * s_zw, z * s_zw + w * c_zw

            # 4D -> 3D -> 2D perspective projection
            d4 = 2.8 / (2.8 - w)
            x3, y3, z3 = x * d4, y * d4, z * d4
            d3 = 3.4 / (3.4 - z3)
            sx = int(64 + x3 * d3 * 22)
            sy = int(33 + y3 * d3 * 22)
            projected.append((sx, sy))

        # Draw edges
        for i, j in EDGES:
            x1, y1 = projected[i]
            x2, y2 = projected[j]
            oled.line(x1, y1, x2, y2, 1)

        # Highlight vertices with tiny dots for crisp 3D depth feel
        for sx, sy in projected:
            if 0 <= sx < 127 and 0 <= sy < 63:
                oled.pixel(sx, sy, 1)
                oled.pixel(sx + 1, sy, 1)

        # Glitch scanlines when in GLITCH mode (or rare subtle flash in NORMAL)
        if mode == "GLITCH" and random.random() < 0.35:
            for _ in range(8):
                gx = random.randint(0, 118)
                gy = random.randint(0, 63)
                oled.hline(gx, gy, random.randint(4, 14), 1)
        elif mode == "NORMAL" and random.random() < 0.03:
            gy = random.randint(10, 60)
            oled.hline(random.randint(0, 90), gy, random.randint(6, 18), 1)

        # Minimal HUD
        oled.text("{:2d}FPS".format(int(fps_ema)), 0, 0)
        oled.text(mode, 128 - len(mode) * 8, 0)
        oled.show()
except KeyboardInterrupt:
    oled.fill(0)
    oled.text("HyperCube Off", 12, 28)
    oled.show()
    print("Stopped cleanly.")
