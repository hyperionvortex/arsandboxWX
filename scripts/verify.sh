#!/bin/bash
# Met Sandbox check: is this machine ready to run the sandbox?
#
#   scripts/verify.sh [--no-render]
#
# Prints one line per check: PASS, FAIL (must be fixed), or NOTE (worth
# knowing, not a fault). Changes nothing, needs no password, and needs no
# network. With --no-render it skips the check that opens a window.
# Exit status is the number of FAILs.
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

here="$(cd "$(dirname "$0")/.." && pwd)"
prefix="$here/deps/prefix"
render=1
[ "$1" = "--no-render" ] && render=0
fails=0

pass() { echo "PASS  $*"; }
fail() { echo "FAIL  $*"; fails=$((fails + 1)); }
note() { echo "NOTE  $*"; }

echo "Met Sandbox check, $(date '+%Y-%m-%d %H:%M')"
echo

# --- System
if [ -r /etc/os-release ]; then
	. /etc/os-release
	case "$ID:$VERSION_ID" in
		linuxmint:22*) pass "System: $PRETTY_NAME" ;;
		*) note "System: $PRETTY_NAME (tested on Linux Mint 22.3 only)" ;;
	esac
fi
case "${XDG_SESSION_TYPE:-unknown}" in
	x11) pass "Session: X11 (${XDG_CURRENT_DESKTOP:-desktop unknown})" ;;
	wayland) fail "Session: Wayland. Log out and pick an X11 session at the login screen" ;;
	*) note "Session type unknown (not run from a desktop session?)" ;;
esac

# --- Graphics driver
if command -v nvidia-smi > /dev/null && nvidia-smi > /dev/null 2>&1; then
	pass "Graphics: NVIDIA driver $(nvidia-smi --query-gpu=driver_version --format=csv,noheader | head -1) on $(nvidia-smi --query-gpu=name --format=csv,noheader | head -1)"
elif lsmod | grep -q '^nouveau'; then
	fail "Graphics: using nouveau. Install NVIDIA's driver with Driver Manager and restart"
else
	fail "Graphics: NVIDIA's driver is not active (nvidia-smi does not run)"
fi

# --- What the installer built
[ -x "$prefix/bin/KinectUtil" ] && pass "Vrui toolkit and Kinect package are built" || fail "Vrui or the Kinect package is not built: run ./install.sh"
if [ -x "$here/bin/SARndbox" ] && [ -x "$here/bin/CalibrateProjector" ]; then
	pass "Sandbox program is built"
else
	fail "Sandbox program is not built: run ./install.sh"
fi
missing=""
for module in evdev gi PIL; do
	python3 -c "import $module" 2> /dev/null || missing="$missing $module"
done
python3 -c "import gi; gi.require_version('Gtk', '3.0'); from gi.repository import Gtk" 2> /dev/null || missing="$missing Gtk3"
[ -z "$missing" ] && pass "Python parts for the control panel and the key daemons" || fail "Python parts missing:$missing (run ./install.sh without --skip-packages)"

# --- System settings
if [ -f /etc/udev/rules.d/69-Kinect.rules ] || grep -qs 'idVendor.*045e' /usr/lib/udev/rules.d/*.rules; then
	pass "Kinect permission rule is installed"
else
	fail "Kinect permission rule is missing: run ./install.sh (without --skip-system)"
fi
if grep -qs '^blacklist gspca_kinect' /etc/modprobe.d/*.conf; then
	if lsmod | grep -q '^gspca_kinect'; then
		fail "The kernel's Kinect webcam driver is blacklisted but still loaded: restart the computer"
	else
		pass "The kernel's Kinect webcam driver is kept out of the way"
	fi
else
	fail "The kernel's Kinect webcam driver is not blacklisted: run ./install.sh (without --skip-system)"
fi
if id -nG | tr ' ' '\n' | grep -qx input; then
	pass "This login is in the input group (keypads and macro pads)"
elif id -nG "$USER" | tr ' ' '\n' | grep -qx input; then
	fail "$USER was added to the input group, but this login does not have it yet: log out and back in"
else
	fail "$USER is not in the input group: run ./install.sh (without --skip-system), then log out and back in"
fi

# --- Kinect
if [ -x "$prefix/bin/KinectUtil" ]; then
	list=$("$prefix/bin/KinectUtil" list 2>&1)
	if echo "$list" | grep -qi 'serial'; then
		pass "Kinect found: $(echo "$list" | grep -i 'serial' | head -1 | sed 's/^ *//')"
		if ls "$prefix"/etc/Vrui-*/Kinect-*/IntrinsicParameters-* > /dev/null 2>&1; then
			pass "Kinect's own calibration has been read from it"
		else
			fail "Kinect's own calibration has not been read yet: run  $prefix/bin/KinectUtil getCalib 0"
		fi
	else
		fail "No Kinect found. Check its power supply first, then the USB plug"
	fi
fi

# --- Calibration made at this box
if [ -f "$here/etc/ProjectorMatrix.dat" ]; then
	pass "Projector calibration exists (etc/ProjectorMatrix.dat, $(date -r "$here/etc/ProjectorMatrix.dat" '+%Y-%m-%d'))"
else
	note "No projector calibration yet: see \"Calibrate\" in INSTALL.md"
fi
if [ -d "$here/.git" ] && git -C "$here" diff --quiet -- etc/BoxLayout.txt 2> /dev/null && ! git -C "$here" ls-files -v etc/BoxLayout.txt | grep -q '^S'; then
	note "etc/BoxLayout.txt is still the example: measure this box (see \"Calibrate\" in INSTALL.md)"
fi

# --- Displays
if command -v xrandr > /dev/null && [ -n "$DISPLAY" ]; then
	outputs=$(xrandr --query | grep -c ' connected')
	if [ "$outputs" -ge 2 ]; then
		pass "Displays: $outputs connected ($(xrandr --query | grep ' connected' | cut -d' ' -f1 | tr '\n' ' '))"
	else
		note "Displays: only $outputs connected; the projector should show up as a second one"
	fi
fi

# --- Keypad
keymap="$HOME/.config/met-sandbox/keymap.txt"
[ -f "$keymap" ] || keymap="$here/tools/keypad/keymap.txt"
ids=$(grep '^device' "$keymap" | awk '{print $2}' | grep -v '^0000:0000$')
if [ -z "$ids" ]; then
	note "No keypad is set up (optional): python3 tools/keypad/setup_keymap.py"
else
	for id in $ids; do
		if python3 "$here/tools/keypad/met_keypad.py" --list-devices 2> /dev/null | grep -qi "^$id"; then
			pass "Keypad $id is plugged in and readable"
		else
			fail "Keypad $id (from $keymap) is not found or not readable"
		fi
	done
fi

# --- Macro pad
pad=$(python3 -c "import sys; sys.path.insert(0, '$here/tools/macropad'); import streamdock; print(' '.join(streamdock.find()))" 2> /dev/null)
if [ -z "$pad" ]; then
	note "No Stream Dock M18 macro pad is plugged in (optional)"
else
	for device in $pad; do
		if [ -r "$device" ] && [ -w "$device" ]; then
			pass "Macro pad at $device can be opened"
		else
			fail "Macro pad at $device cannot be opened: run ./install.sh (without --skip-system), then unplug the pad and plug it back in"
		fi
	done
fi

# --- Does it draw?
if [ $render = 1 ] && [ -x "$here/bin/SARndbox" ] && [ -n "$DISPLAY" ]; then
	work=$(mktemp -d)
	mkfifo "$work/pipe"
	( cd "$here" && exec ./bin/SARndbox -met -uhm -synth "low:-15,0,6,25;high:25,5,4,20" -fpv Met/SyntheticProjectorMatrix.dat -cp "$work/pipe" > "$work/log" 2>&1 ) &
	pid=$!
	exec 9<> "$work/pipe"
	sleep 6
	echo "screenshot $work/shot.png" >&9
	sleep 2
	kill "$pid" 2> /dev/null
	wait "$pid" 2> /dev/null
	exec 9>&-
	if [ -s "$work/shot.png" ]; then
		pass "The sandbox starts and draws a frame (made-up sand, no camera needed)"
	else
		fail "The sandbox did not draw a frame. Its output: $(tail -3 "$work/log" | tr '\n' ' ')"
	fi
	rm -rf "$work"
fi

echo
if [ $fails = 0 ]; then
	echo "All checks passed."
else
	echo "$fails check(s) failed."
fi
exit $fails
