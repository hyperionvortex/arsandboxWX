#!/usr/bin/env python3
"""Tests for the challenge target prep script. Needs numpy and
matplotlib; the comparison with the C++ code also needs
Met/tests/ScoreTarget (built by "make -C Met/tests test").

    python3 tools/challenge/test_make_target.py
"""
import math
import os
import shutil
import subprocess
import sys
import tempfile

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import make_target as mt

failed = 0
work = tempfile.mkdtemp(prefix="met-target-test-")


def check(condition, what):
    global failed
    if not condition:
        failed += 1
        print("FAILED:", what)
    else:
        print("ok     ", what)


def run(*argv):
    """Runs the script's own entry point; returns the result dict, or the error message."""
    args = mt.build_parser().parse_args(list(argv))
    try:
        return mt.make_target(args)
    except mt.TargetError as err:
        return str(err)


prefix = os.path.join(work, "cutoff")
pattern = ["--feature", "low:-400,0,240,350", "--feature", "ridge:700,0,120,300,900,0", "--gradient", "0,-60"]

# An idealized target:
result = run(prefix, "--name", "Cut-off low", *pattern)
check(isinstance(result, dict), "an idealized target is made")
if isinstance(result, dict):
    check(all(os.path.getsize(f) > 1000 for f in result["files"]) and len(result["files"]) == 4, "the target file and three maps are written")
    check(result["ref"] == 9120.0, "level sand stands for the upper level's base value (9120 m)")
    check(abs(result["mean_cm"]) <= 0.5, "the average sand height is within half a contour of level (%.2f cm)" % result["mean_cm"])
    check(abs(result["dig"] - 5.0) < 0.25, "the dig depth is reported (%.1f cm for a 240 m low)" % result["dig"])
    check(not result["notes"], "no warnings for a target that fits")

    # The same numbers come back from the C++ reader and field code:
    scorer = os.path.join(ROOT, "Met", "tests", "ScoreTarget")
    if os.path.exists(scorer):
        out = subprocess.run([scorer, prefix + ".mst", "-fields"], capture_output=True, text=True)
        check(out.returncode == 0, "the C++ reader accepts the file")
        lines = out.stdout.splitlines()
        scores = dict(line.split(None, 1) for line in lines[: lines.index("fields 160 120")])
        check(scores["name"] == "Cut-off low" and scores["units"] == "m", "name and preset survive the round trip")
        check(float(scores["heightRmse"]) == 0.0 and float(scores["heightCorrelation"]) == 1.0 and float(scores["vorticityCorrelation"]) == 1.0, "the target scores perfectly against itself")
        cpp = np.array([[float(v) for v in line.split()] for line in lines[lines.index("fields 160 120") + 1 :]]).reshape(120, 160, 2)
        check(np.abs(cpp[:, :, 0] - result["field"]).max() < 0.02, "the smoothed field matches the C++ code within 0.02 m (worst %.4f)" % np.abs(cpp[:, :, 0] - result["field"]).max())
        worst = np.abs(cpp[:, :, 1] - result["vorticity"]).max()
        check(worst < 0.05, "vorticity matches the C++ code within 0.05e-5/s (worst %.4f, range %.1f to %.1f)" % (worst, result["vorticity"].min(), result["vorticity"].max()))
        other = os.path.join(work, "shallow")
        run(other, "--no-pdf", "--feature", "low:-400,0,120,350", "--feature", "ridge:700,0,60,300,900,0", "--gradient", "0,-30")
        out = subprocess.run([scorer, prefix + ".mst", other + ".mst"], capture_output=True, text=True)
        scores = dict(line.split(None, 1) for line in out.stdout.splitlines())
        check(abs(float(scores["heightCorrelation"]) - 1.0) < 1.0e-4 and float(scores["heightRmse"]) > 20.0, "a half-strength build correlates but has a large height error")
    else:
        check(False, "Met/tests/ScoreTarget is built (run make -C Met/tests test first)")

    # The printed map's scale:
    check(result["map_cm"] == (20.0, 15.0), "a 100x75 cm box prints at 1/5 size on letter paper")
    check(mt.paper_scale((100.0, 75.0), (27.94, 21.59), (1.2, 2.3, 2.6)) == 5 and mt.paper_scale((20.0, 15.0), (27.94, 21.59), (1.2, 2.3, 2.6)) == 1, "the print scale is the largest simple fraction that fits")
    try:
        import matplotlib

        matplotlib.use("Agg")
        from matplotlib.backends.backend_pdf import PdfPages  # noqa: F401
        import re

        pdf = open(prefix + "-contours.pdf", "rb").read()
        box = re.search(rb"/MediaBox\s*\[\s*0\s+0\s+([\d.]+)\s+([\d.]+)", pdf)
        check(box is not None and abs(float(box.group(1)) - 792.0) < 0.5 and abs(float(box.group(2)) - 612.0) < 0.5, "the page is letter size, landscape")
    except ImportError:
        pass

# Targets the sand cannot reach:
message = run(os.path.join(work, "deep"), "--no-pdf", "--feature", "low:0,0,720,400")
check(isinstance(message, str) and "digging" in message and "--rescale" in message, "a low deeper than the sand stops with a clear message")
check(not os.path.exists(os.path.join(work, "deep.mst")), "and writes no target file")
message = run(os.path.join(work, "tall"), "--no-pdf", "--feature", "high:0,0,900,300")
check(isinstance(message, str) and "ridge" in message, "a ridge taller than practical stops too")
result = run(os.path.join(work, "deep"), "--no-pdf", "--feature", "low:0,0,720,400", "--rescale")
check(isinstance(result, dict) and result["factor"] < 1.0 and result["dig"] <= 10.0 + 1e-6 and any("shrunk" in n for n in result["notes"]), "--rescale shrinks it to fit and says by how much")
result = run(os.path.join(work, "shallowbox"), "--no-pdf", "--max-dig", "3", *pattern)
check(isinstance(result, str), "--max-dig sets the limit for a shallower box")

# Sand conservation: an idealized pattern is centered on level sand, so what is dug out is what gets piled up
result = run(os.path.join(work, "balanced"), "--no-pdf", "--feature", "low:0,0,180,900")
check(isinstance(result, dict) and abs(result["mean_cm"]) < 1.0e-3 and not result["notes"], "an idealized pattern needs no sand added or removed")

# Surface preset:
result = run(os.path.join(work, "surface"), "--no-pdf", "--preset", "surface", "--feature", "low:0,0,24,400")
check(isinstance(result, dict) and result["ref"] == 1000.0 and 6.0 < result["dig"] < 7.5, "a 24 hPa surface low is scaled at 3.2 hPa per cm (dig %.1f cm)" % (result["dig"] if isinstance(result, dict) else 0.0))

check(abs(mt.vorticity_factor("surface", 45.0, 30.0) / mt.vorticity_factor("surface", 45.0) - 0.75) < 1e-9, "30 degrees of friction lowers the answer key's vorticity to 75%, as in the sandbox")
check(abs(mt.vorticity_factor("upper", 45.0) - mt.GRAVITY / (2 * mt.EARTH_OMEGA * math.sin(math.radians(45.0))) * 1e5) < 1e-6, "with friction off the factor is g/f")

# Curved axes: a bend of zero is the straight feature, and a bent ridge peaks along its arc
dx, dy = np.meshgrid(np.linspace(-900.0, 900.0, 61), np.linspace(-900.0, 900.0, 61))
along0, across0 = mt.axis_coordinates(dx, dy, 20.0, 600.0, 0.0)
along1, across1 = mt.axis_coordinates(dx, dy, 20.0, 600.0, 1.0e-3)
check(np.abs(along0 - along1).max() < 0.1 and np.abs(across0 - across1).max() < 0.1, "a vanishing bend gives the straight axis")
along, across = mt.axis_coordinates(np.array([0.0]), np.array([0.0]), 0.0, 600.0, 80.0)
check(abs(along[0]) < 1e-9 and abs(across[0]) < 1e-9, "the middle of a bent axis is its origin")
radius = 2.0 * 600.0 / math.radians(80.0)
north_end = (radius * (1.0 - math.cos(math.radians(40.0))), radius * math.sin(math.radians(40.0)))  # 600 km along an arc curling east
along, across = mt.axis_coordinates(np.array([north_end[0]]), np.array([north_end[1]]), 0.0, 600.0, 80.0)
check(abs(along[0] - 600.0) < 1e-6 and abs(across[0]) < 1e-6 and north_end[0] > 0.0, "with a positive bend the northern end of a north-south axis curls east")
along, across = mt.axis_coordinates(np.array([-north_end[0]]), np.array([north_end[1]]), 0.0, 600.0, -80.0)
check(abs(along[0] - 600.0) < 1e-6 and abs(across[0]) < 1e-6, "with a negative bend it curls west")

# The lesson patterns: each fits the sand, balances, and has the shape its name says
x, y = mt.box_coordinates((160, 120), 3000.0)


def trough_axis_shift(name):
    """East-west position of the lowest height 300 km north of the trough's middle minus that 300 km south of it."""
    result = run(os.path.join(work, name), "--no-pdf", "--lesson", name)
    field = result["field"] - (-120.0 * y / 1000.0)  # Take the background gradient back out
    row = lambda north: int(round((north + 200.0) / (3000.0 / 160) + 60 - 0.5))
    return x[0, np.argmin(field[row(300.0)])] - x[0, np.argmin(field[row(-300.0)])], result


for name in sorted(mt.LESSONS):
    result = run(os.path.join(work, name), "--no-pdf", "--lesson", name)
    check(isinstance(result, dict) and result["dig"] < 10.0 and result["ridge"] < 12.0 and abs(result["mean_cm"]) < 1e-3, "lesson %s fits the sand and balances" % name)
shift, _ = trough_axis_shift("neutral-trough")
check(abs(shift) < 40.0, "the neutral trough's axis runs north-south")
shift, _ = trough_axis_shift("positive-tilt-trough")
check(shift > 150.0, "the positively tilted trough's axis leans east with latitude: northeast to southwest (%.0f km over 600 km)" % shift)
shift, _ = trough_axis_shift("negative-tilt-trough")
check(shift < -150.0, "the negatively tilted trough's axis leans west with latitude: northwest to southeast")
fold = run(os.path.join(work, "fold"), "--no-pdf", "--lesson", "foldover-ridge")["field"]
back = run(os.path.join(work, "back"), "--no-pdf", "--lesson", "bentback-ridge")["field"]
check(np.abs(fold - back[:, ::-1]).max() < 1e-6, "the bent-back ridge is the mirror image of the foldover ridge")
check(isinstance(run(os.path.join(work, "x"), "--no-pdf", "--lesson", "occlusion"), str), "an unknown lesson is an error")
check(isinstance(run(os.path.join(work, "x"), "--no-pdf", "--lesson", "neutral-trough", "--feature", "low:0,0,100,300"), str), "a lesson cannot be mixed with other sources")

# Highs and lows for the handout
bowl = -np.exp(-0.5 * ((x + 400.0) ** 2 + y**2) / 300.0**2) * 200.0 + np.exp(-0.5 * ((x - 500.0) ** 2 + (y - 100.0) ** 2) / 300.0**2) * 150.0
marks = mt.find_extrema(bowl, 60.0)
check(len(marks) == 2 and sorted(m[0] for m in marks) == [False, True], "one low and one high are marked on a map that has one of each")
check(mt.find_extrema(np.zeros((120, 160)), 60.0) == [], "a flat map gets no marks")

# Levels
result = run(os.path.join(work, "lvl300"), "--no-pdf", "--feature", "low:0,0,120,300")
check(isinstance(result, dict) and abs(result["ref"] - 9120.0) < 1e-9 and "level 300" in open(os.path.join(work, "lvl300.mst")).read(), "the upper level is 300 hPa, with level sand at 9120 m")
result = run(os.path.join(work, "lvl500"), "--no-pdf", "--preset", "upper500", "--feature", "low:0,0,120,300")
check(isinstance(result, dict) and abs(result["ref"] - 5520.0) < 1e-9 and "level 500" in open(os.path.join(work, "lvl500.mst")).read() and "preset upper\n" in open(os.path.join(work, "lvl500.mst")).read(), "500 hPa remains available as upper500")

# Bad input:
check(isinstance(run(os.path.join(work, "x"), "--no-pdf"), str), "no source is an error")
check(isinstance(run(os.path.join(work, "x"), "--no-pdf", "--feature", "swirl:0,0,1,1"), str), "an unknown feature is an error")
check(isinstance(run(os.path.join(work, "x"), "--no-pdf", "--feature", "low:0,0,100"), str), "a feature with too few numbers is an error")
check(isinstance(run(os.path.join(work, "x"), "--no-pdf", "--gfs", "nothing.grib2"), str), "a GFS target with no center is an error")
check(isinstance(run(os.path.join(work, "x"), "--no-pdf", "--grid", "100x100", "--feature", "low:0,0,100,300"), str), "a grid shaped unlike the box is an error")

# The map projection: distances and directions from the center are true.
lat, lon = mt.box_to_latlon(np.array([0.0, 0.0, 1000.0, 0.0]), np.array([0.0, 1000.0, 0.0, -2000.0]), 45.0, -95.0)
degree = math.pi * mt.EARTH_RADIUS_KM / 180.0
check(abs(lat[0] - 45.0) < 1e-9 and abs(lon[0] + 95.0) < 1e-9, "the box center is the requested point")
check(abs(lat[1] - (45.0 + 1000.0 / degree)) < 1e-6 and abs(lon[1] + 95.0) < 1e-6, "1000 km north is 1000 km along the meridian")
check(abs(lat[3] - (45.0 - 2000.0 / degree)) < 1e-6, "2000 km south likewise")


def great_circle(lat1, lon1, lat2, lon2):
    p1, p2, dl = math.radians(lat1), math.radians(lat2), math.radians(lon2 - lon1)
    return mt.EARTH_RADIUS_KM * math.acos(math.sin(p1) * math.sin(p2) + math.cos(p1) * math.cos(p2) * math.cos(dl))


check(abs(great_circle(45.0, -95.0, lat[2], lon[2]) - 1000.0) < 1e-6 and lat[2] < 45.0, "1000 km east is 1000 km along a great circle, curving south of the parallel")

# Sampling a latitude-longitude grid, with the usual GFS layout: north to south, longitudes 0 to 359:
lats = np.arange(90.0, -90.5, -1.0)
lons = np.arange(0.0, 360.0, 1.0)
analytic = lambda la, lo: 5500.0 + 3.0 * la + 40.0 * np.cos(np.radians(lo))
values = analytic(lats[:, None], lons[None, :])
x, y = mt.box_coordinates((160, 120), 3000.0)
lat, lon = mt.box_to_latlon(x, y, 45.0, -95.0)
sampled = mt.sample_latlon_grid(values, lats, lons, lat, lon)
check(np.abs(sampled - analytic(lat, lon)).max() < 0.01, "a field on a global 1 degree grid is recovered at the box's points (worst %.4f m)" % np.abs(sampled - analytic(lat, lon)).max())
lat, lon = mt.box_to_latlon(x, y, 50.0, 0.5)
sampled = mt.sample_latlon_grid(values, lats, lons, lat, lon)
check(np.abs(sampled - analytic(lat, lon)).max() < 0.01, "also across the 0 degree meridian, where the grid wraps")
try:
    mt.sample_latlon_grid(values[40:60], lats[40:60], lons, *mt.box_to_latlon(x, y, 45.0, -95.0))
    check(False, "a box reaching outside regional data is refused")
except mt.TargetError as err:
    check("outside the data" in str(err), "a box reaching outside regional data is refused")

# A GFS-like file through the whole script, if xarray is installed:
try:
    import xarray

    data = xarray.Dataset({"gh": (("latitude", "longitude"), values)}, coords={"latitude": lats, "longitude": lons})
    data.to_netcdf(os.path.join(work, "fake.nc"))
    result = run(os.path.join(work, "fake"), "--no-pdf", "--gfs", os.path.join(work, "fake.nc"), "--center", "45,-95")
    check(isinstance(result, dict) and result["latitude"] == 45.0 and "GFS analysis" in result["source"], "a latitude-longitude file becomes a target, with vorticity at the box's latitude")
    if isinstance(result, dict):
        print("        fake analysis: level sand %g m, dig %.1f cm, ridge %.1f cm" % (result["ref"], result["dig"], result["ridge"]))
    result = run(os.path.join(work, "fixed"), "--no-pdf", "--gfs", os.path.join(work, "fake.nc"), "--center", "45,-95", "--ref-value", "5820")
    check(isinstance(result, dict) and any("WARNING" in n and "removed" in n for n in result["notes"]), "a fixed base value far above an analysis's average warns that sand must be removed")
    steep = xarray.Dataset({"gh": (("latitude", "longitude"), 5500.0 + 60.0 * (lats[:, None] - 45.0) + 0.0 * lons[None, :])}, coords={"latitude": lats, "longitude": lons})
    steep.to_netcdf(os.path.join(work, "steep.nc"))
    message = run(os.path.join(work, "steep"), "--no-pdf", "--gfs", os.path.join(work, "steep.nc"), "--center", "45,-95")
    check(isinstance(message, str) and "does not fit the sand" in message, "an analysis too strong for the sand warns clearly")
except ImportError:
    print("        (xarray not installed; skipping the file test)")
except Exception as err:  # for example, no NetCDF writer
    print("        (file test skipped: %s)" % err)

# Smoothing matches a direct calculation:
grid = np.zeros((9, 9))
grid[4, 4] = 1.0
smooth = mt.gaussian_smooth(grid, 1.0)
check(abs(smooth.sum() - 1.0) < 1e-12 and abs(smooth[4, 4] - (1.0 / np.exp(-0.5 * np.arange(-3, 4) ** 2).sum()) ** 2) < 1e-12, "smoothing keeps the total and uses a kernel out to three widths")
edge = np.zeros((5, 5))
edge[0, 0] = 1.0
check(abs(mt.gaussian_smooth(edge, 1.0).sum() - 1.0) < 1e-12, "smoothing keeps the total at a corner, where the field is mirrored")

shutil.rmtree(work, ignore_errors=True)
print("%d failed" % failed)
sys.exit(1 if failed else 0)
