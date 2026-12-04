# Sourced by the launch scripts. Finds the projector output and writes a
# Vrui configuration fragment that opens the application's window
# full-screen on it.
#
#   projector_config <output name or empty> <fragment file> [extra Desktop-section text] [extra Tools-section text]
#
# The fragment also hides Vrui's red "tool kill zone" rectangle, which
# would otherwise be projected onto a corner of the sand.
#
# With an empty name, the first connected output that is not the primary
# one is used. Sets PROJECTOR_OUTPUT, PROJECTOR_WIDTH, PROJECTOR_HEIGHT.
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

projector_config() {
	local wanted=$1 fragment=$2 extra=$3 tools=$4 line
	if [ -n "$wanted" ]; then
		line=$(xrandr --query | grep "^$wanted connected")
	else
		line=$(xrandr --query | grep " connected" | grep -v " primary " | head -1)
	fi
	if [ -z "$line" ]; then
		echo "No projector output found${wanted:+ named $wanted}. Connected outputs:" >&2
		xrandr --query | grep " connected" >&2
		return 1
	fi
	PROJECTOR_OUTPUT=${line%% *}
	local mode
	mode=$(echo "$line" | grep -o '[0-9]\+x[0-9]\+[+-][0-9]\+[+-][0-9]\+' | head -1)
	if [ -z "$mode" ]; then
		echo "Output $PROJECTOR_OUTPUT is connected but switched off. Turn it on in Display settings." >&2
		return 1
	fi
	PROJECTOR_WIDTH=${mode%%x*}
	mode=${mode#*x}
	PROJECTOR_HEIGHT=${mode%%[+-]*}
	cat > "$fragment" <<FRAGMENT
section Vrui
	section Desktop
		inhibitScreenSaver true
		# Vrui's gamma correction makes the stock elevation colors and
		# water pale; the sandbox's shaders are written for plain output
		useGammaCorrection false
		section Window
			windowFullscreen true
			outputName $PROJECTOR_OUTPUT
		endsection
		section Tools
			killZoneRender false
$tools
		endsection
$extra
	endsection
endsection
FRAGMENT
}
