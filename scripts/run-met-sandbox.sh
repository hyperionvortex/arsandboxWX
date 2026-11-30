#!/bin/bash
# Starts the Met Sandbox with its control pipe and status file in place,
# where the keypad daemon and the control panel expect them.
#
# Usage: run-met-sandbox.sh [SARndbox options...]
# Examples:
#   run-met-sandbox.sh -met -fpv                 the real box, in meteorology mode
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
exec ./bin/SARndbox -cp "$run/control" "$@"
