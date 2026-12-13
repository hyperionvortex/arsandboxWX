# Installing ARSandboxWX

The same steps as the README, in the same order, with what you should
see after each one and what to do if you see something else.

This guide assumes you can open a terminal and run a command you are
given. Commands are run one at a time; each is in its own box.

**Before you start**

- Have on hand: the computer with its NVIDIA card, the Kinect and its
  power supply, the projector, a second screen, a keyboard and mouse,
  and an internet connection for the installation.
- Time: about an hour, most of it waiting, plus 20 minutes to calibrate.
- Decide how many accounts the computer will have. The steps below use
  one account that installs and runs everything. For a classroom or
  exhibit, read
  ["A separate administrator account"](#optional-a-separate-administrator-account)
  before step 3: it replaces steps 3 to 5.
- The box, the mounts, and the sand are not covered here. See the
  [original project's instructions](https://web.cs.ucdavis.edu/~okreylos/ResDev/SARndbox/).

## 1. Install Linux Mint

Install **Linux Mint 22.3 MATE** (Xfce should also work). Installing
Mint erases the drive you install it on.

If the computer already runs an AR Sandbox, a fresh install is still the
supported way: older versions of Mint are not tested. The box, the
Kinect, and the projector carry over as they are; calibration is made
again in step 7.

At the login screen, use the ordinary session. If the session menu
offers a choice that mentions Wayland, do not pick it.

**You should see:** the Mint desktop.

## 2. Install the graphics driver

Mint starts with a stand-in graphics driver called nouveau, which cannot
run the sandbox.

1. Open the menu and start **Driver Manager**.
2. Select the recommended `nvidia-driver` entry and press **Apply
   Changes**.
3. Restart the computer.
4. Open a terminal and run:

   ```bash
   nvidia-smi
   ```

**You should see:** a table naming your graphics card and a driver
version.

**If instead you see** "command not found" or "couldn't communicate with
the NVIDIA driver": the driver is not active. Open Driver Manager again
and check which entry is selected.

- Older cards, such as the GTX 900 and 1000 series, need the entry
  *without* `-open` in its name. If Driver Manager offers only an
  `-open` entry for such a card, install the plain one from a terminal,
  for example `sudo apt install nvidia-driver-580`, and restart.
- Driver 580 is the last one that supports the GTX 900 series. Newer
  cards can use newer drivers.

**If the screen stays black after the restart:** start the computer
while holding Shift, pick "Advanced options", then the "recovery mode"
entry, and choose "resume". Remove the driver in Driver Manager and try
the other entry.

## 3. Get the sandbox

Either way, the sandbox ends up in a folder called `arsandboxWX` in your
home folder. The folder's path must not contain spaces.

**With git:**

```bash
sudo apt install git
```

```bash
git clone https://github.com/hyperionvortex/arsandboxWX.git ~/arsandboxWX
```

**Without git:** on the repository's web page, press the green **Code**
button, choose **Download ZIP**, unpack it, and rename the unpacked
folder to `arsandboxWX` in your home folder.

**You should see:** a folder `arsandboxWX` containing `install.sh`.

## 4. Run the installer

```bash
cd ~/arsandboxWX
```

```bash
./install.sh
```

It tells you what it is about to do and asks before continuing, then
asks for your password once. To see every change first, without making
any:

```bash
./install.sh --dry-run
```

What it does:

1. Checks that NVIDIA's driver is active, and stops if it is not.
2. Installs about 35 packages from Mint's repositories: the compiler,
   the libraries the Vrui toolkit needs, and the Python parts for the
   control panel and keypads.
3. Downloads the Vrui toolkit 14.1 and the Kinect package 5.1 at the
   exact versions this fork was tested with, and builds them into
   `~/arsandboxWX/deps`. This is the long step.
4. Builds the sandbox in place.
5. Changes four system settings:
   - a rule that lets the logged-in user open the Kinect
     (`/etc/udev/rules.d/69-Kinect.rules`);
   - a line that keeps the kernel's own Kinect webcam driver from
     competing for the camera
     (`/etc/modprobe.d/blacklist-kinect.conf`);
   - adds your account to the `input` group, so keypads and macro pads
     can be read;
   - a rule that lets the `input` group open a Stream Dock M18 macro pad
     (`/etc/udev/rules.d/70-met-sandbox-pad.rules`).

**You should see,** at the end:

```
== Done
   Next:
   1. Log out and log back in ...
```

**If it stops with "STOPPED":** the line says why. A failed build shows
the last lines of its log, and the whole log is in `deps/`. Fix the
cause and run `./install.sh` again: finished steps are skipped.

Nothing is installed outside the `arsandboxWX` folder except the
packages and the four settings above.

## 5. Log out and log back in

The `input` group only takes effect at the next login.

## 6. Plug in the Kinect and check

Plug in the Kinect's own power supply first, then its USB plug.

```bash
cd ~/arsandboxWX
```

```bash
deps/prefix/bin/KinectUtil getCalib 0
```

This reads the Kinect's factory calibration from the camera, once per
camera. Then:

```bash
scripts/verify.sh
```

**You should see:** a list of lines starting with PASS, and "All checks
passed." A window opens for a few seconds during the last check; that is
the sandbox drawing made-up sand to prove it can.

Lines starting with NOTE are not faults. Before calibration you will see
notes about the projector calibration and the box layout.

**If a line says FAIL,** it also says what to do. The common ones:

- *No Kinect found:* check the power supply's light, then try another
  USB port.
- *This login does not have the input group yet:* log out and back in.
- *The kernel's Kinect webcam driver is still loaded:* restart.

## 7. Calibrate

Calibration belongs to one box: it is made here, and made again any time
the box, the projector, or the Kinect is bumped or moved. Set the
displays up first:

- Open the desktop's **Displays** settings. The projector must be on,
  at its own resolution, as a separate screen (not mirrored with the
  monitor).
- Turn off the desktop's window effects. On MATE: Control Center,
  **Windows**, General tab, untick "Enable software compositing window
  manager".

Then follow [docs/met/CALIBRATION.md](docs/met/CALIBRATION.md) from
step 1: measure the box (two commands), then calibrate the projector
with a disc (about twelve points).

**You should see,** afterward, `scripts/verify.sh` report "Projector
calibration exists".

## 8. Run

```bash
scripts/run-met-sandbox.sh --projector -met -uhm
```

In a second terminal:

```bash
python3 tools/panel/met_panel.py
```

**You should see:** the sand lit with colors and contour lines that
follow its shape, and a control panel on the monitor that says
"Connected to the sandbox". [docs/met/DEMO.md](docs/met/DEMO.md) takes
it from here.

To start in topography mode, leave out `-met`. Stop with Ctrl+C in the
first terminal.

## Optional: start when the computer is switched on

Not turned on by the installer.

```bash
scripts/start-at-login.sh on
```

From the next login, the sandbox starts on the projector by itself and
is started again if it stops. For it to come up after switching the
computer on, also set this account to log in automatically, in the
desktop's **Login Window** settings.

- It starts with `-met -uhm`. To change that, put the options you want
  on one line in `~/.config/met-sandbox/start-options` (for example
  `-uhm` for topography mode).
- Turn it off again with:

  ```bash
  scripts/start-at-login.sh off
  ```

## Optional: a separate administrator account

For a machine other people will switch on, keep two accounts: your own
administrator account, and a `sandbox` account with no administrator
rights that logs in automatically and runs the sandbox. The sandbox
account's password can then be shared without handing over the machine.

Steps 1 and 2 are as above, in the administrator account (the one made
while installing Mint). Then, in place of steps 3 to 5:

1. Still as the administrator, create the other account: menu, **Users
   and Groups**, **Add**; name it `sandbox`, type **Standard**; then
   click its password field to set a password.
2. Get the sandbox into the administrator's home folder (step 3 above)
   and install the packages and system settings for the other account:

   ```bash
   cd ~/arsandboxWX
   ```

   ```bash
   ./install.sh --system-only --for-user sandbox
   ```

3. Restart, and log in as `sandbox`.
4. Get the sandbox into this account's home folder as well (step 3
   above, without the `sudo apt install git` line), and build it. This
   asks for no password:

   ```bash
   cd ~/arsandboxWX
   ```

   ```bash
   ./install.sh --build-only
   ```

5. Carry on from step 6, as `sandbox`. Calibration, start at login, and
   automatic login all belong to the `sandbox` account.

The copy in the administrator's home folder is only needed again to
change the system settings, for example after an upgrade that adds one.
Updates to Mint itself are installed from the administrator account.

## Turning it on and off each day

This assumes start at login is on and the account logs in automatically
(the section above).

**On:**

1. Switch on the projector, and check that the Kinect's power supply is
   plugged in.
2. Press the computer's power button.
3. Wait about a minute. The sand lights up by itself; a macro pad shows
   "Augmented Reality Sandbox" until the sandbox is ready, then its keys.

**Off:**

1. On the monitor, open the menu, choose **Quit**, then **Shut Down**.
   Nothing needs to be saved or closed first: settings and calibration
   are already on the disk.
2. Switch the projector off with its own button or remote, and leave it
   plugged in until its fan stops.
3. The Kinect and the pad need nothing.

Do not switch the computer off at the wall or by holding its power
button; that can damage the files on the disk.

To make one short press of the computer's power button shut it down
cleanly, with no menu: on MATE, open Control Center, **Power
Management**, General tab, and set "When the power button is pressed" to
**Shut down**. Then "off" is: press the power button once, wait for the
computer to go dark, switch off the projector.

**If the sand stays dark:** the sandbox restarts by itself if it stops,
so first wait a minute. Then check the projector's input and the
Kinect's power supply, and run `scripts/verify.sh` in a terminal.

## Optional: a keypad or macro pad

Anything Linux sees as a keyboard can carry the sandbox's functions:

```bash
python3 tools/keypad/setup_keymap.py
```

Press a key on the pad, then press the key you want for each function,
or Enter to skip it.

A **Stream Dock M18** (15 picture keys, 3 buttons) needs no setup. Plug
it in and start its daemon; the keys show pictures that follow the
sandbox, and the three bottom buttons are meteorology mode, topography
mode, and reset:

```bash
python3 tools/macropad/met_pad.py
```

Start-at-login starts it for you. If it says it may not open the pad,
unplug the pad and plug it back in.

## Upgrading, moving, removing

- **Upgrade:** get the new version (`git pull`, or unpack a new zip over
  the folder) and run `./install.sh` again. Calibration and saved
  settings are kept.
- **Keep safe:** `etc/BoxLayout.txt`, `etc/ProjectorMatrix.dat`, the
  folder `deps/prefix/etc`, and `~/.config/met-sandbox`. Those are this
  box's calibration and your settings. Deleting `deps` to rebuild also
  deletes the Kinect's calibration; run the `getCalib` command from
  step 6 again afterward.
- **Remove:** delete the `arsandboxWX` folder and
  `~/.config/met-sandbox`. To undo the system settings:

  ```bash
  sudo rm /etc/udev/rules.d/69-Kinect.rules /etc/udev/rules.d/70-met-sandbox-pad.rules /etc/modprobe.d/blacklist-kinect.conf
  ```

## For people who would rather do it by hand

`install.sh --dry-run` prints every command. In short: install the
packages listed at the top of `install.sh`; build Vrui and the Kinect
package from the commits in `VERSIONS` with
`make INSTALLDIR=<folder>` and `make INSTALLDIR=<folder> install`
(the Kinect package also needs `VRUI_MAKEDIR=<folder>/share/Vrui-14.1/make`);
build this folder with `make VRUI_MAKEDIR=<folder>/share/Vrui-14.1/make`.
The scripts expect `<folder>` to be `deps/prefix` inside this folder.

Other options: `--skip-packages`, `--skip-system`, `--sources DIR` (build
from Vrui and Kinect sources you already have, with no download),
`--jobs N`, `--yes`. Unit tests: `make -C Met/tests test`. Running with
no camera or projector: see "Running" in
[docs/met/README.md](docs/met/README.md).
