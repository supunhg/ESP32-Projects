"""
DemosceneSuite.py - 6 Real-Time OLED Visualizers in One MicroPython Script!

Scenes:
  1. 4D Tesseract (inside-out rotating hypercube)
  2. 3D Spinning Torus (dithered pixel donut math)
  3. Warp Starfield (hyperspace star streaks)
  4. Matrix Digital Rain (falling cyber columns)
  5. Plasma Interference (real-time trig waves)
  6. Lissajous Oscilloscope (harmonic phase curves)

Controls:
  - Press BOOT button to switch scene (hold >1s to toggle auto-cycle demo reel!)
"""

import math
import random
import sys
import time

for _p in ("/lib", "lib"):
    if _p not in sys.path:
        sys.path.append(_p)

from board_pins import init_oled, init_button

oled, i2c, addr, chip = init_oled(128, 64, driver="auto")
btn = init_button()

# Precomputed 4D tesseract geometry
TESS_V = [(x, y, z, w) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1) for w in (-1, 1)]
TESS_E = [
    (i, j) for i in range(16) for j in range(i + 1, 16)
    if sum(1 for a, b in zip(TESS_V[i], TESS_V[j]) if a != b) == 1
]

# Starfield state
stars = [[random.uniform(-64, 64), random.uniform(-32, 32), random.uniform(8, 64)] for _ in range(42)]

# Matrix rain columns (16 cols across 128px)
COLS = 16
rain_y = [random.randint(-20, 64) for _ in range(COLS)]
rain_v = [random.randint(2, 5) for _ in range(COLS)]
GLYPHS = "01XZ#@$%*+<>~"

SCENES = ("TESSERACT", "TORUS", "STARFIELD", "MATRIX", "PLASMA", "LISSAJOUS")
scene = 0
auto_cycle = True
scene_start = time.ticks_ms()
last_press = 0
t = 0.0
fps_ema = 0.0
last_ms = time.ticks_ms()


def draw_tesseract(tt):
    s1, c1 = math.sin(tt), math.cos(tt)
    s2, c2 = math.sin(tt * 0.7), math.cos(tt * 0.7)
    s3, c3 = math.sin(tt * 0.45), math.cos(tt * 0.45)
    pts = []
    for x, y, z, w in TESS_V:
        x, y = x * c1 - y * s1, x * s1 + y * c1
        x, w = x * c2 - w * s2, x * s2 + w * c2
        z, w = z * c3 - w * s3, z * s3 + w * c3
        d4 = 2.8 / (2.8 - w)
        x3, y3, z3 = x * d4, y * d4, z * d4
        d3 = 3.5 / (3.5 - z3)
        pts.append((int(64 + x3 * d3 * 21), int(34 + y3 * d3 * 21)))
    for i, j in TESS_E:
        oled.line(pts[i][0], pts[i][1], pts[j][0], pts[j][1], 1)


def draw_torus(tt):
    cA, sA = math.cos(tt), math.sin(tt)
    cB, sB = math.cos(tt * 0.6), math.sin(tt * 0.6)
    R1, R2 = 1.0, 2.1
    # Lightweight step sizes for crisp smooth OLED FPS
    th = 0.0
    while th < 6.283:
        ct, st = math.cos(th), math.sin(th)
        ph = 0.0
        while ph < 6.283:
            cp, sp = math.cos(ph), math.sin(ph)
            cx = R2 + R1 * ct
            cy = R1 * st
            x = cx * (cB * cp + sA * sB * sp) - cy * cA * sB
            y = cx * (sB * cp - sA * cB * sp) + cy * cA * cB
            z = 5.2 + cA * cx * sp + cy * sA
            ooz = 1.0 / z
            xp = int(64 + 62 * ooz * x)
            yp = int(34 - 50 * ooz * y)
            lum = cp * ct * sB - cA * ct * sp - sA * st + cB * (cA * st - ct * sA * sp)
            if lum > 0.05 and 0 <= xp < 128 and 0 <= yp < 64:
                oled.pixel(xp, yp, 1)
                if lum > 0.65 and xp + 1 < 128:
                    oled.pixel(xp + 1, yp, 1)
            ph += 0.42
        th += 0.42


def draw_starfield():
    for s in stars:
        old_x = int(64 + (s[0] / s[2]) * 48)
        old_y = int(32 + (s[1] / s[2]) * 48)
        s[2] -= 1.8
        if s[2] <= 1.5:
            s[0] = random.uniform(-64, 64)
            s[1] = random.uniform(-32, 32)
            s[2] = 64.0
            continue
        nx = int(64 + (s[0] / s[2]) * 48)
        ny = int(32 + (s[1] / s[2]) * 48)
        if 0 <= nx < 128 and 0 <= ny < 64:
            oled.line(old_x, old_y, nx, ny, 1)


def draw_matrix():
    for c in range(COLS):
        y = rain_y[c]
        x = c * 8
        for k in range(4):
            gy = y - k * 8
            if 8 <= gy < 64:
                ch = GLYPHS[(c * 7 + gy + int(t * 20)) % len(GLYPHS)]
                oled.text(ch, x, gy, 1)
        rain_y[c] += rain_v[c]
        if rain_y[c] > 88:
            rain_y[c] = random.randint(-28, 0)
            rain_v[c] = random.randint(2, 5)


def draw_plasma(tt):
    # Bayer-style 2x2 thresholded interference field at 4x4 blocks for high FPS
    for by in range(10, 62, 3):
        v1 = math.sin(by * 0.14 + tt * 1.6)
        for bx in range(0, 128, 3):
            val = v1 + math.sin(bx * 0.11 - tt * 1.3) + math.sin((bx + by) * 0.08 + tt)
            if val > 0.7:
                oled.fill_rect(bx, by, 3, 3, 1)
            elif val > -0.1:
                oled.pixel(bx, by, 1)
                oled.pixel(bx + 1, by + 1, 1)


def draw_lissajous(tt):
    prev = None
    a = 3
    b = 2 + (1 if math.sin(tt * 0.35) > 0 else 0)
    for i in range(96):
        u = i * 0.068
        px = int(64 + math.sin(a * u + tt) * 48)
        py = int(35 + math.sin(b * u) * 24)
        if prev is not None:
            oled.line(prev[0], prev[1], px, py, 1)
        prev = (px, py)


print("DemosceneSuite ready on {} (OLED @ 0x{:02X})".format(chip, addr))

try:
    while True:
        now = time.ticks_ms()
        dt = time.ticks_diff(now, last_ms)
        last_ms = now
        if dt > 0:
            fps_ema = 1000.0 / dt if fps_ema == 0 else fps_ema * 0.85 + (1000.0 / dt) * 0.15

        if btn.value() == 0 and time.ticks_diff(now, last_press) > 250:
            press_t = now
            while btn.value() == 0:
                time.sleep_ms(10)
            held = time.ticks_diff(time.ticks_ms(), press_t)
            last_press = time.ticks_ms()
            if held > 900:
                auto_cycle = not auto_cycle
            else:
                scene = (scene + 1) % len(SCENES)
            scene_start = last_press

        if auto_cycle and time.ticks_diff(now, scene_start) > 8000:
            scene = (scene + 1) % len(SCENES)
            scene_start = now

        oled.fill(0)
        t += 0.06
        if scene == 0:
            draw_tesseract(t)
        elif scene == 1:
            draw_torus(t)
        elif scene == 2:
            draw_starfield()
        elif scene == 3:
            draw_matrix()
        elif scene == 4:
            draw_plasma(t)
        else:
            draw_lissajous(t)

        # Crisp minimal top HUD
        oled.fill_rect(0, 0, 128, 9, 0)
        tag = ("*" if auto_cycle else "") + SCENES[scene]
        oled.text(tag, 0, 0)
        oled.text("{:2d}".format(int(fps_ema)), 112, 0)
        oled.show()
except KeyboardInterrupt:
    oled.fill(0)
    oled.text("Demo Stopped", 16, 28)
    oled.show()
