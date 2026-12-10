#!/usr/bin/env python3
# Met Sandbox keypad daemon.
# Copyright (c) 2026 Met Sandbox contributors
#
# This file is part of the Met Sandbox, a fork of the Augmented Reality
# Sandbox (SARndbox) by Oliver Kreylos, and is distributed under the terms
# of the GNU General Public License, version 2 or (at your option) any
# later version. It comes WITHOUT ANY WARRANTY. See COPYING.
"""Reads a USB keypad through Linux's input-device interface, claims it
exclusively, and forwards each key press as a text command to the
sandbox's control pipe. Key presses then work whichever window has focus,
and the keypad never types into anything else.

Needs python3-evdev, and read access to /dev/input/event* (membership of
the "input" group, or a udev rule)."""

import argparse
import errno
import os
import select
import sys
import time


class KeyMap:
    """The key map file: which devices to claim and what each key sends."""

    def __init__(self, path):
        self.devices = []  # (vendor, product) pairs
        self.keys = {}  # key name -> dict(command, label, plain, group, repeat)
        with open(path, encoding="utf-8") as f:
            for number, line in enumerate(f, 1):
                line = line.split("#", 1)[0].strip()
                if not line:
                    continue
                if line.startswith("device"):
                    ids = line.split()[1]
                    vendor, product = ids.split(":")
                    self.devices.append((int(vendor, 16), int(product, 16)))
                    continue
                fields = [field.strip() for field in line.split("|")]
                if len(fields) < 5:
                    raise ValueError("%s line %d: expected at least 5 fields" % (path, number))
                options = fields[5].split() if len(fields) > 5 else []
                self.keys[fields[0]] = {
                    "command": fields[1],
                    "label": fields[2],
                    "plain": fields[3],
                    "group": fields[4],
                    "repeat": "repeat" in options,
                    "hold": "hold" in options,
                }


class Pipe:
    """The sandbox's control pipe, reopened whenever the sandbox restarts."""

    def __init__(self, path):
        self.path = path
        self.fd = None

    def send(self, command):
        data = (command + "\n").encode()
        for attempt in range(2):
            if self.fd is None:
                try:
                    # Non-blocking open fails with ENXIO while no sandbox is reading
                    self.fd = os.open(self.path, os.O_WRONLY | os.O_NONBLOCK)
                except OSError:
                    return False
            try:
                os.write(self.fd, data)
                return True
            except OSError as err:
                if err.errno not in (errno.EPIPE, errno.EAGAIN):
                    raise
                os.close(self.fd)
                self.fd = None
        return False


def commands_for(keymap, key_name, value):
    """Returns the command for a key event, or None. value is 1 for a
    press, 2 for an auto-repeat, 0 for a release."""
    entry = keymap.keys.get(key_name)
    if entry is None:
        return None
    if entry["hold"]:
        # Held keys switch something on for as long as they are down. The
        # sandbox switches it off by itself after a while, so auto-repeats
        # resend "on" to keep it going.
        return entry["command"] + (" off" if value == 0 else " on")
    if value == 1 or (value == 2 and entry["repeat"]):
        return entry["command"]
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    here = os.path.dirname(os.path.abspath(__file__))
    # A key map made with setup_keymap.py takes the place of the shipped one
    own = os.path.join(os.path.expanduser("~"), ".config", "met-sandbox", "keymap.txt")
    parser.add_argument("--keymap", default=own if os.path.exists(own) else os.path.join(here, "keymap.txt"))
    parser.add_argument("--pipe", default=os.path.join(os.environ.get("XDG_RUNTIME_DIR", "/tmp"), "met-sandbox", "control"))
    parser.add_argument("--list-devices", action="store_true", help="list input devices with their USB IDs and exit")
    parser.add_argument("--show-keys", action="store_true", help="print the name of each key pressed instead of sending commands")
    parser.add_argument("--dry-run", action="store_true", help="print commands instead of sending them")
    args = parser.parse_args()

    import evdev
    from evdev import ecodes

    if args.list_devices:
        for path in evdev.list_devices():
            device = evdev.InputDevice(path)
            print("%04x:%04x  %-20s %s" % (device.info.vendor, device.info.product, path, device.name))
        return 0

    keymap = KeyMap(args.keymap)
    pipe = Pipe(args.pipe)
    devices = {}

    def scan():
        """Claims every matching device that is not claimed yet, so a keypad
        that is unplugged and plugged back in works again."""
        for path in evdev.list_devices():
            if path in devices:
                continue
            try:
                device = evdev.InputDevice(path)
            except OSError:
                continue
            if (device.info.vendor, device.info.product) in keymap.devices and ecodes.EV_KEY in device.capabilities():
                try:
                    device.grab()
                except OSError as err:
                    print("cannot claim %s: %s" % (path, err), file=sys.stderr)
                    continue
                devices[path] = device
                print("claimed %s (%s)" % (path, device.name), flush=True)

    last_scan = 0.0
    while True:
        now = time.monotonic()
        if now - last_scan >= 2.0:
            scan()
            last_scan = now
        if not devices:
            time.sleep(0.5)
            continue
        readable, _, _ = select.select(list(devices.values()), [], [], 2.0)
        for device in readable:
            try:
                events = list(device.read())
            except OSError:
                print("lost %s" % device.path, flush=True)
                devices.pop(device.path, None)
                continue
            for event in events:
                if event.type != ecodes.EV_KEY:
                    continue
                name = ecodes.KEY.get(event.code, "")
                if isinstance(name, (list, tuple)):
                    name = name[0]
                if args.show_keys:
                    if event.value == 1:
                        print(name, flush=True)
                    continue
                command = commands_for(keymap, name, event.value)
                if command is None:
                    continue
                if args.dry_run:
                    print(command, flush=True)
                elif not pipe.send(command):
                    print("sandbox is not listening; dropped: %s" % command, file=sys.stderr, flush=True)


if __name__ == "__main__":
    sys.exit(main())
