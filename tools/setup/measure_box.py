#!/usr/bin/env python3
"""Measures the sandbox from the depth camera and writes the box layout.

Replaces the stock click-through in RawKinectViewer (base plane, then
four corners). Flatten the sand, clear the box, then from the repository
root:

    bin/GrabDepthFrames 0 -n 150 -raw /tmp/flat.txt
    python3 tools/setup/measure_box.py /tmp/flat.txt            # report only
    python3 tools/setup/measure_box.py /tmp/flat.txt --write etc/BoxLayout.txt

It fits a plane to the flat sand, finds the four edges of the sand
area, and reports how the box sits in the camera's view. The person at
the keypad is taken to stand at the side given by --near (default: the
low-y side of the camera's view), which puts east on their right.

Needs numpy and scipy.

Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
free software under the GNU General Public License version 2 or later.
"""
import argparse
import sys

import numpy as np
from scipy import ndimage


def load(file_name):
    lines = open(file_name).read().split("\n")
    width, height = (int(v) for v in lines[0].split())
    matrix = np.array([[float(v) for v in lines[i].split()] for i in range(1, 5)])
    depth = np.array([[float(v) for v in lines[5 + y].split()] for y in range(height)])
    return width, height, matrix, depth


def largest(mask):
    labels, count = ndimage.label(mask)
    if count == 0:
        return mask
    sizes = ndimage.sum(mask, labels, range(1, count + 1))
    return labels == 1 + int(np.argmax(sizes))


def fit_line(points):
    """Least-squares line through 2D points, dropping outliers; returns (point on line, unit direction)."""
    points = np.array(points)
    for _ in range(3):
        center = points.mean(0)
        direction = np.linalg.svd(points - center)[2][0]
        distance = (points - center) @ np.array([-direction[1], direction[0]])
        points = points[np.abs(distance) < max(0.5, 2.0 * distance.std())]
    return center, direction


def intersect(a, b):
    t = np.linalg.solve(np.c_[a[1], -b[1]], b[0] - a[0])
    return a[0] + t[0] * a[1]


def measure(file_name, wall_cm=2.5):
    width, height, matrix, depth = load(file_name)
    valid = depth >= 0
    px, py = np.meshgrid(np.arange(width) + 0.5, np.arange(height) + 0.5)
    points = np.stack([px, py, np.where(valid, depth, 800.0), np.ones_like(px)], -1) @ matrix.T
    x, y, z = (points[..., i] / points[..., 3] for i in range(3))

    # Plane through the flat sand: start from the middle of the view, then keep what lies close to the fit
    mask = valid.copy()
    mask[: height // 4] = mask[3 * height // 4 :] = False
    mask[:, : width // 4] = mask[:, 3 * width // 4 :] = False
    for _ in range(4):
        a = np.c_[x[mask], y[mask], np.ones(mask.sum())]
        c = np.linalg.lstsq(a, z[mask], rcond=None)[0]
        residual = z - (c[0] * x + c[1] * y + c[2])
        mask = largest(valid & (np.abs(residual) < 1.5))
    normal = np.array([-c[0], -c[1], 1.0])
    normal /= np.linalg.norm(normal)  # points from the sand toward the camera
    origin = np.array([0.0, 0.0, c[2]])
    sand = largest(ndimage.binary_opening(valid & (np.abs(residual) < wall_cm), iterations=2))

    # Coordinates within the plane: u along the camera's x axis, v so that (u, v, normal) is right-handed
    u = np.array([1.0, 0.0, 0.0]) - normal * normal[0]
    u /= np.linalg.norm(u)
    v = np.cross(normal, u)
    pu = (x - origin[0]) * u[0] + (y - origin[1]) * u[1] + (z - origin[2]) * u[2]
    pv = (x - origin[0]) * v[0] + (y - origin[1]) * v[1] + (z - origin[2]) * v[2]

    ys, xs = np.nonzero(sand)
    sides = {"low-x": [], "high-x": [], "low-y": [], "high-y": []}
    for row in range(ys.min() + 40, ys.max() - 40):
        r = np.nonzero(sand[row])[0]
        if r[0] > 2:
            sides["low-x"].append((pu[row, r[0]], pv[row, r[0]]))
        if r[-1] < width - 3:
            sides["high-x"].append((pu[row, r[-1]], pv[row, r[-1]]))
    for column in range(xs.min() + 60, xs.max() - 60):
        r = np.nonzero(sand[:, column])[0]
        if r[0] > 2:
            sides["low-y"].append((pu[r[0], column], pv[r[0], column]))
        if r[-1] < height - 3:
            sides["high-y"].append((pu[r[-1], column], pv[r[-1], column]))
    seen = {name: len(samples) for name, samples in sides.items()}
    missing = [name for name, count in seen.items() if count < 60]
    if missing:
        return dict(error="The camera does not see the %s edge of the sand along enough of its length to measure it." % " or ".join(missing), seen=seen)
    lines = {name: fit_line(samples) for name, samples in sides.items()}

    inverse = np.linalg.inv(matrix)

    def to_camera(p):
        return origin + p[0] * u + p[1] * v

    def to_pixel(p):
        q = inverse @ np.r_[to_camera(p), 1.0]
        return q[:2] / q[3]

    corners = {(a, b): intersect(lines[a], lines[b]) for a in ("low-x", "high-x") for b in ("low-y", "high-y")}
    # The view's footprint on the sand plane
    footprint = []
    for cx, cy in ((0, 0), (width, 0), (0, height), (width, height)):
        near, far = (matrix @ np.array([cx, cy, d, 1.0]) for d in (700.0, 900.0))
        near, far = near[:3] / near[3], far[:3] / far[3]
        t = (normal @ (origin - near)) / (normal @ (far - near))
        hit = near + t * (far - near) - origin
        footprint.append((hit @ u, hit @ v))
    return dict(
        width=width, height=height, normal=normal, offset=float(normal @ origin), tilt=float(np.degrees(np.arccos(normal[2]))),
        flatness=float(residual[ndimage.binary_erosion(sand, iterations=15)].std()), corners=corners, lines=lines, footprint=footprint,
        to_camera=to_camera, to_pixel=to_pixel, sand=sand, residual=residual, coverage=float(sand.sum()),
    )


def main():
    parser = argparse.ArgumentParser(description="Measures the sandbox from a GrabDepthFrames -raw dump and writes the box layout.")
    parser.add_argument("raw", help="file written by bin/GrabDepthFrames -raw")
    parser.add_argument("--near", choices=("low-y", "high-y", "low-x", "high-x"), default="low-y", help="side of the camera's view where the keypad sits (default low-y)")
    parser.add_argument("--inset", type=float, default=0.0, help="move each edge inward by this many cm, to keep the walls out (default 0)")
    parser.add_argument("--write", help="box layout file to write, for example etc/BoxLayout.txt")
    args = parser.parse_args()

    m = measure(args.raw)
    if "error" in m:
        print(m["error"])
        print("Edge samples found:", m["seen"])
        return 1
    print("Sand plane: %.1f cm from the camera, tilted %.1f degrees from square-on. Flatness of the sand: %.2f cm (standard deviation)." % (-m["offset"], m["tilt"], m["flatness"]))

    # Order the corners as the person at the keypad sees them: near left, near right, far left, far right.
    # Seen from the camera, with x to the right and y up, someone at the low-y side looking in has +x on their right.
    turn = {"low-y": 0, "high-x": 1, "high-y": 2, "low-x": 3}[args.near]
    c = m["corners"]
    ring = [c[("low-x", "low-y")], c[("high-x", "low-y")], c[("high-x", "high-y")], c[("low-x", "high-y")]]  # counter-clockwise from above
    ring = ring[turn:] + ring[:turn]
    near_left, near_right, far_right, far_left = ring
    if args.inset > 0.0:
        center = sum(ring) / 4.0
        long_axis = (near_right - near_left + far_right - far_left) / 2.0
        short_axis = (far_left - near_left + far_right - near_right) / 2.0
        scale_long = 1.0 - 2.0 * args.inset / np.linalg.norm(long_axis)
        scale_short = 1.0 - 2.0 * args.inset / np.linalg.norm(short_axis)
        el, es = long_axis / np.linalg.norm(long_axis), short_axis / np.linalg.norm(short_axis)

        def shrink(p):
            d = p - center
            return center + el * (d @ el) * scale_long + es * (d @ es) * scale_short

        near_left, near_right, far_right, far_left = (shrink(p) for p in ring)
    ordered = [("near left", near_left), ("near right", near_right), ("far left", far_left), ("far right", far_right)]

    wide = (np.linalg.norm(near_right - near_left), np.linalg.norm(far_right - far_left))
    deep = (np.linalg.norm(far_left - near_left), np.linalg.norm(far_right - near_right))
    edge = near_right - near_left
    print("Sand area: %.1f cm wide at the near side, %.1f cm at the far side; %.1f cm deep on the left, %.1f cm on the right." % (wide[0], wide[1], deep[0], deep[1]))
    print("The box is turned %.1f degrees in the camera's view." % np.degrees(np.arctan2(edge[1], edge[0])))
    worst = None
    for name, p in ordered:
        pixel = m["to_pixel"](p)
        margin = min(pixel[0], m["width"] - pixel[0], pixel[1], m["height"] - pixel[1])
        cm = margin * (-m["offset"]) / 590.0
        print("  %-10s corner: pixel (%.0f, %.0f), %s the view by about %.1f cm" % (name, pixel[0], pixel[1], "inside" if margin >= 0 else "OUTSIDE", abs(cm)))
        worst = cm if worst is None else min(worst, cm)
    fu = [p[0] for p in m["footprint"]]
    fv = [p[1] for p in m["footprint"]]
    center = sum(p for _, p in ordered) / 4.0
    print("Box center is %.1f cm from the view's center along the camera's x axis and %.1f cm along its y axis." % (center[0] - (min(fu) + max(fu)) / 2.0, center[1] - (min(fv) + max(fv)) / 2.0))
    if worst < 0:
        print("At least one corner is outside the camera's view. Re-aim the camera, or use --inset to give up a strip of sand.")

    if args.write:
        if worst < 0:
            print("Not writing %s while a corner is out of view." % args.write)
            return 1
        with open(args.write, "w") as f:
            f.write("(%.10f, %.10f, %.10f), %.6f\n" % (m["normal"][0], m["normal"][1], m["normal"][2], m["offset"]))
            for _, p in ordered:
                q = m["to_camera"](p)
                f.write("(%16.10f, %16.10f, %16.10f)\n" % (q[0], q[1], q[2]))
        print("Wrote %s" % args.write)
    return 0


if __name__ == "__main__":
    sys.exit(main())
