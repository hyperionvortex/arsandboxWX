# Met Sandbox: talks to a Stream Dock M18 macro pad.
# Copyright (c) 2026 Met Sandbox contributors
#
# This file is part of the Met Sandbox, a fork of the Augmented Reality
# Sandbox (SARndbox) by Oliver Kreylos, and is distributed under the terms
# of the GNU General Public License, version 2 or (at your option) any
# later version. It comes WITHOUT ANY WARRANTY. See COPYING.
"""The VSDinside / Mirabox Stream Dock M18: 15 picture keys in 3 rows of
5, and 3 plain buttons below them. USB ID 5548:1000.

Uses the kernel's hidraw device directly, so it needs no library beyond
python3-pil (to make the JPEGs), and no maker's software. The account
needs to be allowed to open the device: see 70-met-sandbox-pad.rules.

The protocol was worked out by others from the device; see
docs/met/CREDITS.md. In short: every packet to the pad is exactly 1024
bytes, "CRT\\0\\0" then a command; the pad never acknowledges anything;
a key picture is a 64 x 64 JPEG; key events come back as 512-byte packets
with the key at byte 9 and down/up at byte 10.

Keys are numbered here as in layout.txt: 1 to 15 left to right and top
to bottom, and "b1" to "b3" for the plain buttons."""

import glob
import io
import os
import select
import time

VENDOR, PRODUCT = 0x5548, 0x1000
PACKET = 1024
PICTURE_SIZE = 64
KEEPALIVE_SECONDS = 8.0  # The pad goes back to its own screen if it hears nothing for a while
LIGHTS = 24  # In the strip around the pad
BUTTON_IDS = {0x25: "b1", 0x30: "b2", 0x31: "b3"}


def picture_id(key):
    """The pad's number for a key's picture. Its rows count from the bottom."""
    row, column = divmod(int(key) - 1, 5)
    return (2 - row) * 5 + column + 1


def key_from_event(packet):
    """Returns (key, pressed) for a packet read from the pad, or None if it is not a key event."""
    if len(packet) < 11 or packet[:3] != b"ACK":
        return None
    number, state = packet[9], packet[10]
    if 1 <= number <= 15:  # Events count rows from the top, unlike pictures
        return (str(number), state == 1)
    if number in BUTTON_IDS:
        return (BUTTON_IDS[number], state == 1)
    return None


def find():
    """Returns the hidraw device paths of every M18 plugged in."""
    found = []
    for node in sorted(glob.glob("/sys/class/hidraw/hidraw*")):
        try:
            with open(os.path.join(node, "device", "uevent"), encoding="ascii", errors="replace") as f:
                uevent = f.read().upper()
            with open(os.path.join(node, "device", "report_descriptor"), "rb") as f:
                descriptor = f.read(3)
        except OSError:
            continue
        # The pad also shows up as a keyboard; the one wanted has the maker's own usage page (0xFFA0)
        if "HID_ID=0003:%08X:%08X" % (VENDOR, PRODUCT) in uevent and descriptor == b"\x06\xa0\xff":
            found.append("/dev/" + os.path.basename(node))
    return found


def jpeg(image):
    """Returns a picture (a PIL image) as the JPEG the pad wants."""
    from PIL import Image

    image = image.convert("RGB")
    if image.size != (PICTURE_SIZE, PICTURE_SIZE):  # The pad does not scale; a larger picture spills onto other keys
        image = image.resize((PICTURE_SIZE, PICTURE_SIZE), Image.LANCZOS)
    out = io.BytesIO()
    image.save(out, "JPEG", quality=92, subsampling=0)
    return out.getvalue()


class StreamDock:
    def __init__(self, path, brightness=60):
        self.path = path
        self.brightness = max(0, min(100, int(brightness)))
        self.fd = os.open(path, os.O_RDWR)  # Raises PermissionError without the udev rule
        self.last_sent = 0.0
        # A disconnect first clears a session left half open by a program that was killed
        self._command(b"DIS")
        self._command(b"CONNECT")
        self._command(b"LIG\0\0" + bytes([self.brightness]))
        self.clear()

    def _write(self, data):
        # The leading zero is hidraw's report number; then exactly one packet, or the pad drops it
        os.write(self.fd, b"\0" + data.ljust(PACKET, b"\0"))
        self.last_sent = time.monotonic()

    def _command(self, command):
        self._write(b"CRT\0\0" + command)

    def set_picture(self, key, data):
        """Shows a JPEG (from jpeg()) on a key, or darkens the key if data is None. Call refresh() afterward."""
        if data is None:
            self._command(b"CLE\0\0\0" + bytes([picture_id(key)]))
            return
        self._command(b"BAT\0\0" + len(data).to_bytes(2, "big") + bytes([picture_id(key)]))
        for start in range(0, len(data), PACKET):
            self._write(data[start:start + PACKET])

    def refresh(self):
        self._command(b"STP")

    def clear(self):
        self._command(b"CLE\0\0\0\xff")
        self.refresh()

    def set_light(self, color, brightness=60):
        """Sets the light strip to one color (red, green, blue, each 0 to 255); None turns it off."""
        red, green, blue = color or (0, 0, 0)
        # Colors first: the strip only shows them once a brightness follows (found by trying it on the pad)
        self._command(b"SETLB" + bytes([red, green, blue]) * LIGHTS)
        self._command(b"LBLIG" + bytes([max(0, min(100, int(brightness))) if color else 0]))

    def keep_alive(self):
        if time.monotonic() - self.last_sent > KEEPALIVE_SECONDS:
            self._command(b"LIG\0\0" + bytes([self.brightness]))

    def read(self, timeout):
        """Waits up to timeout seconds; returns (key, pressed) or None. Raises OSError if the pad is unplugged."""
        readable, _, _ = select.select([self.fd], [], [], timeout)
        if not readable:
            return None
        return key_from_event(os.read(self.fd, 512))

    def close(self, dark=True):
        try:
            if dark:
                self.clear()
                self.set_light(None)
            self._command(b"HAN")
        except OSError:
            pass
        os.close(self.fd)
