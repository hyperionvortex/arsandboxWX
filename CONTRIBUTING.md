# Working on the Met Sandbox

## Layout

| Where | What |
| --- | --- |
| Top-level `.cpp` and `.h` files | The original Augmented Reality Sandbox. `Sandbox.cpp` carries the fork's hooks: the mode switch, the extra control pipe commands, water options |
| `Met/` | Meteorology mode. `MetFields` is the physics (no graphics, unit tested), `MetMode` the display and commands, `Challenge` the target files and scoring |
| `share/Shaders/Met*` | The meteorology shaders |
| `etc/SARndbox.cfg` | Every setting, with comments, in its `Met` section |
| `etc/Met/` | Colormaps, challenge targets with their printable maps, macro pad pictures |
| `tools/panel` | The control panel (GTK 3) |
| `tools/keypad`, `tools/macropad` | Daemons and setup for keypads and picture-key pads |
| `tools/challenge` | `make_target.py`: targets from idealized patterns or GFS analyses |
| `tools/colormaps` | The colormap catalog, exporter, and color-vision check |
| `scripts/` | Launching, calibration, verification, start at login |
| `docs/met/` | The fork's documentation. `docs/` otherwise, `README`, and `Installation.md` are the original project's and are left as they came |

The sandbox takes text commands on a control pipe and reports its state
in a status file. The panel, the daemons, and the test helper all use
only those two, so a new front end needs nothing else. The commands are
listed in `docs/met/README.md`.

## Building and testing

`./install.sh` builds everything; after that, `make
VRUI_MAKEDIR=deps/prefix/share/Vrui-14.1/make` rebuilds the sandbox.

    make -C Met/tests test
    python3 tools/keypad/test_keymap.py
    python3 tools/macropad/test_layout.py
    python3 tools/colormaps/test_colormaps.py
    python3 tools/challenge/test_make_target.py

None of these needs a camera, a graphics card, or Vrui; GitHub Actions
runs them on every push. To see the display with no camera, start with
made-up sand (`-synth`, see "Running" in `docs/met/README.md`), and take
pictures with the `screenshot` command rather than a screen grab.
`tools/dev/run-with-commands.sh` starts the sandbox, feeds it a file of
commands, and stops it.

## Adding things

- **A colormap:** add a line to `tools/colormaps/catalog.txt`, run
  `tools/colormaps/make_colormaps.py`, add its source and license to
  `docs/met/CREDITS.md`. A map that fails the color-vision check is not
  written. Only maps whose license allows redistribution under the GPL.
- **A challenge target:** `tools/challenge/make_target.py --help`. A
  lesson pattern is one entry in `LESSONS` in that file.
- **A key map for a keypad:** run `tools/keypad/setup_keymap.py`, or
  write a file like `tools/keypad/keymap.txt`.
- **A macro pad key:** one line in `tools/macropad/layout.txt`. A new
  picture is a few lines in `tools/macropad/make_icons.py`; pictures are
  drawn by that script, not by hand.
- **A command:** handle it in `MetMode::command` (or `Sandbox.cpp` for
  topography), add a status line if it has state, a notice for the sand,
  a row in the command table in `docs/met/README.md`, and a control in
  the panel.

## Ground rules

- The sandbox never needs a network to run. Only the installer and the
  GFS download in `make_target.py` use one.
- Original files keep their GPL headers and copyright lines. An original
  file changed for the first time gets a line in its header saying that
  it was modified, in which year, and for what. New files
  carry the fork's header. Everything is GPL version 2 or later.
- Physics changes come with a check in `Met/tests` against an answer
  worked out by hand.
- No calibration files, recordings, or machine-specific paths in the
  repository.
- Say in the changelog (`docs/met/CHANGELOG.md`) what changed, and say
  plainly what has not been tested on real sand.
- American spelling.
