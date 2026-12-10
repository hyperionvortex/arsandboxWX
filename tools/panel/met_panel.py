#!/usr/bin/env python3
# Met Sandbox control panel.
# Copyright (c) 2026 Met Sandbox contributors
#
# This file is part of the Met Sandbox, a fork of the Augmented Reality
# Sandbox (SARndbox) by Oliver Kreylos, and is distributed under the terms
# of the GNU General Public License, version 2 or (at your option) any
# later version. It comes WITHOUT ANY WARRANTY. See COPYING.
"""Instructor setup panel for the Met Sandbox. It runs as its own program:
it only sends text commands to the sandbox's control pipe and reads the
sandbox's status file, so closing or crashing it never stops the sandbox.

Every shortcut is a single key press."""

import argparse
import errno
import os
import sys

import gi

gi.require_version("Gtk", "3.0")
from gi.repository import GLib, Gtk  # noqa: E402

# (status key, command, label, shortcut key or None)
LAYERS = [
    ("fill", "fill", "Color fill", "f"),
    ("contours", "contours", "Contours", "c"),
    ("barbs", "barbs", "Wind barbs", "b"),
    ("markers", "markers", "H and L markers", "h"),
    ("vorticity", "vorticity", "Vorticity", "v"),
    ("convergence", "convergence", "Convergence", "n"),
    ("vorticityAdvection", "vorticityAdvection", "Vorticity advection", "u"),
    ("legend", "legend", "Legend", "g"),
    ("frameTime", "frameTime", "Frame time readout", "t"),
]

# Single-key shortcuts that are not layer switches: key -> (command, description)
SHORTCUTS = {
    "m": ("mode toggle", "Topography / Meteorology"),
    "p": ("preset toggle", "Upper air / Surface"),
    "o": ("coriolis toggle", "Coriolis on / off"),
    "e": ("hemisphere", "Other hemisphere"),
    "r": ("friction toggle", "Friction on / off"),
    "k": ("colors next", "Next colormap (either mode)"),
    "a": ("balance toggle", "Geostrophic / Gradient wind"),
    "y": ("windSymbols toggle", "Wind as barbs / arrows"),
    "l": ("labels next", "Contour labels: off / small / large"),
    "j": ("advection toggle", "Temperature advection shading"),
    "w": ("shading toggle", "Shade height / wind speed"),
    "i": ("metContourInterval next", "Next contour interval"),
    "z": ("pause", "Freeze / release sand reading"),
    "q": ("probe toggle", "Point readout on / off"),
    "0": ("reset", "Reset to the profile's defaults"),
    "s": ("challenge score", "Challenge: score the sand"),
    "d": ("challenge reveal toggle", "Challenge: show or hide the target's contours"),
    "x": ("challenge difference next", "Challenge: next difference map"),
}


class Panel(Gtk.Window):
    def __init__(self, pipe_path, status_path, target_dir):
        super().__init__(title="Met Sandbox control panel")
        self.target_dir = target_dir
        self.pipe_path = pipe_path
        self.status_path = status_path
        self.pipe_fd = None
        self.status = {}
        self.updating = False  # True while widgets are being set from the status file
        self.mode_frames = []  # (frame, mode it belongs to or None for both)
        self.set_border_width(8)
        self.connect("key-press-event", self.on_key)

        outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self.add(outer)
        self.connection = Gtk.Label(xalign=0)
        outer.pack_start(self.connection, False, False, 0)
        columns = Gtk.Box(spacing=12)
        outer.pack_start(columns, True, True, 0)
        left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        right = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        columns.pack_start(left, True, True, 0)
        columns.pack_start(right, True, True, 0)

        # Mode
        box = self.group(left, "Mode")
        self.mode = self.radio_row(box, [("topo", "Topography"), ("met", "Meteorology")], lambda v: "mode " + v)
        self.preset = self.radio_row(box, [("upper", "Upper level (300 hPa)"), ("850", "Lower level (850 hPa)"), ("surface", "Surface")], lambda v: "preset " + v)

        # Layers
        box = self.group(left, "Layers")
        self.layer_checks = {}
        for key, command, label, shortcut in LAYERS:
            check = Gtk.CheckButton(label="%s   [%s]" % (label, shortcut.upper()))
            check.connect("toggled", self.on_switch, command)
            box.pack_start(check, False, False, 0)
            self.layer_checks[key] = check
        box.pack_start(Gtk.Label(label="Contour labels   [L]", xalign=0), False, False, 0)
        self.label_size = self.radio_row(box, [("off", "Off"), ("small", "Small"), ("large", "Large")], lambda v: "labels " + v)

        # Dynamics
        box = self.group(right, "Dynamics")
        self.coriolis = Gtk.CheckButton(label="Coriolis   [O]")
        self.coriolis.connect("toggled", self.on_switch, "coriolis")
        box.pack_start(self.coriolis, False, False, 0)
        self.latitude = self.spin_row(box, "Latitude (negative is south)", -90, 90, 5, lambda v: "latitude %g" % v)
        button = Gtk.Button(label="Other hemisphere   [E]")
        button.connect("clicked", lambda b: self.send("hemisphere"))
        box.pack_start(button, False, False, 0)
        box.pack_start(Gtk.Label(label="Wind balance   [A]", xalign=0), False, False, 0)
        self.balance = self.radio_row(box, [("geostrophic", "Geostrophic"), ("gradient", "Gradient wind")], lambda v: "balance " + v)
        self.friction = Gtk.CheckButton(label="Friction   [R]")
        self.friction.connect("toggled", self.on_switch, "friction")
        box.pack_start(self.friction, False, False, 0)
        self.friction_angle = self.spin_row(box, "Cross-isobar angle (degrees)", 0, 85, 5, lambda v: "frictionAngle %g" % v)
        self.cross_angle = Gtk.Label(xalign=0)
        box.pack_start(self.cross_angle, False, False, 0)
        self.barb_spacing = self.spin_row(box, "Barb or arrow spacing (km)", 50, 1000, 50, lambda v: "barbSpacing %g" % v)
        box.pack_start(Gtk.Label(label="Wind drawn as   [Y]", xalign=0), False, False, 0)
        self.wind_symbols = self.radio_row(box, [("barbs", "Barbs"), ("arrows", "Arrows")], lambda v: "windSymbols " + v)

        # Display
        box = self.group(right, "Display")
        self.contour_interval = self.spin_row(box, "Contour interval", 0.5, 240, 1, lambda v: "metContourInterval %g" % v)
        self.scale = self.spin_row(box, "Vertical scale: 1 cm of sand is", 0.5, 150, 0.2, lambda v: "scalePerCm %g" % v)
        self.scale_note = Gtk.Label(xalign=0)
        box.pack_start(self.scale_note, False, False, 0)
        self.fill_min = self.spin_row(box, "Colormap value range: low end", 0, 10000, 1, None)
        self.fill_max = self.spin_row(box, "Colormap value range: high end", 0, 10000, 1, None)
        button = Gtk.Button(label="Apply value range")
        button.connect("clicked", lambda b: self.send("fillRange %g %g" % (self.fill_min.get_value(), self.fill_max.get_value())))
        box.pack_start(button, False, False, 0)
        self.colormap = Gtk.Label(xalign=0)
        box.pack_start(self.colormap, False, False, 0)
        button = Gtk.Button(label="Next colormap   [K]")
        button.connect("clicked", lambda b: self.send("colors next"))
        box.pack_start(Gtk.Label(label="Color fill shows   [W]", xalign=0), False, False, 0)
        self.shading = self.radio_row(box, [("height", "Height or pressure"), ("speed", "Wind speed")], lambda v: "shading " + v)
        box.pack_start(button, False, False, 0)

        self.convergence_colors = Gtk.Label(xalign=0)
        box.pack_start(self.convergence_colors, False, False, 0)
        button = Gtk.Button(label="Next convergence colors")
        button.connect("clicked", lambda b: self.send("convergenceColors next"))
        box.pack_start(button, False, False, 0)

        # Point readout
        box = self.group(right, "Point readout")
        self.probe = Gtk.CheckButton(label="Show the height, wind and vorticity at one point   [Q]")
        self.probe.connect("toggled", self.on_switch, "probe")
        box.pack_start(self.probe, False, False, 0)
        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        for label, direction in (("West", "left"), ("East", "right"), ("North", "up"), ("South", "down")):
            button = Gtk.Button(label=label)
            button.connect("clicked", lambda b, d=direction: self.send("probe " + d))
            row.pack_start(button, True, True, 0)
        self.probe_readout = Gtk.Label(xalign=0)
        box.pack_start(self.probe_readout, False, False, 0)

        # Smoothing
        box = self.group(right, "Smoothing (km)")
        self.sigma1 = self.spin_row(box, "Contours and wind", 0, 1000, 25, None)
        self.sigma2 = self.spin_row(box, "Vorticity and convergence", 0, 1000, 25, None)
        button = Gtk.Button(label="Apply smoothing")
        button.connect("clicked", lambda b: self.send("smoothing %g %g" % (self.sigma1.get_value(), self.sigma2.get_value())))
        box.pack_start(button, False, False, 0)

        # Temperature advection exercise
        box = self.group(right, "Temperature advection")
        button = Gtk.Button(label="Set up the exercise (850 hPa, isotherms, advection)")
        button.connect("clicked", lambda b: self.send("advectionExercise"))
        box.pack_start(button, False, False, 0)
        box.pack_start(Gtk.Label(label="Fixed temperature field, drawn as dashed isotherms", xalign=0), False, False, 0)
        self.temperature = self.radio_row(box, [("off", "None"), ("gradient", "North-south gradient"), ("front", "Front")], lambda v: "temperature " + v)
        self.advection = Gtk.CheckButton(label="Shade temperature advection   [J]")
        self.advection.connect("toggled", self.on_switch, "advection")
        box.pack_start(self.advection, False, False, 0)

        # Challenge
        box = self.group(right, "Challenge")
        self.target = Gtk.Label(xalign=0)
        box.pack_start(self.target, False, False, 0)
        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        for label, action in (("Load target...", self.on_load_target), ("Start", lambda b: self.send("challenge start")), ("Clear", lambda b: self.send("challenge clear"))):
            button = Gtk.Button(label=label)
            button.connect("clicked", action)
            row.pack_start(button, True, True, 0)
        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        for label, command in (("Score   [S]", "challenge score"), ("Hide score", "challenge score off")):
            button = Gtk.Button(label=label)
            button.connect("clicked", lambda b, c=command: self.send(c))
            row.pack_start(button, True, True, 0)
        self.target_contours = Gtk.CheckButton(label="Show the target's contours, dashed (hint and reveal)   [D]")
        self.target_contours.connect("toggled", self.on_switch, "challenge reveal")
        box.pack_start(self.target_contours, False, False, 0)
        self.difference = self.radio_row(box, (("off", "No difference map"), ("height", "Height"), ("vorticity", "Vorticity   [X]")), lambda v: "challenge difference " + v)
        self.simple_score = Gtk.CheckButton(label="Simple score: a rating from 1 to 5")
        self.simple_score.connect("toggled", lambda c: None if self.updating else self.send("challenge style " + ("simple" if c.get_active() else "full")))
        box.pack_start(self.simple_score, False, False, 0)
        self.score = Gtk.Label(xalign=0)
        self.score.set_line_wrap(True)
        box.pack_start(self.score, False, False, 0)

        # Topography
        box = self.group(left, "Topography mode")
        self.topo_contours = Gtk.CheckButton(label="Contour lines")
        self.topo_contours.set_active(True)
        self.topo_contours.connect("toggled", lambda c: self.send("useContourLines " + ("on" if c.get_active() else "off")))
        box.pack_start(self.topo_contours, False, False, 0)
        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        for label, command in (("Hold to rain", "rain"), ("Hold to drain", "drain")):
            # Rain and draining last as long as the button is held down
            button = Gtk.Button(label=label)
            button.connect("pressed", lambda b, c=command: self.send(c + " on"))
            button.connect("released", lambda b, c=command: self.send(c + " off"))
            row.pack_start(button, True, True, 0)
        row = Gtk.Box(spacing=6)
        box.pack_start(row, False, False, 0)
        for label, command in (("Rain for 10 s", "rain 10"), ("Drain for 30 s", "drain 30")):
            button = Gtk.Button(label=label)
            button.connect("clicked", lambda b, c=command: self.send(c))
            row.pack_start(button, True, True, 0)
        self.water = Gtk.Label(xalign=0)
        box.pack_start(self.water, False, False, 0)
        self.sea_level = self.spin_row(box, "Sea level (cm from level sand)", -30, 30, 0.5, lambda v: "seaLevel %g" % v)
        row = Gtk.Box(spacing=8)
        box.pack_start(row, False, False, 0)
        row.pack_start(Gtk.Label(label="Elevation colors", xalign=0), False, False, 0)
        self.topo_colors = colors = Gtk.ComboBoxText()
        for name, label in (("HeightColorMap.cpt", "Stock (sea and land)"), ("Met/TopoColormaps/land-plasma.cpt", "Land only: plasma"), ("Met/TopoColormaps/land-terrain.cpt", "Land only: terrain"), ("Met/TopoColormaps/land-viridis.cpt", "Land only: viridis"), ("Met/TopoColormaps/topo.cpt", "Ocean chart (sea and land)")):
            colors.append(name, label)
        colors.connect("changed", lambda c: None if self.updating or c.get_active_id() is None else self.send("colors " + c.get_active_id()))
        button = Gtk.Button(label="Next elevation colors   [K]")
        button.connect("clicked", lambda b: self.send("colors next"))
        box.pack_start(button, False, False, 0)
        row.pack_start(colors, True, True, 0)
        row = Gtk.Box(spacing=8)
        box.pack_start(row, False, False, 0)
        row.pack_start(Gtk.Label(label="Liquid", xalign=0), False, False, 0)
        self.water_color = Gtk.ComboBoxText()
        for name, label in (("ocean", "Ocean"), ("blue", "Blue"), ("lava", "Lava"), ("toxic", "Toxic"), ("stock", "Stock water")):
            self.water_color.append(name, label)
        self.water_color.connect("changed", lambda c: None if self.updating or c.get_active_id() is None else self.send("waterColor " + c.get_active_id()))
        row.pack_start(self.water_color, True, True, 0)
        self.spin_row(box, "Contour spacing (cm)", 0.1, 10, 0.25, lambda v: "contourLineSpacing %g" % v, 0.75)
        self.spin_row(box, "Rain strength (cm/s)", 0, 5, 0.05, lambda v: "rainStrength %g" % v, 0.25)
        self.spin_row(box, "Water speed", 0, 5, 0.1, lambda v: "waterSpeed %g" % v, 1.0)
        self.spin_row(box, "Evaporation rate (cm/s)", 0, 1, 0.01, lambda v: "evaporationRate %g" % v, 0.0)

        # System
        box = self.group(left, "System")
        button = Gtk.Button(label="Freeze / release sand reading   [Z]")
        button.connect("clicked", lambda b: self.send("pause"))
        box.pack_start(button, False, False, 0)
        button = Gtk.Button(label="Reset to defaults   [0]")
        button.connect("clicked", lambda b: self.send("reset"))
        box.pack_start(button, False, False, 0)
        button = Gtk.Button(label="Save current settings as default")
        button.connect("clicked", lambda b: self.send("saveDefaults"))
        box.pack_start(button, False, False, 0)
        button = Gtk.Button(label="Restore original defaults")
        button.connect("clicked", self.on_restore_defaults)
        box.pack_start(button, False, False, 0)
        self.defaults = Gtk.Label(xalign=0)
        self.defaults.set_line_wrap(True)
        box.pack_start(self.defaults, False, False, 0)
        button = Gtk.Button(label="Save screenshot to home folder")
        button.connect("clicked", self.on_screenshot)
        box.pack_start(button, False, False, 0)
        self.frame_time = Gtk.Label(xalign=0)
        box.pack_start(self.frame_time, False, False, 0)

        shortcuts = ", ".join("%s: %s" % (key.upper(), text) for key, (_, text) in sorted(SHORTCUTS.items()))
        label = Gtk.Label(label="Shortcuts (single keys, with this window in front): " + shortcuts, xalign=0)
        label.set_line_wrap(True)
        label.set_max_width_chars(90)
        outer.pack_start(label, False, False, 0)

        GLib.timeout_add(500, self.refresh)
        self.refresh()

    # Widget helpers

    def group(self, parent, title):
        frame = Gtk.Frame(label=title)
        # Sections that belong to one mode are shown only in that mode
        mode = {"Topography mode": "topo", "Mode": None, "System": None}.get(title, "met")
        self.mode_frames.append((frame, mode))
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
        box.set_border_width(6)
        frame.add(box)
        parent.pack_start(frame, False, False, 0)
        return box

    def radio_row(self, parent, choices, command):
        row = Gtk.Box(spacing=8)
        parent.pack_start(row, False, False, 0)
        buttons = {}
        first = None
        for value, label in choices:
            button = Gtk.RadioButton.new_with_label_from_widget(first, label)
            first = first or button
            button.connect("toggled", self.on_radio, command, value)
            row.pack_start(button, False, False, 0)
            buttons[value] = button
        return buttons

    def spin_row(self, parent, label, low, high, step, command, initial=None):
        row = Gtk.Box(spacing=8)
        parent.pack_start(row, False, False, 0)
        row.pack_start(Gtk.Label(label=label, xalign=0), True, True, 0)
        spin = Gtk.SpinButton.new_with_range(low, high, step)
        spin.set_digits(2 if step < 1 else 0)
        if initial is not None:
            spin.set_value(initial)
        if command is not None:
            spin.connect("value-changed", self.on_spin, command)
        row.pack_start(spin, False, False, 0)
        return spin

    # Sending commands

    def send(self, command):
        data = (command + "\n").encode()
        for attempt in range(2):
            if self.pipe_fd is None:
                try:
                    self.pipe_fd = os.open(self.pipe_path, os.O_WRONLY | os.O_NONBLOCK)
                except OSError:
                    return False
            try:
                os.write(self.pipe_fd, data)
                return True
            except OSError as err:
                if err.errno not in (errno.EPIPE, errno.EAGAIN):
                    raise
                os.close(self.pipe_fd)
                self.pipe_fd = None
        return False

    def on_switch(self, check, command):
        if not self.updating:
            self.send("%s %s" % (command, "on" if check.get_active() else "off"))

    def on_radio(self, button, command, value):
        if not self.updating and button.get_active():
            self.send(command(value))

    def on_spin(self, spin, command):
        if not self.updating:
            self.send(command(spin.get_value()))

    def on_screenshot(self, button):
        name = GLib.DateTime.new_now_local().format("met-sandbox-%Y%m%d-%H%M%S.png")
        self.send("screenshot " + os.path.join(os.path.expanduser("~"), name))

    def on_load_target(self, button):
        dialog = Gtk.FileChooserDialog(title="Load a challenge target", parent=self, action=Gtk.FileChooserAction.OPEN)
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        targets = Gtk.FileFilter()
        targets.set_name("Met Sandbox targets (*.mst)")
        targets.add_pattern("*.mst")
        dialog.add_filter(targets)
        if os.path.isdir(self.target_dir):
            dialog.set_current_folder(self.target_dir)
        name = dialog.get_filename() if dialog.run() == Gtk.ResponseType.OK else None
        dialog.destroy()
        if name is None:
            return
        if any(c.isspace() for c in name):
            # Commands are split at spaces, so such a path cannot be sent
            self.score.set_text("Cannot load %s: the path contains a space. Rename the file or folder." % name)
            return
        self.target_dir = os.path.dirname(name)
        self.send("challenge load " + name)

    def on_restore_defaults(self, button):
        dialog = Gtk.MessageDialog(transient_for=self, modal=True, message_type=Gtk.MessageType.QUESTION, buttons=Gtk.ButtonsType.OK_CANCEL, text="Restore the original defaults?")
        dialog.format_secondary_text("The settings saved as defaults will be forgotten, and the sandbox will go back to the ones in SARndbox.cfg.")
        answer = dialog.run()
        dialog.destroy()
        if answer == Gtk.ResponseType.OK:
            self.send("restoreDefaults")

    def on_key(self, window, event):
        # Leave typing in number boxes alone
        if isinstance(self.get_focus(), Gtk.SpinButton):
            return False
        key = chr(event.keyval).lower() if 32 <= event.keyval < 127 else ""
        if key in SHORTCUTS:
            self.send(SHORTCUTS[key][0])
            return True
        for _, command, _, shortcut in LAYERS:
            if key == shortcut:
                self.send(command + " toggle")
                return True
        return False

    # Reading state back

    def refresh(self):
        try:
            with open(self.status_path, encoding="utf-8") as f:
                status = dict(line.rstrip("\n").split(" ", 1) for line in f if " " in line)
            age = GLib.get_real_time() / 1e6 - os.path.getmtime(self.status_path)
        except OSError:
            status, age = {}, None
        if not status:
            self.connection.set_markup("<b>Sandbox not found.</b> Start it with scripts/run-met-sandbox.sh; the panel will connect by itself.")
            return True
        self.connection.set_text("Connected to the sandbox. Last change %.0f s ago." % age)
        self.status = status
        self.updating = True
        try:
            on = lambda key: status.get(key) == "on"  # noqa: E731
            if status.get("mode") in self.mode:
                self.mode[status["mode"]].set_active(True)
            if status.get("preset") in self.preset:
                self.preset[status["preset"]].set_active(True)
            for key, check in self.layer_checks.items():
                check.set_active(on(key))
            for frame, mode in self.mode_frames:
                frame.set_visible(mode is None or mode == status.get("mode"))
            if status.get("temperature") in self.temperature:
                self.temperature[status["temperature"]].set_active(True)
            self.advection.set_active(on("advection"))
            if status.get("labelSize") in self.label_size:
                self.label_size[status["labelSize"]].set_active(True)
            if status.get("windSymbols") in self.wind_symbols:
                self.wind_symbols[status["windSymbols"]].set_active(True)
            self.preset["upper"].set_label("Upper level (%s hPa)" % status.get("upperLevel", "300"))
            if status.get("balance") in self.balance:
                self.balance[status["balance"]].set_active(True)
            if status.get("shading") in self.shading:
                self.shading[status["shading"]].set_active(True)
            if "topoColormap" in status:
                self.topo_colors.set_active_id(status["topoColormap"])
            self.friction.set_label("Friction   [R]" if status.get("frictionApplies", "yes") == "yes" else "Friction   [R]   (no effect aloft)")
            self.coriolis.set_active(on("coriolis"))
            self.friction.set_active(on("friction"))
            focus = self.get_focus()
            for spin, key, index in (
                (self.latitude, "latitude", 0),
                (self.friction_angle, "frictionAngle", 0),
                (self.barb_spacing, "barbSpacing", 0),
                (self.contour_interval, "contourInterval", 0),
                (self.scale, "scalePerCm", 0),
                (self.fill_min, "fillRange", 0),
                (self.fill_max, "fillRange", 1),
                (self.sigma1, "smoothing", 0),
                (self.sigma2, "smoothing", 1),
                (self.sea_level, "seaLevel", 0),
            ):
                # Never overwrite a box the instructor is typing in
                if spin is not focus and key in status:
                    spin.set_value(float(status[key].split()[index]))
            self.cross_angle.set_text("Wind crosses contours at %.0f degrees" % float(status.get("crossAngle", "0")))
            self.colormap.set_text("Colormap: %s   Units: %s" % (status.get("colormap", "?"), status.get("units", "?")))
            step = {"upper": 4.0, "850": 1.0, "surface": 0.2}.get(status.get("preset"), 1.0)
            self.scale.set_increments(step, step * 3)
            self.convergence_colors.set_text("Convergence colors: %s" % status.get("convergenceColormap", "?"))
            self.scale_note.set_text("   %s. Smaller is gentler wind. Fixed while a challenge target is loaded." % status.get("units", ""))
            if "waterColor" in status:
                self.water_color.set_active_id(status["waterColor"])
            if status.get("water") == "off":
                self.water.set_text("Water simulation is off")
            else:
                self.water.set_text("Raining" if on("rain") else ("Draining" if on("drain") else ""))
            saved = "Reset returns to your saved defaults." if status.get("savedDefaults") == "yes" else "Reset returns to the original defaults."
            self.defaults.set_text("\n".join(line for line in (status.get("defaultsMessage", ""), saved) if line))
            self.target.set_text("Target: %s" % status.get("target", "none"))
            self.target_contours.set_active(on("targetContours"))
            self.simple_score.set_active(status.get("scoreStyle") == "simple")
            self.probe.set_active(on("probe"))
            if on("probe") and "probeValue" in status:
                wind = status.get("probeWind", "").split()
                self.probe_readout.set_text("%s %s,  %s,  vorticity %s x1e-5/s" % (status["probeValue"], status.get("units", ""), "wind from %s at %s kt" % (wind[0].zfill(3), wind[1]) if len(wind) == 2 else "no balanced wind", status.get("probeVorticity", "?")))
            else:
                self.probe_readout.set_text("")
            if status.get("difference") in self.difference:
                self.difference[status["difference"]].set_active(True)
            lines = [status.get("challengeMessage", "")]
            if "scoreRating" in status and status.get("scoreStyle") == "simple":
                lines.append("Rating: %s of 5" % status["scoreRating"])
            if "scoreHeightRmse" in status:
                cm = float(status.get("scoreCmPerUnit", "0") or 0)
                bias = float(status["scoreHeightBias"]) * cm
                lines.append("Height: %s, off by %.1f cm after removing that, shape match %.2f" % ("level on average" if round(abs(bias), 1) == 0 else "%.1f cm too %s on average" % (abs(bias), "high" if bias > 0 else "low"), float(status["scoreHeightRmse"]) * cm, float(status["scoreHeightCorrelation"])))
                if "scoreFeature" in status:
                    name = status["scoreFeature"].capitalize()
                    if "scoreAxisAngleError" in status:
                        lines.append("%s axis: %.0f degrees off, %.0f cm away" % (name, float(status["scoreAxisAngleError"]), float(status["scoreFeatureOffsetCm"])))
                    else:
                        lines.append("%s center: %.0f cm away" % ("Low" if name == "Trough" else "High", float(status["scoreFeatureOffsetCm"])))
                if "scoreVorticityRmse" in status:
                    lines.append("Vorticity: off by %.1f x1e-5/s, match %.2f" % (float(status["scoreVorticityRmse"]), float(status["scoreVorticityCorrelation"])))
                else:
                    lines.append("Vorticity: no score (Coriolis is off, or there is nothing to compare)")
            self.score.set_text("\n".join(line for line in lines if line))
            self.frame_time.set_text("Frame time when last changed: %.1f ms" % float(status.get("frameTimeMs", "0")))
        finally:
            self.updating = False
        return True


def main():
    run = os.path.join(os.environ.get("XDG_RUNTIME_DIR", "/tmp"), "met-sandbox")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--pipe", default=os.path.join(run, "control"))
    parser.add_argument("--status", default=os.path.join(run, "status"))
    parser.add_argument("--targets", default=os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "etc", "Met", "Targets"), help="folder the Load target dialog opens in")
    args = parser.parse_args()
    panel = Panel(args.pipe, args.status, args.targets)
    panel.connect("destroy", Gtk.main_quit)
    panel.show_all()
    Gtk.main()
    return 0


if __name__ == "__main__":
    sys.exit(main())
