#!/usr/bin/env python3
"""Makes a Met Sandbox challenge: a target file for the sandbox and
printable maps for students.

Run on a development machine with numpy and matplotlib (and, for GFS
files, xarray and cfgrib). Examples:

    # An idealized pattern: a low and a ridge on a north-south gradient
    make_target.py out/cutoff --name "Cut-off low" \\
        --feature low:-400,0,240,350 --feature ridge:700,0,120,300,900,0 \\
        --gradient 0,-60

    # A 500 hPa analysis from a GFS file already on disk
    make_target.py out/jan15 --gfs gfs.t12z.pgrb2.0p25.anl --center 45,-95

    # The same, fetching just the one field from the public AWS archive
    make_target.py out/jan15 --gfs-time 2026-01-15T12 --center 45,-95

Writes <prefix>.mst (the target file; copy it to the sandbox),
<prefix>-contours.pdf (the default handout), <prefix>-color.pdf, and
<prefix>-key.pdf (the answer key, with the target's vorticity).

Features are placed in km east and north of the box center:

    low:x,y,depth,radius          round low; depth in m or hPa, radius is
    high:x,y,height,radius        the distance at which it has fallen to
                                  61% (one standard deviation)
    trough:x,y,depth,width,length,angle[,bend]
    ridge:x,y,height,width,length,angle[,bend]
                                  elongated; angle is the direction of the
                                  long axis in degrees clockwise from north.
                                  With a bend, the axis is an arc turning by
                                  that many degrees, clockwise positive, from
                                  one end to the other

Ready-made lesson patterns (tilted troughs, foldover and bent-back
ridges):

    make_target.py out/lessons --lesson all
    make_target.py out/negative --lesson negative-tilt-trough
    make_target.py --lesson list

Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
free software under the GNU General Public License version 2 or later.
"""
import argparse
import datetime
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools", "colormaps"))

EARTH_RADIUS_KM = 6371.0
EARTH_OMEGA = 7.2921e-5
GRAVITY = 9.80665
AIR_DENSITY = 1.2
MIN_RATE = 2.0 * EARTH_OMEGA * math.sin(math.radians(15.0))

# The sandbox's defaults for each preset (etc/SARndbox.cfg, section Met):
PRESETS = {
    "upper": dict(title="300 hPa height", units="m", ref=9120.0, scale=48.0, interval=60.0, fill=(8640.0, 9600.0), force=GRAVITY, friction=0.0, level=300),
    "upper500": dict(title="500 hPa height", units="m", ref=5520.0, scale=48.0, interval=60.0, fill=(5040.0, 6000.0), force=GRAVITY, friction=0.0, level=500),
    "surface": dict(title="Sea-level pressure", units="hPa", ref=1000.0, scale=3.2, interval=4.0, fill=(968.0, 1032.0), force=100.0 / AIR_DENSITY, friction=30.0, level=0),
}

GFS_BUCKET = "https://noaa-gfs-bdp-pds.s3.dualstack.us-east-1.amazonaws.com"  # The dual-stack address also answers on IPv6-only networks


class TargetError(Exception):
    """A problem the user can fix, reported without a traceback."""


# ----------------------------------------------------------------------
# The same field calculations as Met/MetFields.cpp


def gaussian_smooth(grid, sigma_cells):
    """Separable Gaussian smoothing out to three standard deviations, mirroring the field past its edges."""
    if sigma_cells <= 0.01:
        return grid.copy()
    radius = int(math.ceil(sigma_cells * 3.0))
    offsets = np.arange(-radius, radius + 1)
    kernel = np.exp(-0.5 * offsets**2 / sigma_cells**2)
    kernel /= kernel.sum()
    result = grid
    for axis in (1, 0):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (radius, radius)
        padded = np.pad(result, pad, mode="symmetric")
        result = np.apply_along_axis(lambda row: np.convolve(row, kernel, mode="valid"), axis, padded)
    return result


def calc_fields(height_cm, ref, scale, cell_km, sigma1_km, sigma2_km):
    """Returns (field smoothed for contours, Laplacian of the more strongly smoothed field per m^2)."""
    sigma2_km = max(sigma1_km, sigma2_km)
    smooth1 = gaussian_smooth(height_cm, sigma1_km / cell_km)
    smooth2 = gaussian_smooth(smooth1, math.sqrt(sigma2_km**2 - sigma1_km**2) / cell_km)
    padded = np.pad(smooth2, 1, mode="symmetric")
    laplacian = padded[1:-1, :-2] + padded[1:-1, 2:] + padded[:-2, 1:-1] + padded[2:, 1:-1] - 4.0 * smooth2
    return ref + scale * smooth1, laplacian * scale / (cell_km * 1000.0) ** 2


def vorticity_factor(preset, latitude, friction_angle=0.0):
    """Factor from the field's Laplacian (per m^2) to relative vorticity in 1e-5/s, as the sandbox calculates it."""
    f = 2.0 * EARTH_OMEGA * math.sin(math.radians(latitude))
    r = abs(f) * math.tan(math.radians(friction_angle))
    if math.hypot(f, r) < MIN_RATE:
        r = math.sqrt(MIN_RATE**2 - f**2)
    return f * PRESETS[preset]["force"] / (f * f + r * r) * 1.0e5


# ----------------------------------------------------------------------
# Sources of the field


def box_coordinates(grid_size, map_width_km):
    """Returns (x, y) in km east and north of the box center at every cell center."""
    w, h = grid_size
    cell = map_width_km / w
    x = (np.arange(w) + 0.5) * cell - 0.5 * map_width_km
    y = (np.arange(h) + 0.5) * cell - 0.5 * cell * h
    return np.meshgrid(x, y)


def axis_coordinates(dx, dy, angle, length, bend):
    """Distances along and across a trough or ridge axis through the origin.

    The axis points toward `angle` degrees clockwise from north at its
    middle. With a bend, it is a circular arc that turns by `bend`
    degrees, clockwise positive, over the 2 * length centered on the
    middle; so with angle 0 and a positive bend, the northern end curls
    toward the east. Across is positive to the right of the axis.
    """
    a = math.radians(angle)
    if abs(bend) < 1.0e-6:
        return dx * math.sin(a) + dy * math.cos(a), dx * math.cos(a) - dy * math.sin(a)
    radius = 2.0 * length / math.radians(bend)  # Positive: the center of the arc is to the right of the axis
    center_x, center_y = math.cos(a) * radius, -math.sin(a) * radius
    vx, vy = dx - center_x, dy - center_y
    distance = np.hypot(vx, vy)
    across = math.copysign(1.0, radius) * (abs(radius) - distance)
    turn = np.arctan2(vy, vx) - math.atan2(-center_y, -center_x)
    turn = np.mod(turn + math.pi, 2.0 * math.pi) - math.pi
    return -radius * turn, across


# Ready-made patterns for class exercises: name -> (title, features, gradient, note for the instructor)
LESSONS = {
    "neutral-trough": ("Neutral trough", ["trough:0,200,200,300,700,0"], (0.0, -120.0), "The trough axis runs north-south."),
    "positive-tilt-trough": ("Positively tilted trough", ["trough:0,200,200,300,700,35"], (0.0, -120.0), "The trough axis runs from northeast to southwest."),
    "negative-tilt-trough": ("Negatively tilted trough", ["trough:0,200,200,300,700,-35"], (0.0, -120.0), "The trough axis runs from northwest to southeast."),
    "foldover-ridge": ("Foldover ridge", ["ridge:-350,-100,200,280,750,0,80", "low:450,250,150,300"], (0.0, -100.0), "The ridge's northern end curls east, over the top of the low."),
    "bentback-ridge": ("Bent-back ridge", ["ridge:350,-100,200,280,750,0,-80", "low:-450,250,150,300"], (0.0, -100.0), "The ridge's northern end curls back to the west."),
}


def idealized_field(features, gradient, grid_size, map_width_km):
    """Returns the field's departure from a flat field, in field units."""
    x, y = box_coordinates(grid_size, map_width_km)
    field = gradient[0] * x / 1000.0 + gradient[1] * y / 1000.0
    for feature in features:
        kind, _, rest = feature.partition(":")
        try:
            numbers = [float(n) for n in rest.split(",")]
        except ValueError:
            raise TargetError("Feature %r: everything after the colon must be numbers." % feature)
        sign = {"low": -1.0, "trough": -1.0, "high": 1.0, "ridge": 1.0}.get(kind)
        if sign is None:
            raise TargetError("Feature %r: the kind must be low, high, trough, or ridge." % feature)
        if kind in ("low", "high"):
            if len(numbers) != 4 or numbers[3] <= 0.0:
                raise TargetError("Feature %r: a %s takes x,y,amount,radius with a positive radius." % (feature, kind))
            cx, cy, amount, radius = numbers
            field += sign * amount * np.exp(-0.5 * ((x - cx) ** 2 + (y - cy) ** 2) / radius**2)
        else:
            if len(numbers) not in (6, 7) or numbers[3] <= 0.0 or numbers[4] <= 0.0:
                raise TargetError("Feature %r: a %s takes x,y,amount,width,length,angle and optionally bend, with positive width and length." % (feature, kind))
            cx, cy, amount, width, length, angle = numbers[:6]
            bend = numbers[6] if len(numbers) == 7 else 0.0
            if abs(bend) > 300.0:
                raise TargetError("Feature %r: the bend must be between -300 and 300 degrees." % feature)
            along, across = axis_coordinates(x - cx, y - cy, angle, length, bend)
            field += sign * amount * np.exp(-0.5 * (across / width) ** 2 - 0.5 * (along / length) ** 2)
    return field


def box_to_latlon(x_km, y_km, center_lat, center_lon):
    """Inverse azimuthal equidistant projection: distances and directions from the box center are true."""
    lat0 = math.radians(center_lat)
    rho = np.hypot(x_km, y_km)
    c = rho / EARTH_RADIUS_KM
    safe = np.where(rho > 0.0, rho, 1.0)
    lat = np.arcsin(np.clip(np.cos(c) * math.sin(lat0) + y_km * np.sin(c) * math.cos(lat0) / safe, -1.0, 1.0))
    lon = math.radians(center_lon) + np.arctan2(x_km * np.sin(c), safe * math.cos(lat0) * np.cos(c) - y_km * math.sin(lat0) * np.sin(c))
    lat = np.where(rho > 0.0, lat, lat0)
    lon = np.where(rho > 0.0, lon, math.radians(center_lon))
    return np.degrees(lat), np.degrees(lon)


def sample_latlon_grid(values, lats, lons, lat, lon):
    """Bilinear interpolation in a regular latitude-longitude grid; longitudes wrap if the grid is global."""
    lats = np.asarray(lats, dtype=float)
    lons = np.asarray(lons, dtype=float)
    values = np.asarray(values, dtype=float)
    if lats[0] > lats[-1]:
        lats = lats[::-1]
        values = values[::-1, :]
    dlon = lons[1] - lons[0]
    is_global = abs(dlon * len(lons) - 360.0) < 1.0e-6 * 360.0
    if is_global:
        lons = np.append(lons, lons[-1] + dlon)
        values = np.concatenate([values, values[:, :1]], axis=1)
        lon = lons[0] + np.mod(lon - lons[0], 360.0)
    elif lons[0] >= 0.0 and lons[-1] > 180.0:
        lon = np.mod(lon, 360.0)
    if lat.min() < lats[0] - 1.0e-9 or lat.max() > lats[-1] + 1.0e-9 or lon.min() < lons[0] - 1.0e-9 or lon.max() > lons[-1] + 1.0e-9:
        raise TargetError(
            "The box reaches latitude %.1f to %.1f and longitude %.1f to %.1f, outside the data, which cover latitude %.1f to %.1f and longitude %.1f to %.1f."
            % (lat.min(), lat.max(), lon.min(), lon.max(), lats[0], lats[-1], lons[0], lons[-1])
        )
    fi = np.clip((lat - lats[0]) / (lats[1] - lats[0]), 0.0, len(lats) - 1.0)
    fj = np.clip((lon - lons[0]) / dlon, 0.0, len(lons) - 1.0)
    i0 = np.minimum(fi.astype(int), len(lats) - 2)
    j0 = np.minimum(fj.astype(int), len(lons) - 2)
    wi, wj = fi - i0, fj - j0
    return (values[i0, j0] * (1 - wj) + values[i0, j0 + 1] * wj) * (1 - wi) + (values[i0 + 1, j0] * (1 - wj) + values[i0 + 1, j0 + 1] * wj) * wi


def read_gfs(file_name, preset):
    """Returns (values in m or hPa, latitudes, longitudes, description) from a GRIB2 or NetCDF file."""
    try:
        import xarray
    except ImportError:
        raise TargetError("Reading GFS files needs the xarray and cfgrib packages (python3-xarray, python3-cfgrib).")
    if not os.path.exists(file_name):
        raise TargetError("GFS file %s does not exist." % file_name)
    upper = PRESETS[preset]["level"] > 0
    if upper:
        keys = {"typeOfLevel": "isobaricInhPa", "shortName": "gh"}
        names = ("gh", "HGT", "z500", "hgt")
    else:
        keys = {"typeOfLevel": "meanSea", "shortName": "prmsl"}
        names = ("prmsl", "PRMSL", "msl", "slp")
    try:
        if file_name.endswith((".nc", ".nc4")):
            data = xarray.open_dataset(file_name)
        else:
            data = xarray.open_dataset(file_name, engine="cfgrib", backend_kwargs={"filter_by_keys": keys, "indexpath": ""})
    except Exception as err:
        raise TargetError("Cannot read %s: %s" % (file_name, err))
    variable = next((data[n] for n in names if n in data), None)
    if variable is None:
        raise TargetError("%s has no %s field (looked for %s)." % (file_name, PRESETS[preset]["title"], ", ".join(names)))
    if upper and "isobaricInhPa" in variable.dims:
        variable = variable.sel(isobaricInhPa=PRESETS[preset]["level"])
    elif upper and "isobaricInhPa" in variable.coords and float(variable.coords["isobaricInhPa"]) != PRESETS[preset]["level"]:
        raise TargetError("%s holds the %g hPa level, and this target is for %d hPa. Use --preset %s, or a file with the right level." % (file_name, float(variable.coords["isobaricInhPa"]), PRESETS[preset]["level"], "upper500" if float(variable.coords["isobaricInhPa"]) == 500.0 else "upper"))
    variable = variable.squeeze()
    lat_name = next(n for n in ("latitude", "lat") if n in variable.coords)
    lon_name = next(n for n in ("longitude", "lon") if n in variable.coords)
    if variable.ndim != 2:
        raise TargetError("%s: expected one two-dimensional field, found dimensions %s." % (file_name, variable.dims))
    values = variable.transpose(lat_name, lon_name).values.astype(float)
    if preset == "surface" and np.nanmean(values) > 20000.0:
        values = values / 100.0  # Pa to hPa
    when = str(variable.coords["time"].values)[:13] if "time" in variable.coords else "unknown time"
    return values, variable.coords[lat_name].values, variable.coords[lon_name].values, "GFS analysis valid %sZ" % when


def download_gfs(time_text, preset, out_name):
    """Fetches one field of a GFS 0.25 degree analysis from the public AWS archive, using the index to download only that field."""
    import urllib.error
    import urllib.request

    try:
        when = datetime.datetime.strptime(time_text, "%Y-%m-%dT%H")
    except ValueError:
        raise TargetError("--gfs-time must look like 2026-01-15T12.")
    if when.hour % 6 != 0:
        raise TargetError("GFS analyses exist for 00, 06, 12, and 18 UTC only.")
    url = "%s/gfs.%s/%02d/atmos/gfs.t%02dz.pgrb2.0p25.anl" % (GFS_BUCKET, when.strftime("%Y%m%d"), when.hour, when.hour)
    wanted = ":HGT:%d mb:" % PRESETS[preset]["level"] if PRESETS[preset]["level"] > 0 else ":PRMSL:mean sea level:"
    try:
        with urllib.request.urlopen(url + ".idx", timeout=60) as response:
            index = response.read().decode("ascii", "replace").splitlines()
    except (urllib.error.URLError, OSError) as err:
        raise TargetError("Cannot fetch %s.idx: %s. Check the time, and that this machine is online." % (url, err))
    start = end = None
    for number, line in enumerate(index):
        if wanted in line:
            start = int(line.split(":")[1])
            if number + 1 < len(index):
                end = int(index[number + 1].split(":")[1]) - 1
            break
    if start is None:
        raise TargetError("The archive's index for %s has no %s record." % (time_text, wanted.strip(":")))
    request = urllib.request.Request(url, headers={"Range": "bytes=%d-%s" % (start, "" if end is None else end)})
    try:
        with urllib.request.urlopen(request, timeout=120) as response, open(out_name, "wb") as out:
            out.write(response.read())
    except (urllib.error.URLError, OSError) as err:
        raise TargetError("Cannot fetch the field from %s: %s" % (url, err))
    return url


# ----------------------------------------------------------------------
# Fitting the field to the sand


def fit_to_sand(field, preset, ref, scale, interval, max_dig, max_ridge, rescale):
    """Returns (sand heights in cm, base-plane value, amplitude factor applied, list of notes).

    field is in field units. With ref None, the base-plane value is the
    field's mean rounded to a contour, so the sand needed about balances.
    """
    notes = []
    mean = float(field.mean())
    if ref is None:
        ref = round(mean / interval) * interval
    factor = 1.0
    height = (field - ref) / scale
    dig, ridge = -float(height.min()), float(height.max())
    if dig > max_dig or ridge > max_ridge:
        if not rescale:
            problems = []
            if dig > max_dig:
                problems.append("it needs digging %.1f cm below the base plane, and the limit is %.1f cm" % (dig, max_dig))
            if ridge > max_ridge:
                problems.append("it needs a ridge %.1f cm above the base plane, and the limit is %.1f cm" % (ridge, max_ridge))
            raise TargetError(
                "This target does not fit the sand: %s. Choose a milder case, change --max-dig or --max-ridge to match the box, or add --rescale to shrink the pattern to fit." % "; ".join(problems)
            )
        factor = min(max_dig / dig if dig > max_dig else 1.0, max_ridge / ridge if ridge > max_ridge else 1.0)
        height = height * factor
        notes.append("Pattern shrunk to %.0f%% of its real strength about %g %s to fit the sand." % (factor * 100.0, ref, PRESETS[preset]["units"]))
    mean_cm = float(height.mean())
    if abs(mean_cm) > 0.5 * interval / scale + 0.05:  # More than rounding the base value to a contour can explain
        notes.append(
            "WARNING: the target's average is %.1f cm %s the base plane, so building it needs sand %s. A base-plane value near %g would balance."
            % (abs(mean_cm), "above" if mean_cm > 0 else "below", "added" if mean_cm > 0 else "removed", round(mean / interval) * interval)
        )
    return height, ref, factor, notes


def write_target(file_name, height, header):
    with open(file_name, "w") as f:
        f.write("MetSandboxTarget 1\n")
        f.write("# Written by tools/challenge/make_target.py. Format: see Met/Challenge.h.\n")
        for key, value in header:
            f.write("%s %s\n" % (key, value))
        f.write("data\n")
        for row in height:
            f.write(" ".join("%.4f" % v for v in row) + "\n")


# ----------------------------------------------------------------------
# Printable maps


def find_extrema(field, interval, radius=20, border=8):
    """Highs and lows that stand out from their surroundings by at least half a contour interval, as (is high, column, row)."""
    result = []
    rows, columns = field.shape
    for row in range(border, rows - border):
        for column in range(border, columns - border):
            window = field[max(0, row - radius) : row + radius + 1, max(0, column - radius) : column + radius + 1]
            value = field[row, column]
            if value == window.max() and value - window.min() >= 0.5 * interval and (window == value).sum() == 1:
                result.append((True, column, row))
            elif value == window.min() and window.max() - value >= 0.5 * interval and (window == value).sum() == 1:
                result.append((False, column, row))
    return result


def paper_scale(box_cm, page_cm, margins_cm):
    """Largest simple fraction of full size at which the box fits the page inside its margins."""
    for denominator in (1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20):
        if box_cm[0] / denominator <= page_cm[0] - 2 * margins_cm[0] and box_cm[1] / denominator <= page_cm[1] - margins_cm[1] - margins_cm[2]:
            return denominator
    raise TargetError("The box is too large to print on this paper.")


def load_colormap(name):
    import cvd
    from matplotlib.colors import LinearSegmentedColormap

    path = name if os.path.sep in name else os.path.join(ROOT, "etc", "Met", "Colormaps", name + ".cpt")
    if not os.path.exists(path):
        raise TargetError("Colormap %s not found at %s." % (name, path))
    values, colors = cvd.read_cpt(path)
    span = values[-1] - values[0]
    return LinearSegmentedColormap.from_list(name, [((v - values[0]) / span, c) for v, c in zip(values, colors)], N=256)


def draw_map(file_name, kind, info, large_print=False, paper="letter"):
    """Writes one PDF page. kind is "contours", "color", or "key". Returns the map's size on paper in cm."""
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.backends.backend_pdf import PdfPages

    page_in = {"letter": (11.0, 8.5), "a4": (11.693, 8.268)}[paper]
    page_cm = (page_in[0] * 2.54, page_in[1] * 2.54)
    margins = (1.2, 2.3, 2.6)  # sides, bottom, top, in cm
    denominator = paper_scale(info["box_cm"], page_cm, margins)
    map_cm = (info["box_cm"][0] / denominator, info["box_cm"][1] / denominator)
    font = 13.0 if large_print else 9.0
    line = 1.8 if large_print else 1.0
    preset = PRESETS[info["preset"]]
    half_w = 0.5 * info["map_width_km"]
    half_h = half_w * info["box_cm"][1] / info["box_cm"][0]

    fig = plt.figure(figsize=page_in)
    left = 0.5 * (page_cm[0] - map_cm[0])
    ax = fig.add_axes([left / page_cm[0], margins[1] / page_cm[1], map_cm[0] / page_cm[0], map_cm[1] / page_cm[1]])
    extent = (-half_w, half_w, -half_h, half_h)
    x, y = box_coordinates(info["grid_size"], info["map_width_km"])
    field = info["field"]
    levels = np.arange(math.floor(field.min() / info["interval"]), math.ceil(field.max() / info["interval"]) + 1) * info["interval"]

    if kind == "color":
        ax.imshow(field, origin="lower", extent=extent, cmap=load_colormap(info["colormap"]), vmin=info["fill_range"][0], vmax=info["fill_range"][1], interpolation="bilinear", aspect="auto")
    elif kind == "key":
        limit = info["overlay_max"]
        image = ax.imshow(info["vorticity"], origin="lower", extent=extent, cmap=load_colormap(info["overlay_colormap"]), vmin=-limit, vmax=limit, interpolation="bilinear", aspect="auto")
        ax.contour(x, y, info["vorticity"], levels=[0.0], colors="k", linewidths=line * 0.8, linestyles="dashed")
        # The sandbox masks a band along the walls and leaves it out of the score; gray it here too:
        band = info["border_km"]
        for corner, w, h in (((-half_w, -half_h), 2 * half_w, band), ((-half_w, half_h - band), 2 * half_w, band), ((-half_w, -half_h + band), band, 2 * (half_h - band)), ((half_w - band, -half_h + band), band, 2 * (half_h - band))):
            ax.add_patch(matplotlib.patches.Rectangle(corner, w, h, facecolor="0.75", edgecolor="none", zorder=1.5))
        bar = fig.add_axes([left / page_cm[0], 1.1 / page_cm[1], 6.0 / page_cm[0], 0.35 / page_cm[1]])
        fig.colorbar(image, cax=bar, orientation="horizontal")
        bar.tick_params(labelsize=font * 0.85)
        friction = "friction off" if info["friction_angle"] == 0 else "friction on at %g\N{DEGREE SIGN}" % info["friction_angle"]
        bar.set_xlabel("Relative vorticity at %g\N{DEGREE SIGN}%s, %s (10⁻⁵ s⁻¹); dashed line is zero" % (abs(info["latitude"]), "N" if info["latitude"] >= 0 else "S", friction), fontsize=font * 0.85)

    if len(levels) > 0 and field.max() > field.min():
        widths = [line * 2.4 if abs(level - info["ref"]) < 1.0e-6 * info["interval"] else line for level in levels]
        contours = ax.contour(x, y, field, levels=levels, colors="k", linewidths=widths)
        ax.clabel(contours, fmt="%g", fontsize=font, inline=True)
    # Mark the highs and lows, as the sandbox does
    for high, mark_x, mark_y in find_extrema(field, info["interval"]):
        ax.text(x[0, mark_x], y[mark_y, 0], "H" if high else "L", fontsize=font * 1.8, weight="bold", ha="center", va="center", color="k", bbox=dict(boxstyle="round,pad=0.15", facecolor="white", edgecolor="k", linewidth=line * 0.8))
    ax.set_xlim(-half_w, half_w)
    ax.set_ylim(-half_h, half_h)
    ax.set_xticks([])
    ax.set_yticks([])
    for spine in ax.spines.values():
        spine.set_linewidth(line * 1.5)

    # Title and notes above the map:
    top = (margins[1] + map_cm[1]) / page_cm[1]
    titles = {"contours": "", "color": "", "key": "Answer key: "}
    fig.text(left / page_cm[0], top + 1.25 / page_cm[1], titles[kind] + info["name"], fontsize=font * 1.7, weight="bold", va="bottom")
    fig.text(
        left / page_cm[0],
        top + 0.25 / page_cm[1],
        "%s, contours every %g %s. The thick contour, %g %s, is level sand.\n%s" % (preset["title"], info["interval"], preset["units"], info["ref"], preset["units"], info["build_note"]),
        fontsize=font,
        va="bottom",
        linespacing=1.4,
    )

    # North arrow, to the right above the map:
    arrow_x = (left + map_cm[0] - 0.6) / page_cm[0]
    fig.patches.append(matplotlib.patches.FancyArrow(arrow_x, top + 0.3 / page_cm[1], 0.0, 1.2 / page_cm[1], width=0.0015, head_width=0.012, head_length=0.5 / page_cm[1], length_includes_head=True, color="k", transform=fig.transFigure))
    fig.text(arrow_x, top + 1.6 / page_cm[1], "N", fontsize=font * 1.3, weight="bold", ha="center", va="bottom")

    # Scale bar and print scale, below the map:
    bar_km = 500.0 if info["map_width_km"] >= 1500.0 else 100.0
    bar_cm = bar_km / info["map_width_km"] * map_cm[0]
    bar_left = left + map_cm[0] - bar_cm
    bar_y = (margins[1] - 0.6) / page_cm[1]
    fig.lines.append(matplotlib.lines.Line2D([bar_left / page_cm[0], (bar_left + bar_cm) / page_cm[0]], [bar_y, bar_y], color="k", linewidth=line * 2.5, transform=fig.transFigure, solid_capstyle="butt"))
    fig.text((bar_left + 0.5 * bar_cm) / page_cm[0], bar_y - 0.15 / page_cm[1], "%g km" % bar_km, fontsize=font, ha="center", va="top")
    if kind != "key":
        size_text = "Printed at 1/%d of sandbox size: 1 cm here is %g cm of sand, or %g km. Source: %s" % (denominator, denominator, denominator * info["map_width_km"] / info["box_cm"][0], info["source"])
        fig.text(left / page_cm[0], bar_y - 0.15 / page_cm[1], size_text, fontsize=font * 0.8, va="top", wrap=True)

    with PdfPages(file_name) as pdf:
        pdf.savefig(fig)
    plt.close(fig)
    return map_cm


# ----------------------------------------------------------------------


def parse_pair(text, what, separator=","):
    try:
        a, b = (float(part) for part in text.lower().split(separator))
    except ValueError:
        raise TargetError("%s must be two numbers separated by %r, not %r." % (what, separator, text))
    return a, b


def make_target(args):
    """Does everything; returns a dict describing what was made. Raises TargetError for problems the user can fix."""
    preset = PRESETS[args.preset]
    grid_size = tuple(int(n) for n in parse_pair(args.grid, "--grid", "x"))
    box_cm = parse_pair(args.box_cm, "--box-cm", "x")
    if abs(grid_size[0] / grid_size[1] - box_cm[0] / box_cm[1]) > 0.01:
        raise TargetError("--grid %s and --box-cm %s have different shapes." % (args.grid, args.box_cm))
    scale = args.scale_per_cm if args.scale_per_cm else preset["scale"]
    interval = args.contour_interval if args.contour_interval else preset["interval"]
    fill_range = parse_pair(args.fill_range, "--fill-range") if args.fill_range else preset["fill"]
    sigma1, sigma2 = args.smoothing
    cell_km = args.map_width_km / grid_size[0]

    lesson_note = None
    if args.lesson:
        if args.lesson not in LESSONS:
            raise TargetError("Unknown lesson %r. The lessons are: %s." % (args.lesson, ", ".join(sorted(LESSONS))))
        if args.feature or args.gradient or args.gfs or args.gfs_time:
            raise TargetError("--lesson brings its own pattern; leave out --feature, --gradient, --gfs, and --gfs-time.")
        title, features, lesson_gradient, lesson_note = LESSONS[args.lesson]
        args.feature = list(features)
        args.gradient = "%g,%g" % lesson_gradient
        if args.name == "Challenge":
            args.name = title
    sources = sum(1 for s in (args.feature or args.gradient, args.gfs, args.gfs_time) if s)
    if sources != 1:
        raise TargetError("Give exactly one source: --feature/--gradient for an idealized pattern, --lesson for a ready-made one, --gfs for a file, or --gfs-time to download.")

    latitude = args.latitude
    if args.gfs or args.gfs_time:
        if not args.center:
            raise TargetError("A GFS target needs --center LAT,LON for the middle of the box.")
        center = parse_pair(args.center, "--center")
        if not (-90.0 <= center[0] <= 90.0):
            raise TargetError("--center is LAT,LON, with the latitude between -90 and 90.")
        gfs_file = args.gfs
        if args.gfs_time:
            gfs_file = args.prefix + ".grib2"
            url = download_gfs(args.gfs_time, args.preset, gfs_file)
            print("Downloaded one field from %s to %s" % (url, gfs_file))
        values, lats, lons, description = read_gfs(gfs_file, args.preset)
        x, y = box_coordinates(grid_size, args.map_width_km)
        lat, lon = box_to_latlon(x, y, center[0], center[1])
        field = sample_latlon_grid(values, lats, lons, lat, lon)
        source = "%s, centered %g\N{DEGREE SIGN}%s %g\N{DEGREE SIGN}%s" % (description, abs(center[0]), "N" if center[0] >= 0 else "S", abs(center[1]), "E" if center[1] >= 0 else "W")
        if latitude is None:
            latitude = center[0]
        ref = args.ref_value
    else:
        gradient = parse_pair(args.gradient, "--gradient") if args.gradient else (0.0, 0.0)
        field = idealized_field(args.feature or [], gradient, grid_size, args.map_width_km)
        # An idealized pattern has no true level of its own, so center it on level sand: what is dug out is exactly what gets piled up
        field -= field.mean()
        field += preset["ref"] if args.ref_value is None else args.ref_value
        source = "lesson pattern: " + args.lesson if args.lesson else "idealized pattern"
        ref = args.ref_value
        if latitude is None:
            latitude = 45.0

    height, ref, factor, notes = fit_to_sand(field, args.preset, ref, scale, interval, args.max_dig, args.max_ridge, args.rescale)
    if factor != 1.0:
        source += ", shrunk to %.0f%% strength" % (factor * 100.0)
    dig, ridge = max(0.0, -float(height.min())), max(0.0, float(height.max()))
    smooth, laplacian = calc_fields(height, ref, scale, cell_km, sigma1, sigma2)
    friction_angle = args.friction_angle if args.friction_angle is not None else PRESETS[args.preset]["friction"]
    vorticity = laplacian * vorticity_factor(args.preset, latitude, friction_angle)

    os.makedirs(os.path.dirname(os.path.abspath(args.prefix)), exist_ok=True)
    header = [
        ("name", args.name),
        ("preset", "surface" if args.preset == "surface" else "upper"),
        ("level", "%d" % preset["level"]),
        ("refValue", "%g" % ref),
        ("scalePerCm", "%g" % scale),
        ("contourInterval", "%g" % interval),
        ("mapWidthKm", "%g" % args.map_width_km),
        ("colormap", args.colormap),
        ("fillRange", "%g %g" % fill_range),
        ("orientation", "north"),
        ("source", source),
        ("gridSize", "%d %d" % grid_size),
        ("boxSizeCm", "%g %g" % box_cm),
    ]
    write_target(args.prefix + ".mst", height, header)

    build_note = "Deepest dig %.1f cm below level sand, highest ridge %.1f cm above. Each contour is %.2g cm of sand (%g %s per cm)." % (dig, ridge, interval / scale, scale, preset["units"])
    info = dict(
        name=args.name, preset=args.preset, ref=ref, interval=interval, map_width_km=args.map_width_km, box_cm=box_cm, grid_size=grid_size,
        field=smooth, vorticity=vorticity, colormap=args.colormap, overlay_colormap=args.overlay_colormap, fill_range=fill_range,
        overlay_max=args.overlay_max, border_km=args.border_km, latitude=latitude, friction_angle=friction_angle, source=source, build_note=build_note,
    )
    files = [args.prefix + ".mst"]
    map_cm = None
    if not args.no_pdf:
        for kind in ("contours", "color", "key"):
            map_cm = draw_map("%s-%s.pdf" % (args.prefix, kind), kind, info, args.large_print, args.paper)
            files.append("%s-%s.pdf" % (args.prefix, kind))

    if lesson_note:
        notes = [lesson_note] + notes
    return dict(files=files, ref=ref, dig=dig, ridge=ridge, factor=factor, notes=notes, mean_cm=float(height.mean()), height=height, field=smooth, vorticity=vorticity, map_cm=map_cm, latitude=latitude, source=source)


def build_parser():
    parser = argparse.ArgumentParser(description="Makes a Met Sandbox challenge target file and printable maps.", epilog="See the top of this file for examples and the feature syntax.")
    parser.add_argument("prefix", nargs="?", help="output path without extension, for example targets/cutoff; with --lesson all, each lesson's name is added to it")
    parser.add_argument("--lesson", help="a ready-made lesson pattern by name, 'all' for every one, or 'list' to see them")
    parser.add_argument("--name", default="Challenge", help="title shown on the map and in the sandbox")
    parser.add_argument("--preset", choices=("upper", "upper500", "surface"), default="upper", help="upper level: 300 hPa height (default); upper500: 500 hPa height; surface: sea-level pressure")
    parser.add_argument("--feature", action="append", help="idealized feature; may be repeated")
    parser.add_argument("--gradient", help="idealized background slope as EAST,NORTH in field units per 1000 km")
    parser.add_argument("--gfs", help="GFS analysis file (GRIB2, or NetCDF ending in .nc)")
    parser.add_argument("--gfs-time", help="download the analysis for this time, as 2026-01-15T12, from the public AWS archive")
    parser.add_argument("--center", help="LAT,LON of the box center for a GFS target; west longitudes are negative")
    parser.add_argument("--ref-value", type=float, help="field value at level sand; default: the target's average rounded to a contour")
    parser.add_argument("--scale-per-cm", type=float, help="field units per cm of sand; default: the preset's")
    parser.add_argument("--contour-interval", type=float, help="default: the preset's")
    parser.add_argument("--map-width-km", type=float, default=3000.0, help="map distance along the box's long side (default 3000)")
    parser.add_argument("--box-cm", default="100x75", help="inside size of the sandbox (default 100x75)")
    parser.add_argument("--grid", default="160x120", help="grid size (default 160x120)")
    parser.add_argument("--max-dig", type=float, default=10.0, help="deepest the sand can be dug below level, in cm (default 10, the floor of the box this was developed on)")
    parser.add_argument("--max-ridge", type=float, default=12.0, help="highest practical ridge above level, in cm (default 12; a pile of 16 cm was the most that box could hold)")
    parser.add_argument("--rescale", action="store_true", help="shrink a pattern that does not fit instead of stopping")
    parser.add_argument("--colormap", default="viridis", help="fill colormap name, as in etc/Met/Colormaps (default viridis)")
    parser.add_argument("--fill-range", help="LOW,HIGH field values at the ends of the fill colormap; default: the preset's")
    parser.add_argument("--overlay-colormap", default="balance", help="colormap for the answer key (default balance)")
    parser.add_argument("--overlay-max", type=float, default=20.0, help="vorticity at the ends of the answer key's colormap, in 1e-5/s (default 20)")
    parser.add_argument("--border-km", type=float, default=150.0, help="width of the band along the walls that the sandbox masks and leaves out of the score (default 150)")
    parser.add_argument("--latitude", type=float, help="latitude for the answer key's vorticity; default 45, or the box center for GFS")
    parser.add_argument("--friction-angle", type=float, help="cross-contour angle for the answer key's vorticity; default: the sandbox's for the preset (0 upper air, 30 surface)")
    parser.add_argument("--smoothing", type=float, nargs=2, default=(150.0, 300.0), metavar=("CONTOURS", "VORTICITY"), help="the sandbox's smoothing widths in km (default 150 300)")
    parser.add_argument("--large-print", action="store_true", help="larger text and heavier lines")
    parser.add_argument("--paper", choices=("letter", "a4"), default="letter")
    parser.add_argument("--no-pdf", action="store_true", help="write only the target file")
    return parser


def main(argv=None):
    args = build_parser().parse_args(argv)
    if args.lesson == "list":
        for name in sorted(LESSONS):
            print("%-22s %s. %s" % (name, LESSONS[name][0], LESSONS[name][3]))
        return 0
    if not args.prefix:
        print("make_target: give an output path, for example targets/cutoff.", file=sys.stderr)
        return 2
    if args.lesson == "all":
        # One target and set of maps per lesson, named after it
        import copy

        status = 0
        for name in sorted(LESSONS):
            one = copy.copy(args)
            one.lesson = name
            one.prefix = "%s-%s" % (args.prefix, name)
            status = max(status, run_one(one))
        return status
    return run_one(args)


def run_one(args):
    try:
        result = make_target(args)
    except TargetError as err:
        print("make_target: %s" % err, file=sys.stderr)
        return 1
    units = PRESETS[args.preset]["units"]
    print("Target: %s (%s)" % (args.name, result["source"]))
    print("Level sand stands for %g %s." % (result["ref"], units))
    print("Deepest dig: %.1f cm below level sand. Highest ridge: %.1f cm above." % (result["dig"], result["ridge"]))
    print("Average sand height: %+.2f cm (0 means no sand needs adding or removing)." % result["mean_cm"])
    for note in result["notes"]:
        print(note)
    if result["map_cm"]:
        print("Maps print %.1f cm by %.1f cm." % result["map_cm"])
    print("Wrote: " + ", ".join(result["files"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
