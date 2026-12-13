#!/bin/bash
# Starts the whole sandbox for unattended use: the sandbox full-screen on
# the projector, and the keypad daemon if a keypad is set up, and the macro pad daemon. Each is
# started again if it stops, so a crash or an unplugged Kinect recovers
# without a keyboard. Used by scripts/start-at-login.sh; can also be run
# by hand. Stop it with Ctrl+C, or by logging out.
#
# The sandbox's options come from ~/.config/met-sandbox/start-options
# (one line, default "-met -uhm"; use "-uhm" to start in topography mode).
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

here="$(cd "$(dirname "$0")/.." && pwd)"
config="$HOME/.config/met-sandbox"
log="${XDG_RUNTIME_DIR:-/tmp}/met-sandbox"
mkdir -p "$config" "$log"
options="-met -uhm"
[ -f "$config/start-options" ] && options="$(head -1 "$config/start-options")"

keep_running() {
	# keep_running <log name> <command...>: restarts the command whenever it stops
	local name=$1
	shift
	while true; do
		echo "$(date '+%F %T') starting: $*" >> "$log/$name.log"
		"$@" >> "$log/$name.log" 2>&1
		sleep 3
	done
}

trap 'kill 0' EXIT
keymap="$config/keymap.txt"
[ -f "$keymap" ] || keymap="$here/tools/keypad/keymap.txt"
if ! grep -q '^device 0000:0000' "$keymap"; then
	keep_running keypad python3 "$here/tools/keypad/met_keypad.py" --keymap "$keymap" &
fi
# The macro pad daemon waits by itself until a pad is plugged in
keep_running pad python3 "$here/tools/macropad/met_pad.py" &
# shellcheck disable=SC2086
keep_running sandbox "$here/scripts/run-met-sandbox.sh" --projector $options
