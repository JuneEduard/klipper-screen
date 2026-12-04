#!/usr/bin/env python3
"""Render dark-theme UI mockups for the Klipper screen (320x480).

Requires Pillow and a Montserrat variable font:
    pip install pillow
    MONTSERRAT_TTF=/path/to/Montserrat[wght].ttf python3 tools/render_mockups.py

The font is not vendored. Any Montserrat variable TTF works.
"""
import math
import os
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT_PATH = os.environ.get("MONTSERRAT_TTF", "")
OUT = os.path.join(ROOT, "mockups", "design")

if not FONT_PATH or not os.path.exists(FONT_PATH):
    sys.exit("Set MONTSERRAT_TTF to a Montserrat variable TTF "
             "(e.g. MONTSERRAT_TTF=~/fonts/Montserrat.ttf).")

# Palette (THEME.md)
C = {
    "bg": "#0C1014",
    "surface": "#14181C",
    "raised": "#1C2428",
    "pressed": "#283038",
    "border": "#303840",
    "border_strong": "#404C58",
    "text": "#F4F8FC",
    "text2": "#ACB8C4",
    "muted": "#6C7884",
    "accent": "#20C4D4",
    "accent_hover": "#18A8B8",
    "accent_pressed": "#10909C",
    "accent_subtle": "#0C2C34",
    "accent_on": "#041014",
    "success": "#3CDC84",
    "success_subtle": "#0C301C",
    "warning": "#FCE044",
    "warning_subtle": "#3C3008",
    "error": "#FC4C50",
    "error_subtle": "#3C0C10",
    "info": "#4C9CFC",
    "info_subtle": "#10243C",
    "hotend": "#FC6C38",
    "bed": "#F0A020",
    "chamber": "#C080FC",
    "filament": "#B878FC",
    "fan": "#4C9CFC",
    "track": "#283038",
    "danger_pressed": "#C83034",
    "danger_on": "#FFFFFF",
}

_fonts = {}


def font(size, weight="Regular", s=1):
    key = (size, weight, s)
    if key not in _fonts:
        f = ImageFont.truetype(FONT_PATH, size * s)
        try:
            f.set_variation_by_name(weight)
        except Exception:
            pass
        _fonts[key] = f
    return _fonts[key]


class Canvas:
    def __init__(self, w, h, s=1):
        self.s = s
        self.img = Image.new("RGB", (w * s, h * s), C["bg"])
        self.d = ImageDraw.Draw(self.img)

    def _box(self, x, y, w, h):
        s = self.s
        return [x * s, y * s, (x + w) * s, (y + h) * s]

    def rect(self, x, y, w, h, fill=None, radius=0, outline=None, width=1):
        self.d.rounded_rectangle(
            self._box(x, y, w, h),
            radius=radius * self.s,
            fill=C.get(fill, fill) if fill else None,
            outline=C.get(outline, outline) if outline else None,
            width=max(1, int(width * self.s)),
        )

    def line(self, x0, y0, x1, y1, color, width=1):
        self.d.line(
            [x0 * self.s, y0 * self.s, x1 * self.s, y1 * self.s],
            fill=C.get(color, color),
            width=max(1, int(width * self.s)),
            joint="curve",
        )

    def circle(self, cx, cy, r, fill=None, outline=None, width=1):
        self.d.ellipse(
            self._box(cx - r, cy - r, r * 2, r * 2),
            fill=C.get(fill, fill) if fill else None,
            outline=C.get(outline, outline) if outline else None,
            width=max(1, int(width * self.s)),
        )

    def polygon(self, pts, fill):
        self.d.polygon([(x * self.s, y * self.s) for x, y in pts], fill=C.get(fill, fill))

    def text(self, x, y, txt, size=12, weight="Regular", color="text", anchor="la"):
        self.d.text(
            (x * self.s, y * self.s),
            txt,
            font=font(size, weight, self.s),
            fill=C.get(color, color),
            anchor=anchor,
        )

    def tw(self, txt, size=12, weight="Regular"):
        return self.d.textlength(txt, font=font(size, weight, self.s)) / self.s

    def arc(self, cx, cy, r, start, end, color, width):
        s = self.s
        self.d.arc(
            [(cx - r) * s, (cy - r) * s, (cx + r) * s, (cy + r) * s],
            start=start,
            end=end,
            fill=C.get(color, color),
            width=max(1, int(width * s)),
        )


# ---------------------------------------------------------------- icons

def icon_home(c, cx, cy, col, s=16):
    h = s / 2
    c.polygon([(cx, cy - h), (cx - h, cy + 1), (cx + h, cy + 1)], col)
    c.rect(cx - h * 0.6, cy + 1, h * 1.2, h * 0.9, fill=col, radius=1)


def icon_print(c, cx, cy, col, s=16):
    h = s / 2
    c.rect(cx - h * 0.7, cy - h, h * 1.4, h * 2, fill=None, radius=2, outline=col, width=1.4)
    c.line(cx - h * 0.35, cy - h * 0.35, cx + h * 0.35, cy - h * 0.35, col, 1.4)
    c.line(cx - h * 0.35, cy + h * 0.1, cx + h * 0.35, cy + h * 0.1, col, 1.4)


def icon_prepare(c, cx, cy, col, s=16):
    h = s / 2
    c.line(cx - h, cy, cx + h, cy, col, 1.4)
    c.line(cx, cy - h, cx, cy + h, col, 1.4)
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        c.polygon([(cx + dx * h, cy + dy * h),
                   (cx + dx * (h - 3) - dy * 3, cy + dy * (h - 3) + dx * 3),
                   (cx + dx * (h - 3) + dy * 3, cy + dy * (h - 3) - dx * 3)], col)


def icon_tune(c, cx, cy, col, s=16):
    h = s / 2
    for i, off in enumerate((-h * 0.7, 0, h * 0.7)):
        c.line(cx - h, cy + off, cx + h, cy + off, col, 1.2)
        kx = cx + (-h * 0.35 if i == 0 else (h * 0.25 if i == 1 else -h * 0.1))
        c.circle(kx, cy + off, 2.2, fill=col)


def icon_more(c, cx, cy, col, s=16):
    for dx in (-5, 0, 5):
        c.circle(cx + dx, cy, 1.8, fill=col)


ICONS = [icon_home, icon_print, icon_prepare, icon_tune, icon_more]
NAV = ["Home", "Print", "Prepare", "Tune", "More"]


def nav(c, active):
    c.rect(0, 424, 320, 56, fill="surface")
    c.line(0, 424, 320, 424, "border", 1)
    for i, (name, ic) in enumerate(zip(NAV, ICONS)):
        x = i * 64
        col = "accent" if i == active else "text2"
        ic(c, x + 32, 442, col, 15)
        c.text(x + 32, 456, name, 9, "Medium", col, anchor="ma")
        if i == active:
            c.rect(x + 18, 424, 28, 2, fill="accent")


def status(c, state="ready", nozzle="24 / 0°", bed="23 / 0°", progress=None,
           eta="—", layer="—"):
    dot = {"ready": "success", "printing": "accent", "paused": "warning",
           "error": "error", "idle": "muted"}[state]
    label = {"ready": "Ready", "printing": "Printing", "paused": "Paused",
             "error": "Error", "idle": "Idle"}[state]
    c.circle(16, 19, 4, fill=dot)
    c.text(27, 19, label, 13, "SemiBold", "text", anchor="lm")
    if progress is not None:
        c.text(306, 19, f"{progress}%", 13, "SemiBold", "accent", anchor="rm")
    elif state == "ready":
        c.text(306, 19, "Klipper", 10, "Medium", "muted", anchor="rm")

    c.text(14, 36, "NOZZLE", 8, "SemiBold", "muted", anchor="lm")
    c.text(60, 36, nozzle, 12, "SemiBold", "hotend", anchor="lm")
    c.text(176, 36, "BED", 8, "SemiBold", "muted", anchor="lm")
    c.text(202, 36, bed, 12, "SemiBold", "bed", anchor="lm")

    c.text(14, 57, eta, 10, "Medium", "text2", anchor="lm")
    c.text(306, 57, layer, 10, "Medium", "text2", anchor="rm")
    c.line(0, 75, 320, 75, "border", 1)


# ---------------------------------------------------------------- panels

def screen_home(c):
    status(c, "printing", "210 / 210°", "60 / 60°", 42, "ETA 1h 12m", "Layer 3/10")

    c.text(16, 90, "Benchy.gcode", 16, "SemiBold", "text")
    c.text(16, 110, "PLA  |  0.2 mm  |  12.4 m", 10, "Medium", "text2")

    cx, cy, r = 160, 194, 58
    c.circle(cx, cy, r, fill=None, outline="track", width=12)
    c.arc(cx, cy, r, -90, -90 + 360 * 0.42, "accent", 12)
    c.text(cx, cy - 6, "42%", 30, "Bold", "text", anchor="mm")
    c.text(cx, cy + 20, "complete", 10, "Medium", "text2", anchor="mm")

    c.text(16, 270, "2h 51m elapsed", 10, "Medium", "text2", anchor="lm")
    c.text(304, 270, "1h 12m left", 10, "Medium", "text2", anchor="rm")

    for x, cap, val, tgt, col in ((12, "NOZZLE", "210°", "target 210°", "hotend"),
                                  (164, "BED", "60°", "target 60°", "bed")):
        c.rect(x, 290, 144, 66, fill="surface", radius=10, outline="border", width=1)
        c.text(x + 12, 300, cap, 8, "SemiBold", "muted")
        c.text(x + 12, 312, val, 21, "SemiBold", col)
        c.text(x + 12, 340, tgt, 9, "Medium", "text2")

    c.rect(12, 372, 144, 40, fill="accent", radius=8)
    c.text(84, 392, "Pause", 13, "SemiBold", "accent_on", anchor="mm")
    c.rect(164, 372, 144, 40, fill="surface", radius=8, outline="error", width=1.5)
    c.text(236, 392, "Cancel", 13, "SemiBold", "error", anchor="mm")

    nav(c, 0)


def screen_print(c):
    status(c, "ready", "24 / 0°", "23 / 0°", None, "Idle", "—")
    c.text(16, 90, "Print", 20, "SemiBold", "text")

    for x, name, active in ((16, "Files", True), (78, "Queue", False), (140, "History", False)):
        c.text(x, 118, name, 11, "SemiBold" if active else "Medium",
               "accent" if active else "text2")
    c.rect(16, 136, 32, 2, fill="accent")

    rows = [("Benchy.gcode", "2h 06m  ·  PLA  ·  48 g", True),
            ("Calibration_Cube.gcode", "18m  ·  PLA  ·  6 g", False),
            ("Toolholder_v3.gcode", "3h 41m  ·  PETG  ·  92 g", False)]
    for i, (name, meta, sel) in enumerate(rows):
        y = 152 + i * 56
        c.rect(12, y, 296, 50, fill="surface", radius=8,
               outline="accent" if sel else "border", width=1.5 if sel else 1)
        c.rect(20, y + 7, 36, 36, fill="raised", radius=6)
        c.rect(28, y + 17, 20, 16, fill=None, radius=2, outline="muted", width=1)
        c.text(66, y + 8, name, 12, "SemiBold", "text")
        c.text(66, y + 28, meta, 9, "Medium", "text2")
        c.line(292, y + 20, 298, y + 25, "text2", 1.5)
        c.line(298, y + 25, 292, y + 30, "text2", 1.5)

    c.rect(12, 336, 296, 42, fill="accent", radius=8)
    c.text(160, 357, "Start print", 14, "SemiBold", "accent_on", anchor="mm")
    c.text(160, 392, "Selected: Benchy.gcode", 9, "Medium", "text2", anchor="ma")
    nav(c, 1)


def screen_prepare(c):
    status(c, "ready", "24 / 0°", "23 / 0°", None, "Idle", "—")
    c.text(16, 90, "Prepare", 20, "SemiBold", "text")

    c.rect(12, 116, 296, 40, fill="accent", radius=8)
    c.text(160, 136, "Home all", 13, "SemiBold", "accent_on", anchor="mm")

    for x, axis in ((12, "Home X"), (114, "Home Y"), (216, "Home Z")):
        c.rect(x, 166, 92, 32, fill="surface", radius=7, outline="border", width=1)
        c.text(x + 46, 182, axis, 10, "Medium", "text2", anchor="mm")

    cells = [(160, 226, "up"), (110, 278, "left"), (160, 278, "step"),
             (210, 278, "right"), (160, 330, "down")]
    for x, y, kind in cells:
        c.rect(x - 24, y - 24, 48, 48, fill="surface", radius=8,
               outline="border", width=1)
        if kind == "step":
            c.rect(x - 20, y - 16, 40, 32, fill="accent_subtle", radius=6)
            c.text(x, y - 4, "0.1", 11, "SemiBold", "accent", anchor="mm")
            c.text(x, y + 9, "mm", 7, "Medium", "accent", anchor="mm")
        else:
            dx = {"left": -1, "right": 1}.get(kind, 0)
            dy = {"up": -1, "down": 1}.get(kind, 0)
            c.polygon([(x + dx * 9, y + dy * 9),
                       (x + dx * 9 - dy * 7 - dx * 10, y + dy * 9 - dx * 7 - dy * 10),
                       (x + dx * 9 + dy * 7 - dx * 10, y + dy * 9 + dx * 7 - dy * 10)],
                      "accent")

    c.text(61, 366, "X  110.0", 10, "Medium", "text2", anchor="mm")
    c.text(160, 366, "Y  110.0", 10, "Medium", "text2", anchor="mm")
    c.text(259, 366, "Z  5.0", 10, "Medium", "text2", anchor="mm")
    c.rect(12, 384, 296, 30, fill="surface", radius=7, outline="border", width=1)
    c.text(160, 399, "Disable steppers", 10, "Medium", "text2", anchor="mm")
    nav(c, 2)


def slider(c, y, label, pct, value):
    c.text(12, y, label, 11, "Medium", "text2", anchor="lm")
    c.rect(64, y - 3, 190, 6, fill="track", radius=3)
    c.rect(64, y - 3, int(190 * pct / 100), 6, fill="accent", radius=3)
    c.circle(64 + 190 * pct / 100, y, 7, fill="accent")
    c.text(306, y, value, 10, "SemiBold", "text", anchor="rm")


def screen_tune(c):
    status(c, "printing", "210 / 210°", "60 / 60°", 42, "ETA 1h 12m", "Layer 3/10")
    c.text(16, 90, "Tune", 20, "SemiBold", "text")

    for x, cap, val, tgt, col in ((12, "NOZZLE", "210°", "target 210°", "hotend"),
                                  (164, "BED", "60°", "target 60°", "bed")):
        c.rect(x, 116, 144, 92, fill="surface", radius=10, outline="border", width=1)
        c.text(x + 72, 128, cap, 8, "SemiBold", "muted", anchor="ma")
        c.text(x + 72, 142, val, 22, "SemiBold", col, anchor="ma")
        c.text(x + 72, 168, tgt, 9, "Medium", "text2", anchor="ma")
        c.rect(x + 10, 180, 26, 22, fill="raised", radius=6)
        c.text(x + 23, 191, "−", 13, "SemiBold", "text2", anchor="mm")
        c.rect(x + 108, 180, 26, 22, fill="raised", radius=6)
        c.text(x + 121, 191, "+", 13, "SemiBold", "text2", anchor="mm")

    slider(c, 222, "Fan", 100, "100%")
    slider(c, 258, "Speed", 100, "100%")
    slider(c, 294, "Flow", 100, "100%")

    c.rect(12, 322, 296, 62, fill="surface", radius=10, outline="border", width=1)
    c.text(24, 334, "Z-OFFSET", 8, "SemiBold", "muted")
    c.text(24, 348, "+0.020 mm", 16, "SemiBold", "accent")
    c.rect(196, 340, 48, 28, fill="raised", radius=7)
    c.text(220, 354, "−0.01", 10, "SemiBold", "text2", anchor="mm")
    c.rect(250, 340, 48, 28, fill="raised", radius=7)
    c.text(274, 354, "+0.01", 10, "SemiBold", "text2", anchor="mm")
    c.text(160, 402, "Save to config", 10, "SemiBold", "accent", anchor="ma")
    nav(c, 3)


def screen_more(c):
    status(c, "ready", "24 / 0°", "23 / 0°", None, "Idle", "—")
    c.text(16, 90, "More", 20, "SemiBold", "text")

    items = [("Macros", "play"), ("Filament", "spool"), ("Bed mesh", "grid"),
             ("System", "power"), ("Settings", "gear")]
    for i, (name, icon) in enumerate(items):
        y = 116 + i * 48
        c.rect(12, y, 296, 42, fill="surface", radius=8, outline="border", width=1)
        c.rect(20, y + 9, 24, 24, fill="raised", radius=6)
        if icon == "play":
            c.polygon([(27, y + 14), (27, y + 28), (39, y + 21)], "accent")
        elif icon == "spool":
            c.circle(32, y + 21, 7, fill=None, outline="accent", width=1.5)
            c.circle(32, y + 21, 2, fill="accent")
        elif icon == "grid":
            for gx in (26, 33):
                for gy in (y + 15, y + 22):
                    c.rect(gx, gy, 5, 5, fill="accent", radius=1)
        elif icon == "power":
            c.circle(32, y + 21, 7, fill=None, outline="accent", width=1.5)
            c.line(32, y + 14, 32, y + 21, "accent", 1.5)
        else:
            c.circle(32, y + 21, 6, fill=None, outline="accent", width=1.5)
            c.circle(32, y + 21, 2, fill="accent")
        c.text(56, y + 21, name, 12, "Medium", "text", anchor="lm")
        c.line(292, y + 16, 298, y + 21, "text2", 1.4)
        c.line(298, y + 21, 292, y + 26, "text2", 1.4)

    c.circle(16, 388, 3.5, fill="success")
    c.text(26, 388, "Moonraker connected", 9, "Medium", "text2", anchor="lm")
    c.text(306, 388, "v0.12", 9, "Medium", "muted", anchor="rm")
    nav(c, 4)


SCREENS = [("Home", screen_home), ("Print", screen_print),
           ("Prepare", screen_prepare), ("Tune", screen_tune),
           ("More", screen_more)]


def render_screen(fn, s):
    c = Canvas(320, 480, s)
    fn(c)
    return c.img


def main():
    os.makedirs(f"{OUT}/1x", exist_ok=True)
    os.makedirs(f"{OUT}/2x", exist_ok=True)

    imgs1 = {}
    imgs2 = {}
    for name, fn in SCREENS:
        im1 = render_screen(fn, 1)
        im2 = render_screen(fn, 2)
        im1.save(f"{OUT}/1x/{name.lower()}.png")
        im2.save(f"{OUT}/2x/{name.lower()}.png")
        imgs1[name] = im1
        imgs2[name] = im2

    # combined sheet
    margin, gap, label_h = 48, 36, 34
    cols, rows = 3, 2
    pw, ph = 640, 960
    header_h = 92
    palette_h = 210
    W = margin * 2 + cols * pw + (cols - 1) * gap
    H = margin + header_h + rows * (ph + label_h) + gap + palette_h + margin
    sheet = Canvas(W, H, 1)
    sheet.rect(0, 0, W, H, fill="bg")

    sheet.text(margin, margin, "Klipper Screen — Dark Theme", 22, "SemiBold", "text")
    sheet.text(margin, margin + 30,
               "320 × 480 portrait  ·  shown at 2×  ·  palette from THEME.md",
               11, "Medium", "text2")

    for i, (name, _) in enumerate(SCREENS):
        r, col = divmod(i, cols)
        x = margin + col * (pw + gap)
        y = margin + header_h + r * (ph + label_h)
        sheet.text(x, y, name, 14, "SemiBold", "text2")
        sheet.img.paste(imgs2[name], (int(x), int(y + label_h)))
        sheet.rect(x, y + label_h, pw, ph, fill=None, outline="border_strong", width=1)

    # palette strip
    py = margin + header_h + rows * (ph + label_h) + gap
    sheet.text(margin, py, "Palette", 14, "SemiBold", "text")
    swatches = [("bg", "bg.base"), ("surface", "surface"), ("raised", "raised"),
                ("pressed", "pressed"), ("border", "border"), ("text", "text.primary"),
                ("text2", "text.secondary"), ("accent", "accent"), ("success", "success"),
                ("warning", "warning"), ("error", "error"), ("info", "info"),
                ("hotend", "hotend"), ("bed", "bed"), ("filament", "filament")]
    sx, sy, sw, sh = margin, py + 28, 58, 44
    for i, (key, label) in enumerate(swatches):
        col_i = i % 8
        row_i = i // 8
        x = sx + col_i * 96
        y = sy + row_i * 78
        sheet.rect(x, y, sw, sh, fill=key, radius=6, outline="border_strong", width=1)
        sheet.text(x, y + sh + 6, label, 9, "Medium", "text2")
        sheet.text(x, y + sh + 20, C[key].upper(), 8, "Medium", "muted")

    sheet.img.save(f"{OUT}/ui-preview.png")
    print("wrote", f"{OUT}/ui-preview.png", sheet.img.size)
    for name in imgs1:
        print("wrote", f"{OUT}/1x/{name.lower()}.png",
              "and", f"{OUT}/2x/{name.lower()}.png")


if __name__ == "__main__":
    main()
