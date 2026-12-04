#!/bin/bash
# Runs the stock projector calibration full-screen on the projector.
#
#   scripts/calibrate-projector.sh [output name]
#
# The output name is what xrandr calls the projector, for example
# HDMI-0; without one, the first output that is not the primary display
# is used. Keys, with the calibration window in front:
#   1   capture a tie point (disc under the crosshairs, hands away)
#   2   re-capture the empty sand (after the sand has changed)
# Close the window, or press Esc, when done. The result is written to
# etc/ProjectorMatrix.dat. The steps are in docs/met/CALIBRATION.md.
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

cd "$(dirname "$0")/.." || exit 1
. scripts/projector-config.sh
run=${XDG_RUNTIME_DIR:-/tmp}/met-sandbox
mkdir -p "$run"
tools='		section Tools
			section DefaultTools
				section CalibrationTool
					toolClass CaptureTool
					bindings ((Mouse, 1, 2))
				endsection
			endsection
		endsection'
projector_config "$1" "$run/CalibrateProjector.cfg" "$tools" || exit 1
echo "Calibrating on $PROJECTOR_OUTPUT at $PROJECTOR_WIDTH x $PROJECTOR_HEIGHT."
exec ./bin/CalibrateProjector -s "$PROJECTOR_WIDTH" "$PROJECTOR_HEIGHT" -mergeConfig "$run/CalibrateProjector.cfg"
