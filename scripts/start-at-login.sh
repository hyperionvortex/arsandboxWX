#!/bin/bash
# Makes the sandbox start by itself when this account logs in, or stops
# it from doing so. Not turned on by the installer.
#
#   scripts/start-at-login.sh on|off|status
#
# For the sandbox to come up after switching the computer on, this
# account must also log in automatically: turn that on in the desktop's
# "Login Window" settings. Works on any desktop that follows the usual
# autostart convention (MATE, Xfce, Cinnamon).
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

here="$(cd "$(dirname "$0")/.." && pwd)"
entry="$HOME/.config/autostart/met-sandbox.desktop"
case "$1" in
	on)
		mkdir -p "$(dirname "$entry")"
		cat > "$entry" <<ENTRY
[Desktop Entry]
Type=Application
Name=Met Sandbox
Comment=Starts the sandbox on the projector
Exec=$here/scripts/start-all.sh
X-GNOME-Autostart-Delay=10
ENTRY
		echo "On: the sandbox will start 10 seconds after $USER logs in."
		echo "Turn off with: $0 off"
		;;
	off)
		rm -f "$entry"
		echo "Off: the sandbox will not start by itself."
		;;
	status)
		[ -f "$entry" ] && echo "on" || echo "off"
		;;
	*)
		sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
		exit 2
		;;
esac
