# Met Sandbox changelog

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
- Unit tests for the CPU physics and the key map, run by GitHub Actions.
- Makefile: default `VRUI_MAKEDIR` corrected from Vrui-14.0 to Vrui-14.1.
