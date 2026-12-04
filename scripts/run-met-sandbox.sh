#!/bin/bash
# Starts the Met Sandbox with its control pipe and status file in place,
# where the keypad daemon and the control panel expect them.
#
# Usage: run-met-sandbox.sh [--projector[=OUTPUT]] [SARndbox options...]
# Examples:
#   run-met-sandbox.sh --projector -met -uhm     the real box: full-screen on the
#                                                projector, using its calibration
#   run-met-sandbox.sh -met -uhm                 the real box, in a window
#   run-met-sandbox.sh -met -synth "low:0,0,6,25" -fpv Met/SyntheticProjectorMatrix.dat
#                                                no camera or sand needed

set -e
here="$(cd "$(dirname "$0")/.." && pwd)"
run="${XDG_RUNTIME_DIR:-/tmp}/met-sandbox"
mkdir -p "$run"
[ -p "$run/control" ] || { rm -f "$run/control"; mkfifo "$run/control"; }

# Keep the pipe open for writing, so the sandbox never sees it close when
# a front end exits, and tell the sandbox where to write its status
exec 9<>"$run/control"
echo "statusFile $run/status" >&9

cd "$here"
# Without Vrui's gamma correction, so the stock colors and water look as
# they always have
cat > "$run/Window.cfg" <<FRAGMENT
section Vrui
	section Desktop
		useGammaCorrection false
	endsection
endsection
FRAGMENT
extra=(-mergeConfig "$run/Window.cfg")
case "$1" in
	--projector|--projector=*)
		# Full-screen on the projector, with the view fixed to its calibration
		. scripts/projector-config.sh
		name=""
		[ "$1" != "--projector" ] && name="${1#--projector=}"
		shift
		projector_config "$name" "$run/SARndbox.cfg" "		section MouseAdapter
			mouseIdleTimeout 5.0
		endsection"
		if [ ! -f etc/ProjectorMatrix.dat ]; then
			echo "No projector calibration yet: run scripts/calibrate-projector.sh first." >&2
			exit 1
		fi
		extra=(-fpv -mergeConfig "$run/SARndbox.cfg")
		;;
esac
exec ./bin/SARndbox -cp "$run/control" "${extra[@]}" "$@"
