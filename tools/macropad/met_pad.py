#!/usr/bin/env python3
# Met Sandbox macro pad daemon.
# Copyright (c) 2026 Met Sandbox contributors
#
# This file is part of the Met Sandbox, a fork of the Augmented Reality
# Sandbox (SARndbox) by Oliver Kreylos, and is distributed under the terms
# of the GNU General Public License, version 2 or (at your option) any
# later version. It comes WITHOUT ANY WARRANTY. See COPYING.
"""Drives a macro pad with 15 picture keys and 3 plain buttons.

Follows the sandbox's status file, shows the page of pictures for the
mode the sandbox is in (meteorology or topography), changes a key's
picture when its setting changes, and sends a key's command to the
sandbox's control pipe when it is pressed. The pad's own software is not
needed.

The part that talks to the pad itself is not written yet: it waits on the
device. Until then this runs without a pad:

    met_pad.py --preview pad.png          draw the pad as it would look now
    met_pad.py --preview pad.png --watch  and redraw whenever it changes
    met_pad.py --press 6                  send what key 6 sends now
    met_pad.py --check                    check the layout against the pictures

Needs python3-pil for --preview."""

import argparse
import itertools
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools", "keypad"))
from met_keypad import Pipe  # noqa: E402

PICTURE_KEYS = [str(i) for i in range(1, 16)]
BUTTONS = ["b1", "b2", "b3"]

# Every value a status line used in a picture name can take, for --check:
VALUES = {
    "coriolis": ("on", "off"),
    "friction": ("on", "off"),
    "vorticity": ("on", "off"),
    "convergence": ("on", "off"),
    "markers": ("on", "off"),
    "paused": ("on", "off"),
    "rain": ("on", "off"),
    "drain": ("on", "off"),
    "balance": ("geostrophic", "gradient"),
    "windSymbols": ("barbs", "arrows"),
    "shading": ("height", "speed"),
    "waterColor": ("ocean", "blue", "lava", "toxic", "stock"),
    "level": ("300", "500", "850", "surface"),
    "hemisphere": ("north", "south"),
    "labelState": ("off", "small", "large"),
}


class Layout:
    """The layout file: what each key sends and shows on each page."""

    def __init__(self, path):
        self.pages = {"met": {}, "hydro": {}}  # page -> key -> (command, icon template)
        with open(path, encoding="utf-8") as f:
            for number, line in enumerate(f, 1):
                line = line.split("#", 1)[0].strip()
                if not line:
                    continue
                fields = [field.strip() for field in line.split("|")]
                if len(fields) != 4:
                    raise ValueError("%s line %d: expected 4 fields" % (path, number))
                page, key, command, icon = fields
                if page not in ("met", "hydro", "all"):
                    raise ValueError("%s line %d: unknown page %r" % (path, number, page))
                if key not in PICTURE_KEYS + BUTTONS:
                    raise ValueError("%s line %d: unknown key %r" % (path, number, key))
                if key in BUTTONS and icon:
                    raise ValueError("%s line %d: plain buttons show no picture" % (path, number))
                for name in self.pages if page == "all" else (page,):
                    if key in self.pages[name]:
                        raise ValueError("%s line %d: key %s is already set on the %s page" % (path, number, key, name))
                    self.pages[name][key] = (command, icon)


def read_status(path):
    """Returns the status file as a dict, with the derived names the layout may use; empty if there is no sandbox."""
    status = {}
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                name, _, value = line.rstrip("\n").partition(" ")
                status[name] = value
    except OSError:
        return {}
    preset = status.get("preset", "upper")
    status["level"] = status.get("upperLevel", "300") if preset == "upper" else preset
    try:
        status["hemisphere"] = "south" if float(status.get("latitude", "45")) < 0.0 else "north"
    except ValueError:
        status["hemisphere"] = "north"
    status["labelState"] = status.get("labelSize", "large") if status.get("labels", "on") == "on" else "off"
    return status


def page_for(status):
    return "hydro" if status.get("mode") == "topo" else "met"


def resolve(template, status):
    """Fills a picture name's braces from the status; None if a name is missing."""
    try:
        return re.sub(r"\{(\w+)\}", lambda m: status[m.group(1)], template)
    except KeyError:
        return None


def pictures(layout, status):
    """Returns {key: picture name or None} for the 15 picture keys as they should look now."""
    if not status:
        return {key: None for key in PICTURE_KEYS}  # No sandbox: a dark pad
    page = layout.pages[page_for(status)]
    return {key: resolve(page[key][1], status) if key in page and page[key][1] else None for key in PICTURE_KEYS}


def command_for(layout, status, key):
    entry = layout.pages[page_for(status)].get(key)
    return entry[0] if entry else None


def check(layout, icon_dir):
    """Lists every picture the layout can ask for that does not exist; returns the number missing."""
    missing = 0
    for page_name, page in sorted(layout.pages.items()):
        for key, (command, template) in sorted(page.items()):
            if not template:
                continue
            names = re.findall(r"\{(\w+)\}", template)
            unknown = [name for name in names if name not in VALUES]
            if unknown:
                print("%s key %s: no list of values for {%s}" % (page_name, key, unknown[0]))
                missing += 1
                continue
            for values in itertools.product(*(VALUES[name] for name in names)):
                picture = resolve(template, dict(zip(names, values)))
                if not os.path.exists(os.path.join(icon_dir, picture + ".png")):
                    print("%s key %s: missing picture %s.png" % (page_name, key, picture))
                    missing += 1
    return missing


def draw_preview(layout, status, icon_dir, file_name):
    """Draws the pad as a picture: the 15 keys and, below them, what the 3 buttons send."""
    from PIL import Image, ImageDraw, ImageFont

    cell, gap = 128, 12
    width = 5 * cell + 6 * gap
    image = Image.new("RGB", (width, 3 * cell + 4 * gap + 56), (60, 62, 66))
    draw = ImageDraw.Draw(image)
    shown = pictures(layout, status)
    for i, key in enumerate(PICTURE_KEYS):
        x, y = gap + (i % 5) * (cell + gap), gap + (i // 5) * (cell + gap)
        name = shown[key]
        path = os.path.join(icon_dir, name + ".png") if name else None
        if path and os.path.exists(path):
            image.paste(Image.open(path).convert("RGB").resize((cell, cell), Image.LANCZOS), (x, y))
        else:
            draw.rectangle([x, y, x + cell, y + cell], fill=(0, 0, 0))
            if name:
                draw.text((x + 6, y + 6), "missing:\n" + name, fill=(255, 80, 80))
    font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 15)
    for i, key in enumerate(BUTTONS):
        command = command_for(layout, status, key) if status else None
        x = gap + i * (width - gap) // 3
        y = 3 * cell + 4 * gap
        draw.rounded_rectangle([x, y, x + (width - gap) // 3 - gap, y + 44], radius=10, fill=(20, 20, 22))
        draw.text((x + ((width - gap) // 3 - gap) // 2, y + 22), command or "", fill=(240, 240, 240), font=font, anchor="mm")
    image.save(file_name)


def main():
    run = os.path.join(os.environ.get("XDG_RUNTIME_DIR", "/tmp"), "met-sandbox")
    parser = argparse.ArgumentParser(description="Met Sandbox macro pad daemon")
    parser.add_argument("--layout", default=os.path.join(HERE, "layout.txt"))
    parser.add_argument("--icons", default=os.path.join(ROOT, "etc", "Met", "PadIcons"))
    parser.add_argument("--pipe", default=os.path.join(run, "control"))
    parser.add_argument("--status", default=os.path.join(run, "status"))
    parser.add_argument("--check", action="store_true", help="check that every picture the layout can ask for exists")
    parser.add_argument("--preview", metavar="FILE", help="draw the pad as it would look now")
    parser.add_argument("--watch", action="store_true", help="with --preview: keep redrawing as the sandbox changes")
    parser.add_argument("--press", metavar="KEY", help="send what this key (1 to 15, b1 to b3) sends now")
    args = parser.parse_args()
    layout = Layout(args.layout)

    if args.check:
        missing = check(layout, args.icons)
        print("%d missing" % missing)
        return 1 if missing else 0
    if args.press:
        status = read_status(args.status)
        command = command_for(layout, status, args.press) if status else None
        if command is None:
            print("Key %s does nothing now%s" % (args.press, "" if status else ": no sandbox is running"))
            return 1
        if not Pipe(args.pipe).send(command):
            print("No sandbox is reading %s" % args.pipe)
            return 1
        print(command)
        return 0
    if args.preview:
        last = None
        while True:
            status = read_status(args.status)
            now = (pictures(layout, status), page_for(status))
            if now != last:
                draw_preview(layout, status, args.icons, args.preview)
                last = now
            if not args.watch:
                return 0
            time.sleep(0.1)
    print("The part that talks to the pad is not written yet. Use --preview, --press, or --check.")
    return 2


if __name__ == "__main__":
    sys.exit(main())
