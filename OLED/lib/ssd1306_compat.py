"""
ssd1306_compat.py - Zero-dependency MicroPython SSD1306 & SH1106 I2C OLED driver.

Drop into /lib/ or beside your script so MicroPython projects work immediately
without needing `mip`/`upip` or external downloads.
License: MIT
"""

from micropython import const
import framebuf

_SET_CONTRAST = const(0x81)
_SET_ENTIRE_ON = const(0xA4)
_SET_NORM_INV = const(0xA6)
_SET_DISP = const(0xAE)
_SET_MEM_ADDR = const(0x20)
_SET_COL_ADDR = const(0x21)
_SET_PAGE_ADDR = const(0x22)
_SET_DISP_START_LINE = const(0x40)
_SET_SEG_REMAP = const(0xA0)
_SET_MUX_RATIO = const(0xA8)
_SET_COM_OUT_DIR = const(0xC0)
_SET_DISP_OFFSET = const(0xD3)
_SET_COM_PIN_CFG = const(0xDA)
_SET_DISP_CLK_DIV = const(0xD5)
_SET_PRECHARGE = const(0xD9)
_SET_VCOM_DESEL = const(0xDB)
_SET_CHARGE_PUMP = const(0x8D)


class SSD1306_I2C(framebuf.FrameBuffer):
    """Minimal I2C driver for 128x64 and 128x32 SSD1306 OLED modules."""

    def __init__(self, width, height, i2c, addr=0x3C, external_vcc=False):
        self.width = width
        self.height = height
        self.i2c = i2c
        self.addr = addr
        self.external_vcc = external_vcc
        self.pages = self.height // 8
        self.buffer = bytearray(self.pages * self.width)
        self._tmp = bytearray(2)
        self._write_list = [b"\x40", self.buffer]
        super().__init__(self.buffer, self.width, self.height, framebuf.MONO_VLSB)
        self.init_display()

    def write_cmd(self, cmd):
        self._tmp[0] = 0x80
        self._tmp[1] = cmd
        self.i2c.writeto(self.addr, self._tmp)

    def init_display(self):
        cmds = (
            _SET_DISP | 0x00,
            _SET_MEM_ADDR, 0x00,
            _SET_DISP_START_LINE | 0x00,
            _SET_SEG_REMAP | 0x01,
            _SET_MUX_RATIO, self.height - 1,
            _SET_COM_OUT_DIR | 0x08,
            _SET_DISP_OFFSET, 0x00,
            _SET_COM_PIN_CFG, 0x02 if self.width > 2 * self.height else 0x12,
            _SET_DISP_CLK_DIV, 0x80,
            _SET_PRECHARGE, 0x22 if self.external_vcc else 0xF1,
            _SET_VCOM_DESEL, 0x30,
            _SET_CONTRAST, 0xFF,
            _SET_ENTIRE_ON,
            _SET_NORM_INV,
            _SET_CHARGE_PUMP, 0x10 if self.external_vcc else 0x14,
            _SET_DISP | 0x01,
        )
        for cmd in cmds:
            self.write_cmd(cmd)
        self.fill(0)
        self.show()

    def poweroff(self):
        self.write_cmd(_SET_DISP | 0x00)

    def poweron(self):
        self.write_cmd(_SET_DISP | 0x01)

    def contrast(self, value):
        self.write_cmd(_SET_CONTRAST)
        self.write_cmd(value & 0xFF)

    def invert(self, invert):
        self.write_cmd(_SET_NORM_INV | (1 if invert else 0))

    def show(self):
        x0 = 0
        x1 = self.width - 1
        if self.width == 64:
            x0 += 32
            x1 += 32
        self.write_cmd(_SET_COL_ADDR)
        self.write_cmd(x0)
        self.write_cmd(x1)
        self.write_cmd(_SET_PAGE_ADDR)
        self.write_cmd(0)
        self.write_cmd(self.pages - 1)
        self.i2c.writevto(self.addr, self._write_list)


class SH1106_I2C(framebuf.FrameBuffer):
    """Minimal I2C driver for 1.3-inch 128x64 SH1106 OLED modules (2-px offset)."""

    def __init__(self, width, height, i2c, addr=0x3C):
        self.width = width
        self.height = height
        self.i2c = i2c
        self.addr = addr
        self.pages = self.height // 8
        self.buffer = bytearray(self.pages * self.width)
        self._tmp = bytearray(2)
        self._page_buf = bytearray(self.width + 1)
        self._page_buf[0] = 0x40
        super().__init__(self.buffer, self.width, self.height, framebuf.MONO_VLSB)
        self.init_display()

    def write_cmd(self, cmd):
        self._tmp[0] = 0x80
        self._tmp[1] = cmd
        self.i2c.writeto(self.addr, self._tmp)

    def init_display(self):
        for cmd in (
            0xAE, 0x02, 0x10, 0x40, 0xB0,
            0x81, 0xCF, 0xA1, 0xA6, 0xA8, 0x3F,
            0xAD, 0x8B, 0x33, 0xC8, 0xD3, 0x00,
            0xD5, 0x80, 0xD9, 0x1F, 0xDA, 0x12,
            0xDB, 0x40, 0xAF,
        ):
            self.write_cmd(cmd)
        self.fill(0)
        self.show()

    def poweroff(self):
        self.write_cmd(0xAE)

    def poweron(self):
        self.write_cmd(0xAF)

    def contrast(self, value):
        self.write_cmd(0x81)
        self.write_cmd(value & 0xFF)

    def invert(self, invert):
        self.write_cmd(0xA7 if invert else 0xA6)

    def show(self):
        w = self.width
        mv = memoryview(self.buffer)
        pb = memoryview(self._page_buf)
        for page in range(self.pages):
            self.write_cmd(0xB0 + page)
            self.write_cmd(0x02)  # SH1106 RAM column offset = 2
            self.write_cmd(0x10)
            start = page * w
            pb[1:] = mv[start:start + w]
            self.i2c.writeto(self.addr, self._page_buf)
