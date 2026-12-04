#!/usr/bin/env python3
"""Checks the color-vision test and every shipped colormap file. Needs
only the Python standard library: python3 tools/colormaps/test_colormaps.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cvd
import make_colormaps

failed = 0


def check(condition, what):
    global failed
    if not condition:
        failed += 1
        print("FAILED:", what)
    else:
        print("ok     ", what)


def ramp(*colors):
    return [i / (len(colors) - 1.0) for i in range(len(colors))], [tuple(c / 255.0 for c in color) for color in colors]


# The simulation itself:
for kind, matrix in cvd.SIMULATIONS.items():
    check(all(abs(sum(row) - 1.0) < 1.0e-5 for row in matrix), "%s simulation leaves grays unchanged" % kind)
check(cvd.difference((1, 0, 0), (0, 1, 0), "normal") > 150.0, "red and green are far apart in normal vision")
check(cvd.difference((0.8, 0, 0), (0, 0.45, 0), "deutan") < 25.0, "a dark red and a dark green nearly merge for a deutan viewer")
check(abs(cvd.difference((0, 0, 0), (1, 1, 1), "protan") - 100.0) < 0.01, "black to white is 100 for every viewer")

# Maps the check must reject:
check(not cvd.check(*ramp((200, 0, 0), (250, 240, 120), (0, 115, 0)), diverging=True)[0], "a red-yellow-green map is rejected")
check(not cvd.check(*ramp((255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 0, 0)))[0], "a cyclic map with matching ends is rejected")
check(not cvd.check(*ramp((120, 120, 120), (128, 128, 128), (136, 136, 136)))[0], "a nearly flat gray map is rejected")
check(cvd.check(*ramp((0, 0, 160), (245, 245, 245), (170, 0, 0)), diverging=True)[0], "a blue-white-red map passes")

# The catalogue and the shipped files:
entries = make_colormaps.read_catalogue()
names = [entry["name"] for entry in entries]
check(len(names) == len(set(names)), "catalogue names are unique")
for layer in ("fill", "overlay", "topo", "land"):
    count = sum(1 for entry in entries if entry["layer"] == layer)
    check(1 <= count <= 8, "the %s layer has between one and eight maps (it has %d)" % (layer, count))
for entry in entries:
    path = make_colormaps.output_path(entry)
    if entry["status"] == "hold":
        check(not os.path.exists(path), "%s is held and not shipped" % entry["name"])
        continue
    if not os.path.exists(path):
        check(False, "%s has an exported file" % entry["name"])
        continue
    values, colors = cvd.read_cpt(path)
    check(all(values[i] < values[i + 1] for i in range(len(values) - 1)), "%s has increasing values" % entry["name"])
    center = 0.5
    if entry["layer"] == "topo":
        check(values[0] < 0.0 < values[-1], "%s spans sea level" % entry["name"])
        center = -values[0] / (values[-1] - values[0])
    elif entry["layer"] == "land":
        check(values[0] < 0.0 < values[-1], "%s covers valleys and hills" % entry["name"])
    else:
        check(values[0] == 0.0 and values[-1] == 1.0, "%s runs from 0 to 1" % entry["name"])
    passed, rows = cvd.check(values, colors, center, entry["layer"] in ("overlay", "topo"))
    if entry["status"] == "ship-unchecked":
        check(not passed, "%s is marked as failing the color-vision check, and does" % entry["name"])
    else:
        check(passed, "%s passes the color-vision check (weakest end-to-end %.0f)" % (entry["name"], min(row[1] for row in rows)))

# No stray files:
for directory in ("Colormaps", "TopoColormaps"):
    full = os.path.join(make_colormaps.ROOT, "etc", "Met", directory)
    for file_name in sorted(os.listdir(full)) if os.path.isdir(full) else []:
        if file_name.endswith(".cpt"):
            check(file_name[:-4] in names, "%s/%s is in the catalogue" % (directory, file_name))

print("%d failed" % failed)
sys.exit(1 if failed else 0)
