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
check(all(name is None for name in met_pad.pictures(layout, {}).values()), "with no sandbox running the pad is dark")

print("%d failed" % failed)
sys.exit(1 if failed else 0)
