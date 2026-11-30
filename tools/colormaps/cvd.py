#!/usr/bin/env python3
"""Color-vision check for Met Sandbox colormaps.

Simulates the three common color-vision deficiencies and rejects a
colormap whose two ends, or whose center and either end, become hard to
tell apart. A diverging map must also keep its two sides apart halfway
out from the center. Uses only the Python standard library.

    python3 tools/colormaps/cvd.py [--diverging] etc/Met/Colormaps/*.cpt

Method:
- Simulation: Machado, Oliveira and Fernandes (2009), severity 1.0
  (full protanopia, deuteranopia, tritanopia), applied in linear RGB.
- Difference: CIE76 Delta E, the Euclidean distance in CIELAB (D65).
  About 2 is a just-noticeable difference side by side.

This is a simulation, not a test with viewers.

Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
free software under the GNU General Public License version 2 or later.
"""
import math
import sys

# Machado et al. 2009, severity 1.0, for linear RGB:
SIMULATIONS = {
    "normal": ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)),
    "protan": ((0.152286, 1.052583, -0.204868), (0.114503, 0.786281, 0.099216), (-0.003882, -0.048116, 1.051998)),
    "deutan": ((0.367322, 0.860646, -0.227968), (0.280085, 0.672501, 0.047413), (-0.011820, 0.042940, 0.968881)),
    "tritan": ((1.255528, -0.076749, -0.178779), (-0.078411, 0.930809, 0.147602), (0.004733, 0.691367, 0.303900)),
}

# Smallest acceptable CIE76 difference, under every simulation:
# These limits are a judgment call, set so that red-to-green and cyclic maps
# fail and the established colorblind-safe maps pass:
MIN_END_TO_END = 25.0  # between the two ends of any map
MIN_CENTER_TO_END = 20.0  # between the center and each end
MIN_SIDE_TO_SIDE = 25.0  # diverging maps: between the points halfway from the center to each end


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def simulate(rgb, kind):
    """Returns the linear RGB a viewer of the given kind sees for an sRGB color with components in 0..1."""
    lin = [srgb_to_linear(c) for c in rgb]
    m = SIMULATIONS[kind]
    return [min(1.0, max(0.0, sum(m[i][j] * lin[j] for j in range(3)))) for i in range(3)]


def linear_to_lab(lin):
    x = 0.4124564 * lin[0] + 0.3575761 * lin[1] + 0.1804375 * lin[2]
    y = 0.2126729 * lin[0] + 0.7151522 * lin[1] + 0.0721750 * lin[2]
    z = 0.0193339 * lin[0] + 0.1191920 * lin[1] + 0.9503041 * lin[2]

    def f(t):
        return t ** (1.0 / 3.0) if t > 216.0 / 24389.0 else (24389.0 / 27.0 * t + 16.0) / 116.0

    fx, fy, fz = f(x / 0.95047), f(y), f(z / 1.08883)
    return (116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz))


def difference(rgb1, rgb2, kind):
    """CIE76 difference between two sRGB colors as a viewer of the given kind sees them."""
    return math.dist(linear_to_lab(simulate(rgb1, kind)), linear_to_lab(simulate(rgb2, kind)))


def read_cpt(file_name):
    """Reads "value red green blue" rows; returns (values, colors) with color components in 0..1."""
    values, colors = [], []
    with open(file_name) as f:
        for line in f:
            fields = line.split()
            if not fields:
                continue
            if len(fields) != 4:
                raise ValueError("%s: malformed row %r" % (file_name, line))
            values.append(float(fields[0]))
            colors.append(tuple(float(c) / 255.0 for c in fields[1:]))
    if len(values) < 2:
        raise ValueError("%s: fewer than two rows" % file_name)
    return values, colors


def sample(values, colors, t):
    """Color at fraction t of the value range, linearly interpolated as the sandbox does."""
    v = values[0] + (values[-1] - values[0]) * t
    i = 0
    while i + 2 < len(values) and v > values[i + 1]:
        i += 1
    w = min(1.0, max(0.0, (v - values[i]) / (values[i + 1] - values[i])))
    return tuple(colors[i][c] * (1.0 - w) + colors[i + 1][c] * w for c in range(3))


def check(values, colors, center=0.5, diverging=False):
    """Returns (passed, rows): one row (kind, end-to-end, low-to-center, center-to-high, side-to-side, weakest of 8 steps) per simulation."""
    low, mid, high = sample(values, colors, 0.0), sample(values, colors, center), sample(values, colors, 1.0)
    side1, side2 = sample(values, colors, center * 0.5), sample(values, colors, center + (1.0 - center) * 0.5)
    steps = [sample(values, colors, i / 8.0) for i in range(9)]
    rows = []
    passed = True
    for kind in ("normal", "protan", "deutan", "tritan"):
        ends = difference(low, high, kind)
        to_low = difference(low, mid, kind)
        to_high = difference(mid, high, kind)
        weakest = min(difference(steps[i], steps[i + 1], kind) for i in range(8))
        sides = difference(side1, side2, kind)
        if ends < MIN_END_TO_END or to_low < MIN_CENTER_TO_END or to_high < MIN_CENTER_TO_END:
            passed = False
        if diverging and sides < MIN_SIDE_TO_SIDE:
            passed = False
        rows.append((kind, ends, to_low, to_high, sides, weakest))
    return passed, rows


def report(name, passed, rows):
    print("%s: %s" % (name, "pass" if passed else "REJECTED"))
    print("    %-7s %12s %14s %15s %13s %13s" % ("vision", "end to end", "low to center", "center to high", "side to side", "weakest step"))
    for row in rows:
        print("    %-7s %12.1f %14.1f %15.1f %13.1f %13.1f" % row)


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    all_passed = True
    diverging = "--diverging" in argv
    for file_name in [a for a in argv[1:] if a != "--diverging"]:
        values, colors = read_cpt(file_name)
        # A file with negative and positive values is a land-and-sea map; its center is the zero value:
        center = 0.5
        if values[0] < 0.0 < values[-1]:
            center = -values[0] / (values[-1] - values[0])
        passed, rows = check(values, colors, center, diverging)
        report(file_name, passed, rows)
        all_passed = all_passed and passed
    return 0 if all_passed else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
