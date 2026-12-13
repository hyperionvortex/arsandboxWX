# ARSandboxWX changelog

Changes relative to Augmented Reality Sandbox 5.1 (upstream commit
`ee021ca`).

## Unreleased

- Meteorology mode (`-met`, `mode` command): smoothed contours with a
  thicker base-plane contour, color fill tied to fixed physical values,
  wind barbs, H and L markers, contour labels, a vorticity or convergence
  overlay with a dashed zero line and a masked border band, and an
  on-sand legend with a frame-time readout.
- Upper-air and surface presets; Coriolis, latitude, hemisphere, and
  friction controls; two smoothing widths.
- Cross-fades for layer switches and colormap changes; preset and mode
  changes dip to dark and back; the surface starts dark.
- Synthetic camera (`-synth`) and `MakeSyntheticFrames`, for testing with
  no camera or sand.
- Control pipe: partial lines are now buffered between reads; new
  commands for everything above, plus `screenshot`, `record`, `pause`,
  and `statusFile`.
- Keypad daemon, key map file, and GTK control panel.
- Colormaps exported from matplotlib and cmocean by
  `tools/colormaps/make_colormaps.py`, replacing the hand-entered
  approximations, with an automatic color-vision check.
- Stock `colorMap` command: a map loaded while running now uses its own
  elevation range instead of the range of the map it replaces.
- `seaLevel` moves the zero of the elevation colors, so level sand is
  land instead of shoreline; the default is 3 cm below level sand.
- Three land-only elevation maps with no sea colors: `land-plasma`,
  `land-terrain`, and `land-viridis`.
- The water simulation measures its stable step size on every 16th step
  instead of every step: about 1.3 times faster at the stock water grid
  and up to 1.8 times at smaller ones, with the same water to within
  0.01 cm. `waterCompare` checks that on any box; `waterStepInterval 1`
  restores stock stepping.
- `waterStats` times the water simulation.
- Water can be drawn as stock water, plain blue, ocean, lava, or toxic,
  switched while running with `waterColor`; ocean is the default.
- `rain` and `drain` commands, hold-to-rain buttons on the control
  panel, and a `hold` option for keypad keys, so topography mode needs
  no Vrui tool binding.
- Three levels: upper (300 hPa), lower (850 hPa), and surface. 500 hPa
  remains as a configuration choice.
- Coriolis off no longer speeds the wind up: it turns it straight toward
  lower heights at the speed it had.
- Gradient wind is exact up to its limit of twice geostrophic. Where a
  high is too sharp for any balance, the sand is hatched and no wind or
  convergence is drawn.
- Vorticity is shaded cyclonic or anticyclonic, the same color for lows
  in both hemispheres, and labeled geostrophic.
- Wind can be drawn as centered arrows in place of barbs.
- Every change shows as a short notice on the sand.
- The legend says so when Coriolis is too weak to matter near the
  Equator, and shows a color bar only for what is shaded.
- Challenge: the shape match ignores the background slope; a trough or
  ridge axis comparison; scores in cm of sand; labeled, thicker target
  contours; a wider difference map; handouts with H and L marks and the
  sand depth per contour.
- The temperature field is cold toward the pole in either hemisphere.
- Save current settings as default, and restore the original defaults,
  from the control panel; refused during a lesson, and the starting
  mode stays in the configuration file.
- Contour labels come in two sizes, small (1.4 cm, the old size) and
  large (1.9 cm, the default), chosen with `labels off|small|large`.
- Challenge prep: five lesson patterns (`--lesson`: neutral, positively
  and negatively tilted troughs, foldover and bent-back ridges), curved
  trough and ridge axes, and idealized patterns centered on level sand.
- Temperature advection exercise: an 850 hPa preset, a fixed temperature
  field drawn as dashed isotherms, and advection shading. Friction is
  assumed to have no effect at 850 hPa.
- Friction acts only at the surface: at 500 hPa the switch changes
  nothing and the legend says "no effect aloft".
- Gradient wind balance (`balance`), alongside geostrophic.
- Convergence is now the divergence of the wind as plotted: none for
  geostrophic wind aloft, the trough-and-ridge pattern for gradient
  wind, and frictional convergence at the surface. Shaded only.
- Wind speed shading (`shading speed`).
- A north arrow in the far right corner.
- 500 hPa scale changed from 60 to 48 m per cm of sand, and the fill
  range to 5040 to 6000 m.
- One colormap key for both modes (`colors next`), and a control panel
  that shows only the current mode's sections.
- The legend's two rows are centered along the near wall.
- The launch scripts switch off Vrui's gamma correction, which made the
  stock elevation colors and water pale.
- Hands make no rain while in meteorology mode, where water is not
  shown.
- Wind barb pennants are isosceles triangles standing on the shaft, not
  thin slanted ones, so 50 kt reads at a glance.
- Setup tools for a real box: `GrabDepthFrames`, `measure_box.py`,
  `calibrate-projector.sh`, and `run-met-sandbox.sh --projector`; see
  `CALIBRATION.md`.
- Challenge mode: target files, a prep script that makes them and their
  printable maps from an idealized pattern or a GFS field, scoring on
  height and vorticity, dashed target contours, and difference maps.
- Switching between overlays (vorticity, convergence, difference maps)
  now fades the old one out before the new one fades in.
- Unit tests for the CPU physics, challenge scoring, the key map, the
  colormaps, and the target prep script, run by GitHub Actions.
- Makefile: default `VRUI_MAKEDIR` corrected from Vrui-14.0 to Vrui-14.1.
- Macro pad support, without the pad's own software: a layout file, 54
  pictures drawn by script, and a daemon (`tools/macropad/met_pad.py`)
  that shows a meteorology page or a topography page and keeps each
  picture in step with its setting. Written for and tested on a Stream
  Dock M18 (USB `5548:1000`), through the kernel's hidraw device; the
  installer adds a rule that lets the `input` group open it. Rain and
  drain work only while their key is held, 10 seconds at most. The pad
  has no freeze key. While no sandbox is running the keys show one
  picture across the pad (your own, if you save one as
  `~/.config/met-sandbox/pad-idle.png`). The pad's light strip takes a
  color per mode, set in the layout file.
- `install.sh --system-only --for-user NAME` and `--build-only`, for a
  machine with an administrator account and a separate sandbox account
  without administrator rights. The Kinect's udev rule is now taken from
  a copy in `scripts/`.
- `reset` also stops rain and draining.
- The original water is named "Default" in notices, the panel, and on
  the pad; `waterColor default` is accepted as well as `stock`.
- `preset next` steps through upper level, lower level, surface.
- `scalePerCm <value>|up|down`, and a panel box, change the vertical
  scale of the current level while running; refused while a challenge
  target is loaded. Saved with the defaults.
- `convergenceColors next|<name>`, and a panel button, switch the
  convergence overlay's colormap while running. Saved with the defaults.
- Notices on the sand in topography mode as well: rain, drain, liquid,
  elevation colors, sea level, freeze, reset, and the change of mode.
- `docs/met/SAND-TEST.md`: a one-page list for the next session at the
  box.
- `tools/keypad/setup_keymap.py`: sets up any keypad or macro pad that
  sends key presses, by asking for the key for each function in turn.
  The keypad daemon uses the map it writes in place of the shipped one.
- `install.sh`: installs the packages, builds Vrui, the Kinect package,
  and the sandbox inside the repository folder for one account, and
  makes the three system settings the Kinect and keypads need. With
  `README.md` (front page), `INSTALL.md` (walk-through), `VERSIONS`,
  `scripts/verify.sh` (pass or fail for each requirement), and
  `scripts/start-at-login.sh` (optional).
- Three additions for lessons: a vorticity advection overlay
  (`vorticityAdvection`), a point readout of height, wind and vorticity
  (`probe`), and a 1-to-5 rating in place of the score's numbers
  (`challenge style simple`). The rating's limits are a first guess.
- A 300 hPa GFS example target, and the colormap catalog file renamed
  `catalog.txt`.
