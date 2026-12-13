# ARSandboxWX

An Augmented Reality Sandbox that also teaches meteorology. Shape the
sand and it becomes a weather map: the sand's height is a pressure-level
height (or sea-level pressure), and the projector draws contours, wind
barbs or arrows, highs and lows, vorticity, convergence, and temperature
advection on it as you dig. Topography mode, with water, lava and the
rain gesture, works as it always has.

The whole package is ARSandboxWX; "Met" in file and folder names marks
the parts that belong to meteorology mode.

This is a fork of Oliver Kreylos's
[Augmented Reality Sandbox](https://github.com/vrui-vr/arsandbox) 5.1,
under the same license (GNU GPL version 2 or later). It documents only
the software. For building the box, mounting the projector and Kinect,
and choosing sand, see the
[original project's instructions](https://web.cs.ucdavis.edu/~okreylos/ResDev/SARndbox/).

![Meteorology mode on real sand](docs/met/screenshots/m7-real-sand-pennants.png)

## Requirements

- A computer with an **NVIDIA graphics card running NVIDIA's own driver**
  (not nouveau). Tested on an RTX 3060 with driver 580.
- **Linux Mint 22.3** with an X11 session. MATE is recommended and Xfce
  should work; development was done on Cinnamon, which is heavier than
  the sandbox needs.
- A **Kinect for Xbox 360** (model 1414 tested) with its power supply.
- A projector, and a second screen for the control panel.
- 8 GB of memory recommended; about 1 GB of free disk space.
- Internet during installation only. The sandbox never needs it to run.

Not tested: MATE and Xfce (until our own fresh install), a GTX 980, AMD
or Intel graphics, Kinect v2, other distributions. See `VERSIONS`.

## Install

The full walk-through, with what you should see after each step and what
to do if you don't, is in **[INSTALL.md](INSTALL.md)**.

There are two ways to set the computer up:

- **One account** that installs and runs the sandbox. Simplest; the
  steps below.
- **Two accounts:** an administrator account, and a `sandbox` account
  without administrator rights that logs in automatically and runs the
  sandbox. Better for a classroom or exhibit, where other people switch
  the machine on. Steps 3 to 5 differ: see
  [INSTALL.md, "A separate administrator account"](INSTALL.md#optional-a-separate-administrator-account).

The short version, for one account:

1. Install Linux Mint 22.3 MATE. At the login screen, use the ordinary
   (X11) session.
2. Install the graphics driver: open **Driver Manager**, pick the
   recommended `nvidia-driver`, apply, restart. Then check:

   ```bash
   nvidia-smi
   ```

3. Get this repository. Either download the zip from the green **Code**
   button and unpack it, or:

   ```bash
   sudo apt install git
   ```

   ```bash
   git clone https://github.com/hyperionvortex/arsandboxWX.git ~/arsandboxWX
   ```

4. Run the installer. It asks for your password once, and takes 10 to 40
   minutes:

   ```bash
   cd ~/arsandboxWX
   ```

   ```bash
   ./install.sh
   ```

5. Log out and log back in.
6. Plug in the Kinect and its power supply, then check everything:

   ```bash
   scripts/verify.sh
   ```

7. Calibrate the box and the projector: [INSTALL.md, "Calibrate"](INSTALL.md#7-calibrate).
8. Run it:

   ```bash
   scripts/run-met-sandbox.sh --projector -met -uhm
   ```

   and, in a second terminal, the control panel:

   ```bash
   python3 tools/panel/met_panel.py
   ```

Everything is built inside the `~/arsandboxWX` folder of the account
that runs the sandbox. Outside it, the installer adds only packages and
four small system settings, listed in INSTALL.md.

To have it start by itself when the computer is switched on, and for how
to switch it off: [INSTALL.md, "Start when the computer is switched on"](INSTALL.md#optional-start-when-the-computer-is-switched-on)
and ["Turning it on and off each day"](INSTALL.md#turning-it-on-and-off-each-day).

## Using it

- [Demo quick start](docs/met/DEMO.md): the keys, both modes, a lesson,
  a challenge round.
- [Full reference](docs/met/README.md): every command, setting, and tool.
- [Calibration](docs/met/CALIBRATION.md).
- Keypads and macro pads: `python3 tools/keypad/setup_keymap.py` sets up
  anything that Linux sees as a keyboard. A Stream Dock M18 (15 picture
  keys) works as it comes: `python3 tools/macropad/met_pad.py`.
- To use it as a plain AR Sandbox, start it without `-met`.

## Credits and license

The Augmented Reality Sandbox, the Vrui toolkit, and the Kinect package
are by Oliver Kreylos; current releases are maintained by UC Davis
DataLab. Colormap sources and their licenses are in
[docs/met/CREDITS.md](docs/met/CREDITS.md). The original README is kept
as `README`. License: `COPYING`.
