#!/usr/bin/env python3
# Met Sandbox key map setup.
# Copyright (c) 2026 Met Sandbox contributors
#
# This file is part of the Met Sandbox, a fork of the Augmented Reality
# Sandbox (SARndbox) by Oliver Kreylos, and is distributed under the terms
# of the GNU General Public License, version 2 or (at your option) any
# later version. It comes WITHOUT ANY WARRANTY. See COPYING.
"""Sets up a keypad or macro pad for the Met Sandbox.

Asks you to press a key on the pad, then goes through the sandbox's
functions one at a time ("press the key for Coriolis"). You press the key
you want for each, or skip it, and it writes a key map file that the
keypad daemon (met_keypad.py) reads. A small pad simply carries fewer
functions.

    python3 tools/keypad/setup_keymap.py

Works with anything Linux sees as a keyboard: number pads, macro pads
whose keys and knobs send key presses, a second keyboard. A knob counts
if turning it sends a key press each click, as most do. It does not work
with pads that only talk to their maker's software, such as picture-key
pads; those need their own daemon (see tools/macropad).

Needs python3-evdev, and read access to /dev/input/event* (membership of
the "input" group)."""

import argparse
import os
import select
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

# Every function a key can carry, in the order they are asked for:
# (what to ask for, command, label, plain label, color group, options)
FUNCTIONS = [
    ("Coriolis on / off", "coriolis toggle", "Coriolis", "Earth's spin", "dynamics", ""),
    ("Hemisphere, north / south", "hemisphere", "Hemisphere", "N / S half", "dynamics", ""),
    ("Latitude up 5 degrees", "latitude up", "Latitude +", "Spin stronger", "dynamics", "repeat"),
    ("Latitude down 5 degrees", "latitude down", "Latitude -", "Spin weaker", "dynamics", "repeat"),
    ("Friction on / off", "friction toggle", "Friction", "Friction", "dynamics", ""),
    ("More friction (larger cross-contour angle)", "frictionAngle up", "Friction +", "More friction", "dynamics", "repeat"),
    ("Less friction", "frictionAngle down", "Friction -", "Less friction", "dynamics", "repeat"),
    ("Wind balance, geostrophic / gradient", "balance toggle", "Balance", "Curved flow", "dynamics", ""),
    ("Level: upper, lower, surface", "preset next", "Level", "Level", "display", ""),
    ("Wind drawn as barbs / arrows", "windSymbols toggle", "Barbs / arrows", "Wind symbols", "display", ""),
    ("Shade height / wind speed", "shading toggle", "Shade", "Shade", "display", ""),
    ("Color fill on / off", "fill toggle", "Shading", "Colors", "display", ""),
    ("Next colors (both modes)", "colors next", "Colormap", "Color scheme", "display", ""),
    ("Next contour interval", "metContourInterval next", "Contour interval", "Line spacing", "display", ""),
    ("Contour labels: off, small, large", "labels next", "Labels", "Numbers", "display", ""),
    ("Wind barbs or arrows on / off", "barbs toggle", "Wind", "Wind", "layers", ""),
    ("H and L markers on / off", "markers toggle", "H and L", "Highs and lows", "layers", ""),
    ("Vorticity shading on / off", "vorticity toggle", "Vorticity", "Spin of the air", "layers", ""),
    ("Convergence shading on / off", "convergence toggle", "Convergence", "Rising air", "layers", ""),
    ("Vorticity advection shading on / off", "vorticityAdvection toggle", "Vort. advection", "Spin arriving", "layers", ""),
    ("Point readout on / off", "probe toggle", "Readout", "Readout", "layers", ""),
    ("Point readout west", "probe left", "Readout W", "West", "layers", "repeat"),
    ("Point readout east", "probe right", "Readout E", "East", "layers", "repeat"),
    ("Point readout north", "probe up", "Readout N", "North", "layers", "repeat"),
    ("Point readout south", "probe down", "Readout S", "South", "layers", "repeat"),
    ("Legend on / off", "legend toggle", "Legend", "Legend", "layers", ""),
    ("Meteorology / topography mode", "mode toggle", "Mode", "Weather / land", "system", ""),
    ("Rain while held (topography mode)", "rain", "Rain", "Rain", "water", "hold"),
    ("Drain while held (topography mode)", "drain", "Drain", "Drain", "water", "hold"),
    ("Next liquid (topography mode)", "waterColor next", "Liquid", "Liquid", "water", ""),
    ("Sea level up (topography mode)", "seaLevel up", "Sea level +", "Sea up", "water", "repeat"),
    ("Sea level down (topography mode)", "seaLevel down", "Sea level -", "Sea down", "water", "repeat"),
    ("Score the challenge", "challenge score", "Score", "Score", "challenge", ""),
    ("Show / hide the challenge target", "challenge reveal toggle", "Reveal", "Show answer", "challenge", ""),
    ("Freeze / release the sand reading", "pause", "Freeze", "Freeze", "system", ""),
    ("Reset to defaults", "reset", "Reset", "Start over", "reset", ""),
]


class KeyAssignments:
    """Which key carries which function, for one device."""

    def __init__(self, vendor, product, device_name=""):
        self.vendor, self.product, self.device_name = vendor, product, device_name
        self.keys = {}  # index into FUNCTIONS -> key name

    def owner(self, key_name):
        """Returns the index of the function a key already carries, or None."""
        for index, name in self.keys.items():
            if name == key_name:
                return index
        return None

    def assign(self, index, key_name):
        """Gives a function its key. Returns None, or the index of the function that already has that key (nothing changes then)."""
        other = self.owner(key_name)
        if other is not None and other != index:
            return other
        self.keys[index] = key_name
        return None

    def clear(self, index):
        self.keys.pop(index, None)

    def text(self):
        """The key map file's contents."""
        lines = [
            "# Met Sandbox key map, written by setup_keymap.py.",
            "#",
            "# Each key line is",
            "#   key code | command | label for majors | label for intro classes | color group | options",
            "# See tools/keypad/keymap.txt for what the fields mean. Edit by hand, or",
            "# run setup_keymap.py again to start over.",
            "",
            "# %s" % (self.device_name or "Input device"),
            "device %04x:%04x" % (self.vendor, self.product),
            "",
        ]
        width = max([len(name) for name in self.keys.values()] + [8])
        for index in sorted(self.keys):
            ask, command, label, plain, group, options = FUNCTIONS[index]
            lines.append("%-*s | %-24s | %-16s | %-15s | %-9s | %s" % (width, self.keys[index], command, label, plain, group, options))
        return "\n".join(line.rstrip() for line in lines) + "\n"

    def write(self, path):
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            f.write(self.text())


def key_name(ecodes, code):
    name = ecodes.KEY.get(code, ecodes.BTN.get(code, "")) if hasattr(ecodes, "BTN") else ecodes.KEY.get(code, "")
    if isinstance(name, (list, tuple)):
        name = name[0]
    return name


def wait_for(devices, ecodes, with_keyboard=True):
    """Waits for a key press on one of the devices, or a line typed on the
    keyboard. Returns ("key", device, name) or ("line", None, text)."""
    while True:
        readable, _, _ = select.select(list(devices) + ([sys.stdin] if with_keyboard else []), [], [])
        for source in readable:
            if source is sys.stdin:
                return ("line", None, sys.stdin.readline().strip().lower())
            for event in source.read():
                if event.type == ecodes.EV_KEY and event.value == 1:
                    name = key_name(ecodes, event.code)
                    if name:
                        return ("key", source, name)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", default=os.path.join(os.path.expanduser("~"), ".config", "met-sandbox", "keymap.txt"), help="the key map file to write (default: %(default)s)")
    args = parser.parse_args()

    try:
        import evdev
        from evdev import ecodes
    except ImportError:
        print("This needs python3-evdev:  sudo apt install python3-evdev")
        return 1

    candidates = []
    for path in evdev.list_devices():
        try:
            device = evdev.InputDevice(path)
        except OSError:
            continue
        if ecodes.EV_KEY in device.capabilities():
            candidates.append(device)
    if not candidates:
        print("No input devices can be read. Add this account to the input group and log in again:")
        print("    sudo usermod -aG input $USER")
        return 1

    print("Press any key on the pad you want to set up (not on this keyboard).")
    _, pad, _ = wait_for(candidates, ecodes, with_keyboard=False)
    print("\nFound: %s  (%04x:%04x)" % (pad.name, pad.info.vendor, pad.info.product))
    # A pad often appears as several devices; take all with the same ID, and claim them so the keys do not type here
    pads = [device for device in candidates if (device.info.vendor, device.info.product) == (pad.info.vendor, pad.info.product)]
    for device in pads:
        try:
            device.grab()
        except OSError:
            pass
    assignments = KeyAssignments(pad.info.vendor, pad.info.product, pad.name)

    print("\nFor each function, press the key (or turn the knob one click) you want for it.")
    print("On this keyboard: Enter skips the function, b + Enter goes back one, q + Enter finishes early.\n")
    index = 0
    while index < len(FUNCTIONS):
        print("%2d of %d  %s: " % (index + 1, len(FUNCTIONS), FUNCTIONS[index][0]), end="", flush=True)
        kind, _, value = wait_for(pads, ecodes)
        if kind == "line":
            if value == "q":
                break
            if value == "b":
                index = max(0, index - 1)
                assignments.clear(index)
                continue
            assignments.clear(index)
            print("        skipped")
            index += 1
            continue
        other = assignments.assign(index, value)
        if other is not None:
            print("%s\n        That key already does \"%s\". Press a different one." % (value, FUNCTIONS[other][0]))
            continue
        print(value)
        index += 1

    for device in pads:
        try:
            device.ungrab()
        except OSError:
            pass
    if not assignments.keys:
        print("\nNo keys were set; nothing written.")
        return 1
    assignments.write(args.output)
    print("\nWrote %d keys to %s" % (len(assignments.keys), args.output))
    print("Start the keypad daemon with:")
    print("    python3 %s --keymap %s" % (os.path.join(HERE, "met_keypad.py"), args.output))
    return 0


if __name__ == "__main__":
    sys.exit(main())
