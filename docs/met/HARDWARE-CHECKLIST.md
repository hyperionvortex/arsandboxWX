# Hardware checklist

Everything in the fork so far has been checked only against synthetic
input, on the development machine (RTX 3060, driver 580.178.04, Mint
22.3). Claude Code cannot see sand, a projector, or a camera, so each
item below needs a person. Photos of the sand are the most useful reply.

## What has been checked without hardware

- Unit tests: 46 checks of the CPU physics against analytic answers
  (geostrophic speed and direction, cross-contour angle and speed with
  friction, hemisphere reversal, Coriolis off, center vorticity of a
  bowl-shaped low, convergence sign, barb decomposition, markers).
- Screenshots in `docs/met/screenshots/`, taken with the `screenshot`
  command from a synthetic low and high: contours, fill, barbs turning
  the right way in both hemispheres and straight into the low with
  Coriolis off, friction spiralling in, vorticity and convergence signs,
  H and L markers, labels, legend, surface preset, colormap switch.
- A 6 second recording made with `record` replays with `-f`.
- The control panel reads state back from a running sandbox, and killing
  it with `kill -9` leaves the sandbox running.
- Frame time on the RTX 3060 at 1280x720: about 16 to 17 ms, which is
  the display's 60 Hz refresh, so it says nothing about headroom.

## M0: stock stack (needs a Kinect)

- [ ] `KinectUtil list` shows the Kinect v1.
- [ ] `RawKinectViewer` shows live depth.
- [ ] Stock SARndbox runs from the camera. (It runs from synthetic
      recordings: confirmed.)
- [ ] With hands in the box, do the stock contours strobe? Describe or
      film it.
- [ ] Record about 30 s of stock water, rain, and lava animation, for the
      flash-rate measurement.

## M1 to M4: meteorology mode (needs Kinect, sand, projector)

- [ ] After `CalibrateProjector`, do meteorology colors and contours land
      on the sand where they should, including on steep slopes?
- [ ] Is the box the right way round? East should be to the right for
      someone standing at the keypad side. If not, say which way it is;
      a box orientation setting is not written yet.
- [ ] Flat sand sits exactly on the base contour (5520 m or 1000 hPa).
      Does that contour wander distractingly over level sand?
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
- [ ] Can the legend and contour labels be read on sand from the keypad
      side? Their size is `textHeight` in the configuration.
- [ ] Are the barbs readable on sand? Their size and line width are
      `barbLength` and `barbLineWidth`.
- [ ] Record a session of real sand (`record <prefix>`), and copy the
      `.depth` and `.color` files back for replay tests.

## M6: challenge mode (needs sand, projector, a printer)

- [ ] Measure how far below the base plane the sand can be dug and how
      high a ridge is practical, and use them as `--max-dig` and
      `--max-ridge` (the defaults, 8 and 10 cm, are guesses).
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
- [ ] Make a sea-level pressure target from a real GFS file
      (`--preset surface` with `--gfs` or `--gfs-time`). Only 500 hPa
      height has been run against real data.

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
