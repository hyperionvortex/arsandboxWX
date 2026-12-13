#!/bin/bash
# Met Sandbox installer.
#
# Builds everything inside this folder, for the account that runs it:
# the Vrui toolkit and the Kinect package go under deps/, the sandbox is
# built in place. Nothing is installed system-wide except the packages
# from the distribution's repositories and four small settings that let
# this account use the Kinect and a keypad.
#
#   ./install.sh [options]
#
#   --dry-run          print what would be done, change nothing
#   --yes              do not ask before the steps that need sudo
#   --skip-packages    do not install packages (they are already there)
#   --skip-system      do not change system settings (udev rule, kernel
#                      driver blacklist, input group); print them instead
#   --skip-driver-check  do not stop if NVIDIA's driver is not active
#   --system-only      only the packages and system settings, no build.
#                      For an administrator setting the machine up for
#                      another account; use with --for-user
#   --for-user NAME    the account that will run the sandbox, if it is not
#                      the one running this script (it is added to the
#                      input group)
#   --build-only       only the build: no packages, no system settings,
#                      no password. For an account without sudo, after an
#                      administrator has run --system-only
#   --sources DIR      take the Vrui and Kinect sources from DIR/vrui and
#                      DIR/kinect instead of downloading them
#   --jobs N           parallel build jobs (default: chosen from the
#                      number of processors and the free memory)
#
# Safe to run again: finished steps are skipped. To rebuild from scratch,
# delete the deps folder first. What each step does is described in
# INSTALL.md, so it can also be done by hand.
#
# Copyright (c) 2026 Met Sandbox contributors. Part of the Met Sandbox,
# free software under the GNU General Public License version 2 or later.

set -e
set -o pipefail

# The upstream versions this fork is built and tested against (see VERSIONS):
VRUI_VERSION=14.1
VRUI_COMMIT=c24c99776581e9d4c5eec86a448c5fc0f00ce23e
KINECT_VERSION=5.1
KINECT_COMMIT=fe8d8e0d635c288abb2b2529c6df3cf35f76ef54

PACKAGES="build-essential curl ca-certificates x11-xserver-utils \
zlib1g-dev libssl-dev libudev-dev libusb-1.0-0-dev mesa-common-dev libgl1-mesa-dev libglu1-mesa-dev \
libdbus-1-dev libfreetype-dev libbluetooth-dev libpng-dev libjpeg-dev libtiff-dev \
libasound2-dev libpulse-dev libopenal-dev libspeex-dev libopus-dev libv4l-dev libogg-dev libtheora-dev \
libxi-dev libxrandr-dev fonts-freefont-ttf fonts-dejavu-core \
python3 python3-evdev python3-gi gir1.2-gtk-3.0 python3-pil"

here="$(cd "$(dirname "$0")" && pwd)"
deps="$here/deps"
prefix="$deps/prefix"
dry=0 yes=0 packages=1 system=1 build=1 drivercheck=1 sources="" jobs="" for_user="$USER"

while [ $# -gt 0 ]; do
	case "$1" in
		--dry-run) dry=1 ;;
		--yes) yes=1 ;;
		--skip-packages) packages=0 ;;
		--skip-system) system=0 ;;
		--skip-driver-check) drivercheck=0 ;;
		--system-only) build=0 ;;
		--build-only) packages=0; system=0 ;;
		--for-user) for_user="$2"; shift ;;
		--sources) sources="$(cd "$2" && pwd)"; shift ;;
		--jobs) jobs="$2"; shift ;;
		-h|--help) sed -n '2,37p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
		*) echo "Unknown option: $1 (try --help)" >&2; exit 2 ;;
	esac
	shift
done

step() { echo; echo "== $*"; }
run() {
	# Runs a command, or only prints it in a dry run
	if [ $dry = 1 ]; then echo "   would run: $*"; else "$@"; fi
}
stop() { echo; echo "STOPPED: $*" >&2; exit 1; }

if [ "$(id -u)" = 0 ]; then
	stop "Run this as the account that will run the sandbox, not as root or with sudo. It asks for the password itself when it needs to."
fi
if [ $build = 0 ] && [ $packages = 0 ] && [ $system = 0 ]; then
	stop "--system-only together with --build-only or both --skip options leaves nothing to do."
fi
id "$for_user" > /dev/null 2>&1 || stop "There is no account named $for_user. Create it first (menu, Users and Groups), then run this again."
case "$here" in
	*" "*) stop "This folder's path has a space in it ($here). The build tools cannot handle that: move the folder somewhere without spaces, such as ~/met-sandbox." ;;
esac

# ---------------------------------------------------------------------
step "Checking the system"
if [ -r /etc/os-release ]; then
	. /etc/os-release
	echo "   $PRETTY_NAME"
	case "$ID:$VERSION_ID" in
		linuxmint:22*|ubuntu:24.04*) ;;
		*) echo "   NOTE: tested on Linux Mint 22.3 only. Package names may differ here." ;;
	esac
fi
if [ "${XDG_SESSION_TYPE:-x11}" = "wayland" ]; then
	echo "   NOTE: this is a Wayland session. The sandbox needs an X11 session: pick one at the login screen."
fi

if [ $drivercheck = 1 ]; then
	if command -v nvidia-smi > /dev/null && nvidia-smi > /dev/null 2>&1; then
		echo "   NVIDIA driver $(nvidia-smi --query-gpu=driver_version --format=csv,noheader | head -1) on $(nvidia-smi --query-gpu=name --format=csv,noheader | head -1)"
	else
		echo
		echo "   NVIDIA's own graphics driver is not active."
		if lsmod | grep -q '^nouveau'; then
			echo "   The system is using nouveau, the stand-in driver, which cannot run the sandbox."
		fi
		echo "   Install the driver first: open Driver Manager from the menu, choose the recommended"
		echo "   nvidia-driver, apply, and restart the computer. Then check that this prints a table:"
		echo "       nvidia-smi"
		echo "   See \"Install the graphics driver\" in INSTALL.md. Then run this script again."
		echo "   (To build anyway, for example on a machine without an NVIDIA card: --skip-driver-check)"
		stop "no working NVIDIA driver"
	fi
fi

if [ -z "$jobs" ]; then
	# One job per processor, but no more than one per 1.5 GB of free memory, so a small machine does not run out
	cpus=$(nproc)
	free_mb=$(awk '/MemAvailable/ {print int($2/1024)}' /proc/meminfo)
	by_memory=$((free_mb / 1500))
	[ "$by_memory" -lt 1 ] && by_memory=1
	jobs=$((cpus < by_memory ? cpus : by_memory))
fi
echo "   Building with $jobs parallel jobs"

need_sudo=0
[ $packages = 1 ] && need_sudo=1
[ $system = 1 ] && need_sudo=1
if [ $need_sudo = 1 ] && [ $dry = 0 ] && [ $yes = 0 ]; then
	echo
	echo "   The next steps install packages and change four system settings, and will ask"
	echo "   for your password. Run with --dry-run first to see exactly what they do."
	read -r -p "   Continue? [y/N] " answer
	case "$answer" in y|Y|yes|Yes) ;; *) stop "nothing was changed" ;; esac
fi

# ---------------------------------------------------------------------
if [ $packages = 1 ]; then
	step "Installing packages from the distribution's repositories"
	run sudo apt-get update
	# shellcheck disable=SC2086
	run sudo apt-get install -y $PACKAGES
else
	step "Skipping packages (--skip-packages)"
fi

# ---------------------------------------------------------------------
if [ $build = 1 ]; then
fetch() {
	# fetch <name> <commit>: puts the source tree in deps/src/<name>
	local name=$1 commit=$2 target="$deps/src/$1"
	if [ -f "$target/makefile" ]; then
		echo "   $name source is already in place"
		return
	fi
	run mkdir -p "$deps/src"
	if [ -n "$sources" ]; then
		[ -f "$sources/$name/makefile" ] || stop "$sources/$name does not hold the $name source"
		echo "   Copying $name from $sources/$name"
		run cp -r "$sources/$name" "$target"
		run rm -rf "$target/.git"
	else
		local url="https://github.com/vrui-vr/$name/archive/$commit.tar.gz"
		echo "   Downloading $url"
		run curl --fail --location --silent --show-error -o "$deps/src/$name.tar.gz" "$url"
		run mkdir -p "$target"
		run tar -xzf "$deps/src/$name.tar.gz" -C "$target" --strip-components=1
		run rm -f "$deps/src/$name.tar.gz"
	fi
}

vrui_make="$prefix/share/Vrui-$VRUI_VERSION/make"

step "Vrui toolkit $VRUI_VERSION"
if [ -x "$prefix/bin/XBackground" ] && [ -d "$vrui_make" ]; then
	echo "   already built"
else
	fetch vrui "$VRUI_COMMIT"
	echo "   Building (this is the long one: 5 to 30 minutes). Full output goes to deps/vrui-build.log"
	if [ $dry = 0 ]; then
		( cd "$deps/src/vrui" && make INSTALLDIR="$prefix" -j"$jobs" && make INSTALLDIR="$prefix" install ) > "$deps/vrui-build.log" 2>&1 \
			|| { tail -20 "$deps/vrui-build.log"; stop "the Vrui build failed; the end of deps/vrui-build.log is shown above"; }
	else
		echo "   would run: make INSTALLDIR=$prefix -j$jobs && make INSTALLDIR=$prefix install   (in deps/src/vrui)"
	fi
fi

step "Kinect package $KINECT_VERSION"
if [ -x "$prefix/bin/KinectUtil" ]; then
	echo "   already built"
else
	fetch kinect "$KINECT_COMMIT"
	echo "   Building. Full output goes to deps/kinect-build.log"
	if [ $dry = 0 ]; then
		( cd "$deps/src/kinect" && make VRUI_MAKEDIR="$vrui_make" INSTALLDIR="$prefix" -j"$jobs" && make VRUI_MAKEDIR="$vrui_make" INSTALLDIR="$prefix" install ) > "$deps/kinect-build.log" 2>&1 \
			|| { tail -20 "$deps/kinect-build.log"; stop "the Kinect build failed; the end of deps/kinect-build.log is shown above"; }
	else
		echo "   would run: make VRUI_MAKEDIR=$vrui_make INSTALLDIR=$prefix -j$jobs && ... install   (in deps/src/kinect)"
	fi
fi

step "Met Sandbox"
echo "   Building. Full output goes to deps/sandbox-build.log"
if [ $dry = 0 ]; then
	mkdir -p "$deps"
	( cd "$here" && make VRUI_MAKEDIR="$vrui_make" -j"$jobs" ) > "$deps/sandbox-build.log" 2>&1 \
		|| { tail -20 "$deps/sandbox-build.log"; stop "the sandbox build failed; the end of deps/sandbox-build.log is shown above"; }
	[ -x "$here/bin/SARndbox" ] || stop "the build finished but bin/SARndbox is missing; see deps/sandbox-build.log"
else
	echo "   would run: make VRUI_MAKEDIR=$vrui_make -j$jobs   (in $here)"
fi

else
	step "Skipping the build (--system-only)"
fi

# ---------------------------------------------------------------------
kinect_rule="$here/scripts/69-Kinect.rules" # A copy of the Kinect package's own rule file
if [ $system = 1 ]; then
	step "System settings (these need your password)"
	echo "   1. Letting the logged-in user open the Kinect: /etc/udev/rules.d/69-Kinect.rules"
	if [ $dry = 1 ] || [ -f "$kinect_rule" ]; then
		run sudo install -m 644 "$kinect_rule" /etc/udev/rules.d/69-Kinect.rules
		run sudo udevadm control --reload-rules
	else
		echo "      NOT DONE: the rule file was not found in the Kinect package"
	fi
	echo "   2. Keeping the kernel's own Kinect webcam driver out of the way: /etc/modprobe.d/blacklist-kinect.conf"
	if [ $dry = 1 ]; then
		echo "   would run: echo \"blacklist gspca_kinect\" | sudo tee /etc/modprobe.d/blacklist-kinect.conf"
	else
		echo "blacklist gspca_kinect" | sudo tee /etc/modprobe.d/blacklist-kinect.conf > /dev/null
		sudo rmmod gspca_kinect 2> /dev/null || true
	fi
	echo "   3. Letting $for_user read keypads and macro pads: adding $for_user to the input group"
	run sudo usermod -aG input "$for_user"
	echo "   4. Letting the input group open a Stream Dock M18 macro pad: /etc/udev/rules.d/70-met-sandbox-pad.rules"
	run sudo install -m 644 "$here/tools/macropad/70-met-sandbox-pad.rules" /etc/udev/rules.d/70-met-sandbox-pad.rules
	run sudo udevadm control --reload-rules
elif [ $packages = 0 ] && [ $build = 1 ] && ! id -nG | tr ' ' '\n' | grep -qx sudo; then
	step "System settings are left to an administrator (./install.sh --system-only --for-user $USER)"
else
	step "System settings skipped (--skip-system). To do them by hand:"
	echo "   sudo install -m 644 $kinect_rule /etc/udev/rules.d/69-Kinect.rules"
	echo "   sudo udevadm control --reload-rules"
	echo "   echo \"blacklist gspca_kinect\" | sudo tee /etc/modprobe.d/blacklist-kinect.conf"
	echo "   sudo usermod -aG input \$USER"
	echo "   sudo install -m 644 $here/tools/macropad/70-met-sandbox-pad.rules /etc/udev/rules.d/"
fi

# ---------------------------------------------------------------------
step "Done"
if [ $dry = 1 ]; then
	echo "   This was a dry run: nothing was changed."
	exit 0
fi
if [ $build = 0 ]; then
	cat <<EOF
   The packages and system settings are in place for $for_user.
   Next:
   1. Restart the computer, and log in as $for_user.
   2. Get the sandbox into that account's home folder, and build it there:
          ./install.sh --build-only
EOF
	exit 0
fi
cat <<EOF
   Next:
   1. Log out and log back in (so the input group takes effect).
   2. Plug in the Kinect (its own power supply too) and run the check:
          $here/scripts/verify.sh
   3. Calibrate, then start the sandbox: see INSTALL.md, from "Calibrate".
EOF
