#!/bin/bash
# Development helper: starts SARndbox, feeds it a script of control pipe
# commands, then stops it. Used to take screenshots without a person at
# the keyboard.
#
#   tools/dev/run-with-commands.sh <command file> [SARndbox options...]
#
# The command file has one control pipe command per line. A line
# "sleep <seconds>" waits instead. The sandbox's output goes to
# <work dir>/run.log, where the work dir is $MET_DEV_DIR or a new
# temporary directory, whose name is printed.
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

if [ $# -lt 1 ]; then
	sed -n '2,12p' "$0"
	exit 2
fi
commands=$1
shift
work=${MET_DEV_DIR:-$(mktemp -d)}
mkdir -p "$work"
cd "$(dirname "$0")/../.." || exit 1
rm -f "$work/pipe"
mkfifo "$work/pipe"
./bin/SARndbox -cp "$work/pipe" "$@" > "$work/run.log" 2>&1 &
pid=$!
# Open the pipe for reading and writing, so this script never blocks if the sandbox has exited
exec 9<>"$work/pipe"
while IFS= read -r line; do
	case "$line" in
		sleep*) sleep "${line#sleep }" ;;
		*) echo "$line" >&9 ;;
	esac
done < "$commands"
kill "$pid" 2>/dev/null
exec 9>&-
wait "$pid" 2>/dev/null
echo "work dir: $work"
tail -5 "$work/run.log"
