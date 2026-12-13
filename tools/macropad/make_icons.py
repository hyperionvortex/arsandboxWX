#!/usr/bin/env python3
# Met Sandbox macro pad icons.
# Copyright (c) 2026 Met Sandbox contributors
#
# This file is part of the Met Sandbox, a fork of the Augmented Reality
# Sandbox (SARndbox) by Oliver Kreylos, and is distributed under the terms
# of the GNU General Public License, version 2 or (at your option) any
# later version. It comes WITHOUT ANY WARRANTY. See COPYING.
"""Draws the pictures for the macro pad's keys into etc/Met/PadIcons.

Development machine only; the pictures are kept in the repository. Every
picture is drawn by this script, one per state of its key, so nothing is
made by hand and nothing comes from anywhere else. Needs python3-pil and
the DejaVu Sans Bold font.

    python3 tools/macropad/make_icons.py [output directory]
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SIZE = 256  # Pixels along each side of a finished picture; the daemon scales them to the pad's keys
SS = 4  # Drawn this many times larger, then scaled down, for smooth edges
S = SIZE * SS
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

BACK = (22, 24, 29)
WHITE = (245, 245, 245)
DIM = (120, 124, 132)
BLUE = (70, 160, 255)
RED = (235, 80, 70)
GREEN = (70, 200, 120)
ORANGE = (245, 160, 50)
YELLOW = (250, 215, 70)
VIRIDIS = ((68, 1, 84), (59, 82, 139), (33, 145, 140), (94, 201, 98), (253, 231, 37))


def px(v):
    return int(round(v * S))


class Icon:
    """One picture; all coordinates run from 0 to 1 across the key."""

    def __init__(self):
        self.image = Image.new("RGB", (S, S), BACK)
        self.d = ImageDraw.Draw(self.image)

    def line(self, points, color, width=0.035):
        self.d.line([(px(x), px(y)) for x, y in points], fill=color, width=px(width), joint="curve")
        for x, y in (points[0], points[-1]):  # Round ends
            self.dot(x, y, width * 0.5, color)

    def dot(self, x, y, r, color):
        self.d.ellipse([px(x - r), px(y - r), px(x + r), px(y + r)], fill=color)

    def circle(self, x, y, r, color, width=0.035, fill=None):
        self.d.ellipse([px(x - r), px(y - r), px(x + r), px(y + r)], outline=color, width=px(width), fill=fill)

    def polygon(self, points, color):
        self.d.polygon([(px(x), px(y)) for x, y in points], fill=color)

    def head(self, x, y, angle, color, size=0.09):
        """An arrowhead with its tip at x, y, pointing along angle (radians, clockwise from east on the screen)."""
        back = (x - size * math.cos(angle), y - size * math.sin(angle))
        side = (-math.sin(angle) * size * 0.6, math.cos(angle) * size * 0.6)
        self.polygon([(x, y), (back[0] + side[0], back[1] + side[1]), (back[0] - side[0], back[1] - side[1])], color)

    def arrow(self, x1, y1, x2, y2, color, width=0.035, size=0.09):
        angle = math.atan2(y2 - y1, x2 - x1)
        self.line([(x1, y1), (x2 - size * 0.7 * math.cos(angle), y2 - size * 0.7 * math.sin(angle))], color, width)
        self.head(x2, y2, angle, color, size)

    def arc(self, x, y, r, start, end, color, width=0.035, head=True, size=0.09):
        """An arc from start to end, in degrees clockwise from east; end < start draws it counterclockwise."""
        steps = 48
        points = [(x + r * math.cos(math.radians(start + (end - start) * i / steps)), y + r * math.sin(math.radians(start + (end - start) * i / steps))) for i in range(steps + 1)]
        if head:
            cut = max(1, int(round(steps * size * 0.7 / (r * abs(math.radians(end - start))))))
            self.line(points[: steps + 1 - cut], color, width)
            tip, before = points[-1], points[-1 - cut]
            self.head(tip[0], tip[1], math.atan2(tip[1] - before[1], tip[0] - before[0]), color, size)
        else:
            self.line(points, color, width)

    def text(self, x, y, string, color, height=0.12, anchor="mm"):
        font = ImageFont.truetype(FONT, px(height))
        self.d.text((px(x), px(y)), string, fill=color, font=font, anchor=anchor)

    def caption(self, string, color=WHITE):
        height = 0.125
        font = ImageFont.truetype(FONT, px(height))
        while font.getlength(string) > 0.94 * S:  # Shrink long captions to fit
            height *= 0.95
            font = ImageFont.truetype(FONT, px(height))
        self.d.text((px(0.5), px(0.86)), string, fill=color, font=font, anchor="mm")

    def bar(self, color):
        """A colored strip along the top: this key's setting is on."""
        self.d.rectangle([0, 0, S, px(0.045)], fill=color)

    def slash(self):
        self.line([(0.24, 0.66), (0.76, 0.12)], RED, 0.04)

    def save(self, directory, name):
        self.image.resize((SIZE, SIZE), Image.LANCZOS).save(os.path.join(directory, name + ".png"))


def globe(icon, color, x=0.5, y=0.39, r=0.25):
    icon.circle(x, y, r, color)
    icon.line([(x - r, y), (x + r, y)], color, 0.02)
    icon.d.ellipse([px(x - r * 0.45), px(y - r), px(x + r * 0.45), px(y + r)], outline=color, width=px(0.02))


def switch(draw, word, accent, off_caption=None):
    """Returns the two pictures of an on/off key: draw(icon, color) draws the glyph."""
    pictures = {}
    for state in ("on", "off"):
        icon = Icon()
        draw(icon, WHITE if state == "on" else DIM, accent if state == "on" else DIM)
        if state == "on":
            icon.bar(accent)
        icon.caption(off_caption if state == "off" and off_caption else "%s %s" % (word, state.upper()), WHITE if state == "on" else DIM)
        pictures[state] = icon
    return pictures


def coriolis(icon, color, accent):
    # The Earth turning: an arrow around the Equator, passing in front, pointing east
    x, y, r = 0.5, 0.39, 0.23
    icon.circle(x, y, r, color)
    icon.d.ellipse([px(x - r * 0.45), px(y - r), px(x + r * 0.45), px(y + r)], outline=color, width=px(0.02))
    rx, ry = 0.38, 0.1
    points = [(x + rx * math.cos(math.radians(t)), y + ry * math.sin(math.radians(t))) for t in range(200, 9, -5)]
    icon.line(points[:-2], accent, 0.045)
    tip, before = points[-1], points[-3]
    icon.head(tip[0], tip[1], math.atan2(tip[1] - before[1], tip[0] - before[0]), accent, 0.12)


def friction(icon, color, accent):
    icon.arrow(0.16, 0.26, 0.84, 0.26, color)
    icon.line([(0.12, 0.56), (0.88, 0.56)], accent, 0.03)
    for i in range(7):
        icon.line([(0.16 + 0.11 * i, 0.56), (0.11 + 0.11 * i, 0.66)], accent, 0.025)
    icon.arrow(0.78, 0.44, 0.52, 0.44, accent, 0.03, 0.075)


def vorticity(icon, color, accent):
    icon.arc(0.5, 0.39, 0.22, 20, -290, accent, 0.045, True, 0.11)
    icon.dot(0.5, 0.39, 0.045, color)


def convergence(icon, color, accent):
    for angle in (45, 135, 225, 315):
        c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        icon.arrow(0.5 + 0.3 * c, 0.39 + 0.3 * s, 0.5 + 0.09 * c, 0.39 + 0.09 * s, accent, 0.04, 0.1)
    icon.dot(0.5, 0.39, 0.035, color)


def markers(icon, color, accent):
    icon.text(0.31, 0.39, "H", color, 0.34)
    icon.text(0.69, 0.39, "L", accent, 0.34)


def cloud(icon, color):
    for x, y, r in ((0.36, 0.3, 0.11), (0.5, 0.24, 0.14), (0.64, 0.3, 0.11)):
        icon.dot(x, y, r, color)
    icon.d.rectangle([px(0.36), px(0.3), px(0.64), px(0.41)], fill=color)


def rain(icon, color, accent):
    cloud(icon, color)
    for x in (0.36, 0.5, 0.64):
        icon.line([(x, 0.5), (x - 0.04, 0.64)], accent, 0.035)


def drain(icon, color, accent):
    icon.line([(0.2, 0.22), (0.3, 0.2), (0.4, 0.22), (0.5, 0.2), (0.6, 0.22), (0.7, 0.2), (0.8, 0.22)], accent, 0.035)
    icon.arrow(0.5, 0.3, 0.5, 0.6, color, 0.045, 0.11)
    icon.line([(0.3, 0.67), (0.7, 0.67)], color, 0.03)


def drop(icon, color, x=0.5, y=0.42, r=0.17):
    icon.dot(x, y, r, color)
    icon.polygon([(x, y - r * 2.1), (x - r * 0.87, y - r * 0.5), (x + r * 0.87, y - r * 0.5)], color)


def gradient(icon, box, colors):
    x1, y1, x2, y2 = (px(v) for v in box)
    for x in range(x1, x2):
        t = (x - x1) / float(x2 - x1) * (len(colors) - 1)
        i = min(int(t), len(colors) - 2)
        icon.d.line([(x, y1), (x, y2)], fill=tuple(int(colors[i][c] + (colors[i + 1][c] - colors[i][c]) * (t - i)) for c in range(3)))


def barb(icon, color, x1=0.22, y1=0.56, x2=0.8, y2=0.3):
    icon.line([(x1, y1), (x2, y2)], color, 0.035)
    dx, dy = (x2 - x1), (y2 - y1)
    for t, length in ((1.0, 0.2), (0.84, 0.2), (0.68, 0.1)):
        bx, by = x1 + dx * t, y1 + dy * t
        icon.line([(bx, by), (bx + 0.35 * length / 0.2 * 0.5, by + length)], color, 0.03)


def make(directory):
    os.makedirs(directory, exist_ok=True)
    made = []

    def save(icon, name):
        icon.save(directory, name)
        made.append(name)

    for name, draw, word, accent in (
        ("coriolis", coriolis, "Coriolis", BLUE),
        ("friction", friction, "Friction", ORANGE),
        ("vorticity", vorticity, "Vorticity", RED),
        ("convergence", convergence, "Converg.", GREEN),
        ("markers", markers, "H and L", RED),
        ("rain", rain, "Rain", BLUE),
        ("drain", drain, "Drain", BLUE),
    ):
        for state, icon in switch(draw, word, accent, "Hold to %s" % name if name in ("rain", "drain") else None).items():
            if state == "off" and name in ("coriolis", "friction"):
                icon.slash()
            save(icon, "%s-%s" % (name, state))

    # Hemisphere: the half the box is in is filled
    for name, letter in (("north", "N"), ("south", "S")):
        icon = Icon()
        x, y, r = 0.5, 0.39, 0.25
        icon.d.pieslice([px(x - r), px(y - r), px(x + r), px(y + r)], 180 if name == "north" else 0, 360 if name == "north" else 180, fill=BLUE)
        globe(icon, WHITE)
        icon.text(x, y + (-0.12 if name == "north" else 0.12), letter, WHITE, 0.17)
        icon.caption("%s hemi." % name.capitalize())
        save(icon, "hemisphere-" + name)

    # Latitude steps
    for name, sign in (("up", -1), ("down", 1)):
        icon = Icon()
        globe(icon, WHITE, 0.38, 0.39, 0.22)
        icon.arrow(0.8, 0.39 - 0.2 * sign, 0.8, 0.39 + 0.2 * sign, YELLOW, 0.05, 0.12)
        icon.caption("Latitude %s5\N{DEGREE SIGN}" % ("+" if name == "up" else "\N{MINUS SIGN}"))
        save(icon, "latitude-" + name)

    # Level: three layers of the atmosphere, the current one lit
    for name, lit, caption in (("300", 0, "Upper 300 hPa"), ("500", 0, "Upper 500 hPa"), ("850", 1, "Lower 850 hPa"), ("surface", 2, "Surface")):
        icon = Icon()
        for i, y in enumerate((0.18, 0.39, 0.6)):
            if i == 2:  # The ground
                icon.line([(0.14, y), (0.3, y - 0.05), (0.46, y), (0.64, y - 0.07), (0.86, y)], YELLOW if lit == 2 else DIM, 0.06 if lit == 2 else 0.03)
            else:
                icon.line([(0.14, y), (0.86, y)], YELLOW if lit == i else DIM, 0.06 if lit == i else 0.03)
        icon.caption(caption)
        save(icon, "level-" + name)

    # Wind balance
    icon = Icon()
    for y in (0.2, 0.39, 0.58):
        icon.line([(0.14, y), (0.86, y)], DIM, 0.025)
    icon.arrow(0.22, 0.295, 0.78, 0.295, WHITE, 0.045, 0.11)
    icon.caption("Geostrophic")
    save(icon, "balance-geostrophic")
    icon = Icon()
    for r in (0.2, 0.34, 0.48):
        icon.arc(0.5, 0.72, r, 200, 340, DIM, 0.025, False)
    icon.arc(0.5, 0.72, 0.41, 205, 335, WHITE, 0.045, True, 0.11)
    icon.caption("Gradient")
    save(icon, "balance-gradient")

    # Wind symbols
    icon = Icon()
    barb(icon, WHITE)
    icon.caption("Wind: barbs")
    save(icon, "wind-barbs")
    icon = Icon()
    icon.arrow(0.2, 0.56, 0.8, 0.24, WHITE, 0.05, 0.13)
    icon.caption("Wind: arrows")
    save(icon, "wind-arrows")

    # Shading
    icon = Icon()
    for r, color in zip((0.3, 0.24, 0.18, 0.12, 0.06), VIRIDIS):
        icon.d.ellipse([px(0.5 - r * 1.25), px(0.39 - r), px(0.5 + r * 1.25), px(0.39 + r)], fill=color)
    icon.caption("Shade: height")
    save(icon, "shading-height")
    icon = Icon()
    gradient(icon, (0.12, 0.14, 0.88, 0.64), VIRIDIS)
    icon.arrow(0.2, 0.39, 0.8, 0.39, WHITE, 0.045, 0.11)
    icon.caption("Shade: speed")
    save(icon, "shading-speed")

    # Next colors
    icon = Icon()
    maps = (VIRIDIS, ((13, 8, 135), (156, 23, 158), (237, 121, 83), (240, 249, 33)), ((0, 34, 78), (124, 123, 120), (254, 232, 56)), ((40, 40, 40), (240, 240, 240)))
    for i, colors in enumerate(maps):
        gradient(icon, (0.12, 0.13 + 0.135 * i, 0.88, 0.13 + 0.135 * i + 0.105), colors)
    icon.caption("Next colors")
    save(icon, "colors")

    # Contour labels
    for name, height, caption in (("off", 0.0, "Labels OFF"), ("small", 0.1, "Labels small"), ("large", 0.17, "Labels LARGE")):
        icon = Icon()
        color = DIM if name == "off" else WHITE
        icon.arc(0.5, 1.0, 0.68, 232, 308, color, 0.03, False)
        if height > 0.0:
            icon.d.rectangle([px(0.5 - height * 1.5), px(0.32 - height * 0.7), px(0.5 + height * 1.5), px(0.32 + height * 0.7)], fill=WHITE)
            icon.text(0.5, 0.32, "9120", BACK, height)
        icon.caption(caption, color)
        save(icon, "labels-" + name)

    # Liquids
    for name, color, caption in (("ocean", (35, 120, 190), "Ocean"), ("blue", (60, 90, 235), "Blue"), ("lava", (245, 95, 30), "Lava"), ("toxic", (120, 225, 60), "Toxic"), ("stock", (150, 190, 235), "Default")):
        icon = Icon()
        drop(icon, color)
        icon.caption("Liquid: " + caption)
        save(icon, "liquid-" + name)

    # Sea level
    for name, sign in (("up", -1), ("down", 1)):
        icon = Icon()
        icon.line([(0.12 + 0.095 * i, 0.4 + (0.03 if i % 2 else -0.03)) for i in range(6)], BLUE, 0.04)
        icon.arrow(0.8, 0.39 - 0.2 * sign, 0.8, 0.39 + 0.2 * sign, YELLOW, 0.05, 0.12)
        icon.caption("Sea level " + ("up" if name == "up" else "down"))
        save(icon, "sealevel-" + name)

    # Shown while the sandbox is not running: one picture across all 15 keys
    wide = Image.new("RGB", (5 * S, 3 * S), BACK)
    d = ImageDraw.Draw(wide)
    for i in range(7):  # Height contours with a trough and a ridge
        points = [(x, int(S * (0.25 + 0.42 * i + 0.3 * math.sin(2.0 * math.pi * x / (5.0 * S) * 1.0 + 0.6) * (0.5 + 0.12 * i)))) for x in range(0, 5 * S + 1, 16)]
        d.line(points, fill=(36, 74, 120), width=px(0.03), joint="curve")
    # One word on the middle key of each row: a word split across keys reads badly
    words = ("Augmented", "Reality", "Sandbox")
    height = 0.24
    font = ImageFont.truetype(FONT, px(height))
    while max(font.getlength(word) for word in words) > 0.95 * S:  # One size for all three
        height *= 0.98
        font = ImageFont.truetype(FONT, px(height))
    for row, word in enumerate(words):
        d.rectangle([2 * S, row * S, 3 * S, (row + 1) * S], fill=BACK)
        d.text((2 * S + S // 2, row * S + S // 2), word, fill=WHITE, font=font, anchor="mm")
    for key in range(15):
        row, column = divmod(key, 5)
        tile = wide.crop((column * S, row * S, (column + 1) * S, (row + 1) * S)).resize((SIZE, SIZE), Image.LANCZOS)
        tile.save(os.path.join(directory, "idle-%d.png" % (key + 1)))
        made.append("idle-%d" % (key + 1))

    return made


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "etc", "Met", "PadIcons")
    names = make(out)
    print("wrote %d pictures to %s" % (len(names), out))
