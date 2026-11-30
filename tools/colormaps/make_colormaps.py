#!/usr/bin/env python3
"""Exports the Met Sandbox colormaps listed in catalogue.txt.

Run on a development machine, from the repository root, with a Python
that has matplotlib and cmocean:

    python3 tools/colormaps/make_colormaps.py [--include-held] [--check-only]

For each map with status "ship" it writes a "value red green blue" file:

- fill and overlay maps go to etc/Met/Colormaps/<name>.cpt, 256 rows
  with values from 0 to 1;
- topo maps go to etc/Met/TopoColormaps/<name>.cpt, with values in cm
  above sea level, for the stock "colorMap" command.

Every map goes through the color-vision check in cvd.py first, and a map
that fails is not written. The sandbox itself needs none of this: it
reads only the exported files.

Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
free software under the GNU General Public License version 2 or later.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import cvd

# Elevation range of exported topography maps, in cm below and above sea level:
TOPO_DEPTH = 20.0
TOPO_HEIGHT = 20.0


def read_catalogue(file_name=os.path.join(HERE, "catalogue.txt")):
    entries = []
    with open(file_name) as f:
        for number, line in enumerate(f, 1):
            line = line.split("#")[0].strip()
            if not line:
                continue
            fields = [field.strip() for field in line.split("|")]
            if len(fields) != 5 or fields[1] not in ("fill", "overlay", "topo") or fields[4] not in ("ship", "hold"):
                raise ValueError("catalogue.txt line %d is malformed" % number)
            entries.append(dict(zip(("name", "layer", "source", "license", "status"), fields)))
    return entries


def output_path(entry):
    directory = "TopoColormaps" if entry["layer"] == "topo" else "Colormaps"
    return os.path.join(ROOT, "etc", "Met", directory, entry["name"] + ".cpt")


def load_source(source):
    """Returns (values, colors) with values from 0 to 1 and color components in 0..1."""
    kind, _, rest = source.partition(":")
    if kind == "matplotlib":
        import matplotlib

        colormap = matplotlib.colormaps[rest]
    elif kind == "cmocean":
        import cmocean

        colormap = getattr(cmocean.cm, rest)
    elif kind == "file":
        values, colors = cvd.read_cpt(os.path.join(ROOT, rest))
        return [(v - values[0]) / (values[-1] - values[0]) for v in values], colors
    elif kind == "ramp":
        low, high = (tuple(float(c) / 255.0 for c in end.split(",")) for end in rest.split(":"))
        return [0.0, 1.0], [low, high]
    else:
        raise ValueError("unknown colormap source %r" % source)
    return [i / 255.0 for i in range(256)], [tuple(float(c) for c in colormap(i / 255.0)[:3]) for i in range(256)]


def write_cpt(file_name, values, colors):
    os.makedirs(os.path.dirname(file_name), exist_ok=True)
    with open(file_name, "w") as f:
        for value, color in zip(values, colors):
            f.write("%9.5f %3d %3d %3d\n" % ((value,) + tuple(int(round(c * 255.0)) for c in color)))


def main(argv):
    include_held = "--include-held" in argv
    check_only = "--check-only" in argv
    failed = False
    for entry in read_catalogue():
        if entry["status"] == "hold" and not include_held:
            print("%s: held (%s), not exported" % (entry["name"], entry["license"]))
            continue
        values, colors = load_source(entry["source"])
        passed, rows = cvd.check(values, colors, 0.5, entry["layer"] != "fill")
        cvd.report("%s (%s, %s)" % (entry["name"], entry["layer"], entry["source"]), passed, rows)
        if not passed:
            failed = True
            continue
        if entry["layer"] == "topo":
            values = [-TOPO_DEPTH + v * 2.0 * TOPO_DEPTH if v < 0.5 else (v - 0.5) * 2.0 * TOPO_HEIGHT for v in values]
        if not check_only:
            write_cpt(output_path(entry), values, colors)
            print("    wrote %s" % os.path.relpath(output_path(entry), ROOT))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
