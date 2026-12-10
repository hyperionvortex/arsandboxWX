# Hardware checklist

Most of the fork has been checked only against synthetic input, on the
development machine (RTX 3060, driver 580.178.04, Mint 22.3). Since
3 December 2026 a Kinect v1 (model 1414), a 1600x1200 projector, and a
100 cm by 77 cm box of sand are attached to that machine; items checked
with them are ticked below, with what was found. Claude Code can read
the camera and its own rendered frames but cannot see the sand, so
anything about how the projection looks still needs a person. Photos of
the sand are the most useful reply.

The list for the next session at the box is `SAND-TEST.md`. Entries
below dated before 5 December 2026 were made with a 500 hPa upper level
(5520 m, 60 m per cm); the default is now 300 hPa (9120 m, 48 m per cm).

## What has been checked without hardware

- Unit tests: 46 checks of the CPU physics against analytic answers
  (geostrophic speed and direction, cross-contour angle and speed with
  friction, hemisphere reversal, Coriolis off, center vorticity of a
  bowl-shaped low, convergence sign, barb decomposition, markers).
- Screenshots in `docs/met/screenshots/`, taken with the `screenshot`
  command from a synthetic low and high: contours, fill, barbs turning
  the right way in both hemispheres and straight into the low with
  Coriolis off, friction spiraling in, vorticity and convergence signs,
  H and L markers, labels, legend, surface preset, colormap switch.
- A 6 second recording made with `record` replays with `-f`.
- The control panel reads state back from a running sandbox, and killing
  it with `kill -9` leaves the sandbox running.
- Frame time on the RTX 3060 at 1280x720: about 16 to 17 ms, which is
  the display's 60 Hz refresh, so it says nothing about headroom.

## M0: stock stack (needs a Kinect)

- [x] `KinectUtil list` shows the Kinect v1, and `KinectUtil getCalib 0`
      saved its factory calibration.
- [x] Live depth arrives: 640x480 at 30 frames a second, read with
      `bin/GrabDepthFrames` (RawKinectViewer itself was not used).
      With the kernel's `gspca_kinect` driver loaded, about one start in
      eight got no frames; the driver is now blacklisted.
- [x] Stock SARndbox runs from the camera, in a window and on the
      projector.
- [ ] With hands in the box, do the stock contours strobe? Describe or
      film it.
- [ ] Record about 30 s of stock water, rain, and lava animation, for the
      flash-rate measurement.

## M1 to M4: meteorology mode (needs Kinect, sand, projector)

- [ ] After `CalibrateProjector`, do meteorology colors and contours land
      on the sand where they should, including on steep slopes?
- [x] Is the box the right way round? East should be to the right for
      someone standing at the keypad side. **Yes on this box.** Which
      side is near is chosen when the box layout is written
      (`tools/setup/measure_box.py --near`), so boxes with the camera
      mounted any of the four ways round are covered.
- [x] Flat sand sits exactly on the base contour (then 5520 m at
      500 hPa; now 9120 m at the 300 hPa upper level, or 1000 hPa).
      Does that contour wander distractingly over level sand? **Yes.**
      On sand flattened by hand (0.6 cm standard deviation) the thick
      contour wanders across the whole box and barbs show 5 to 15 kt.
      Not yet decided what to do about it. Since then the scale has gone
      from 60 to 48 m per cm, which gives about 13 kt on the flat-sand
      recording, and the `scalePerCm` command and panel box allow
      trying lower values on the sand (see `SAND-TEST.md`).
- [ ] Do contours hold steady once hands are out of the box?
- [ ] Are barb speeds sensible for ordinary sculpted features (the spec
      asks for 20 to 120 kt)? If not, the vertical scale and smoothing
      need tuning with real sand.
- [ ] Is the vorticity shading readable rather than speckled at the
      default widths (`smoothing 150 300`)?
- [ ] Overlay smoothing comparison. Vorticity and convergence are taken
      from sand smoothed at 300 km, contours and wind at 150 km, so the
      overlay is weaker than the drawn contours imply (about 39% for a
      300 km Gaussian low). On real sand, switch between
      `smoothing 150 300` and `smoothing 150 150` (or the two Smoothing
      boxes on the panel) and note:
      - how speckled the overlay gets at equal widths, on level sand
        and on a sculpted low;
      - whether the equal-width noise is usable as a teaching point
        (a second derivative amplifies small bumps);
      - which pair should be the default, and whether the choice
        deserves a keypad key.
- [x] Can the legend and contour labels be read on sand from the keypad
      side? **The legend is hard to read on sand.** The plan is to mirror
      the display to a wall monitor, where it reads fine; whether to
      enlarge it on the sand as well is open.
- [ ] Are the barbs readable on sand? Their size and line width are
      `barbLength` and `barbLineWidth`.
- [x] Record a session of real sand (`record <prefix>`), and copy the
      `.depth` and `.color` files back for replay tests. A 12 s
      recording of two highs and three lows replays with `-f`; it is
      kept outside the repository (20 MB).

## Found with the hardware, 3 December 2026

- Five raw depth recordings of real sand were made on 4 December for
  work away from the box: flattened sand, a trough and ridge, the
  steepest features the box allows, hands moving in the box, and a
  spread hand making rain. They replay with `-f`, are about 250 MB in
  all, and are kept outside the repository with the box layout and
  projector calibration they were made with.
- A hand or arm held still over the sand for about a third of a second
  is accepted by the stock filter as terrain, and shows in meteorology
  mode as a narrow high with packed contours. **This is wanted, in both
  modes, and is not to be changed** (decided 4 December 2026).
- The spread-hand rain gesture works in topography mode.
- Ordinary sculpting gives winds of 50 to over 100 kt, and the steepest
  features 150 to 200 kt, the cap. The vertical scale is generous.

- The camera's view (117 cm by 91 cm at the sand) only just holds the
  box: the tightest corners have under 2 cm of margin.
- The sand area measures 100 cm wide at the near side and 105 cm at the
  far side, though the box is square. Cause not found; candidates are a
  small camera tilt the depth values do not capture, and lens
  distortion near the edge of the view. It moves the corners of the
  meteorology grid by up to about 2.5 cm; it does not affect where the
  projection lands, which comes from the projector calibration.
- With the projector calibration made that day, one far corner of the
  box maps about 18 pixels (about 1 cm) outside the projector's image.
- Vrui draws a red rectangle (its "tool kill zone") in a corner of the
  window, which lands on the sand. The launch scripts now hide it.

## M6: challenge mode (needs sand, projector, a printer)

- [x] Measure how far below the base plane the sand can be dug and how
      high a ridge is practical. **Floor 10.2 cm below level sand;
      tallest pile 15.9 cm above.** The defaults are now 10 and 12 cm.
- [ ] Print `etc/Met/Targets/example-low-and-high-contours.pdf` at 100%.
      The box outline should measure 20.0 cm by 15.0 cm, and the 500 km
      bar 3.33 cm.
- [ ] Load the example, build it from the print, and score it. Note the
      scores a careful build reaches: nothing says yet what a good score
      on real sand is.
- [ ] Are the dashed target contours easy to tell from the sand's own
      solid ones on the sand, and from the overlay's thin dashed zero
      line when a difference map is on?
- [ ] Can the score line along the north wall be read from the keypad
      side?
- [ ] Does scoring with hands resting in the box give the same numbers
      as with hands out?

## M3: frame rate on the Z620 (needs the GTX 980)

- [ ] Frame time shown in the legend on the GTX 980 at the projector's
      resolution, in meteorology mode with every layer on.
- [ ] The same in topography mode with water running.

## M5: keypad (needs a USB number pad)

- [ ] Add the user to the `input` group, or install a udev rule, so the
      daemon can read the pad. (Needs sudo; not done.)
- [ ] `tools/keypad/met_keypad.py --list-devices` shows the pad; put its
      ID in `tools/keypad/keymap.txt`.
- [ ] Each of the 16 keys does what its label says, whichever window has
      focus.
- [ ] The pad no longer types into other windows, and a normal keyboard
      still does.
