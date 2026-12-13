#!/usr/bin/env python3
"""Checks the macro pad layout and the daemon's choice of pictures and commands.

    python3 tools/macropad/test_layout.py
"""
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import met_pad  # noqa: E402

failed = 0


def check(condition, what):
    global failed
    print("%s      %s" % ("ok" if condition else "FAILED", what))
    if not condition:
        failed += 1


def status(text):
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as f:
        f.write(text)
    try:
        return met_pad.read_status(f.name)
    finally:
        os.unlink(f.name)


layout = met_pad.Layout(os.path.join(HERE, "layout.txt"))
icons = os.path.join(os.path.dirname(os.path.dirname(HERE)), "etc", "Met", "PadIcons")
check(met_pad.check(layout, icons) == 0, "every picture the layout can ask for exists")

met = status("mode met\npreset upper\nupperLevel 300\nlatitude 45\ncoriolis on\nfriction off\nbalance geostrophic\nwindSymbols barbs\nshading height\nvorticity off\nconvergence off\nmarkers on\nlabels on\nlabelSize large\npaused off\n")
shown = met_pad.pictures(layout, met)
check(shown["1"] == "coriolis-on", "the Coriolis key shows that it is on")
check(shown["6"] == "level-300", "the level key shows the upper level")
check(shown["14"] == "labels-large", "the labels key shows the label size")
check(met_pad.command_for(layout, met, "6") == "preset next", "the level key steps to the next level")

south = status("mode met\npreset upper\nupperLevel 500\nlatitude -30\nlabels off\nlabelSize large\n")
check(south["hemisphere"] == "south" and south["level"] == "500" and south["labelState"] == "off", "hemisphere, a 500 hPa upper level, and labels off are read from the status")
check(status("mode met\npreset 850\n")["level"] == "850" and status("mode met\npreset surface\n")["level"] == "surface", "the lower level and the surface are told apart")
check(met_pad.pictures(layout, south)["1"] is None, "a key whose status line is missing stays dark")

topo = status("mode topo\nrain on\ndrain off\nwaterColor lava\npaused off\n")
shown = met_pad.pictures(layout, topo)
check(shown["1"] == "rain-on" and shown["3"] == "liquid-lava", "topography mode shows the water page")
check(shown["9"] is None and met_pad.command_for(layout, topo, "9") is None, "an unused key is dark and sends nothing")
check(met_pad.command_for(layout, topo, "b1") == "mode met" and met_pad.command_for(layout, met, "b2") == "mode topo", "the plain buttons switch modes from either page")
check(met_pad.pictures(layout, {})["8"] == "idle-8", "with no sandbox running the pad shows the idle picture")
check(layout.lights == {"met": (0, 100, 255), "hydro": (255, 130, 20), "off": (255, 255, 255)}, "the light strip has a color for each mode and is white with no sandbox")

check(met_pad.command_for(layout, topo, "1") == "rain 10" and met_pad.command_for(layout, topo, "1", False) == "rain off", "rain is on only while its key is held, for 10 seconds at most")
check(met_pad.command_for(layout, met, "6", False) is None, "an ordinary key sends nothing on release")
check(all("pause" not in entry[0] for page in layout.pages.values() for entry in page.values()), "no key freezes the sand")

import streamdock  # noqa: E402

check([streamdock.picture_id(key) for key in (1, 5, 6, 10, 11, 15)] == [11, 15, 6, 10, 1, 5], "the pad's picture numbers count rows from the bottom")
packet = bytearray(512)
packet[:8] = b"ACK\0\0OK\0"
packet[9], packet[10] = 7, 1
check(streamdock.key_from_event(bytes(packet)) == ("7", True), "a key press is read from the pad's packet")
packet[9], packet[10] = 0x31, 0
check(streamdock.key_from_event(bytes(packet)) == ("b3", False), "a plain button's release is read")
check(streamdock.key_from_event(bytes(512)) is None, "a packet that is not a key event is ignored")

print("%d failed" % failed)
sys.exit(1 if failed else 0)
