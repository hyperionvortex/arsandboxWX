# Notes for upstream

Things found in the stock packages while building the fork on Linux Mint
22.3 (kernel 7.0, g++ 13). None is fixed in the upstream trees here; the
fork works around them.

## Builds cleanly on current Linux

Vrui 14.1, Kinect 5.1, and ARSandbox 5.1 built with no source changes and
no errors. ARSandbox compiles with three unused-variable warnings
(`DepthImageRenderer.cpp:257-258`, `HandExtractor.cpp:573`).

## ARSandbox makefile points at Vrui 14.0

`makefile` sets `VRUI_MAKEDIR = /usr/local/share/Vrui-14.0/make`, but the
current Vrui installs to `Vrui-14.1`, so a plain `make` fails unless
`VRUI_MAKEDIR` is given. `Installation.md` always passes it, so users
following the instructions are not affected. Corrected in the fork.

## Vrui: color streams written by TheoraPacket cannot be read back

`Video/TheoraPacket.h` writes and reads different field sizes on 64-bit
hosts:

- `write()` calls `pipe.write(b_o_s)` and `pipe.write(bytes)`. Both
  members of `ogg_packet` are `long`, so each is written as 8 bytes.
- `read()` reads `b_o_s` as `char` (1 byte) and `bytes` as
  `unsigned int` (4 bytes), and `getWireSize()` counts them that way.

Effect: a `.color` file written by `Kinect::ColorFrameWriter` (and so by
`Kinect::FrameSaver`) cannot be opened by `Kinect::FileFrameSource`; it
fails with "Video::TheoraDecoder::processHeader: Invalid header packet".
Since SARndbox's `-f` option opens the color and depth files together,
a recording made with the stock tools cannot be replayed.

Reproduced with a 20-line program that writes one frame with
`ColorFrameWriter` and reads it with `ColorFrameReader`. The first bytes
of the file show the 8-byte fields:

    80 02 00 00 e0 01 00 00  48 0d 00 00 01 00 00 00
    00 00 00 00 00 00 00 00  ...

Suggested fix, in `TheoraPacket::write`:

    pipe.template write(char(b_o_s));
    pipe.template write(granulepos);
    pipe.template write(packetno);
    pipe.template write((unsigned int)(bytes));

The suggested fix has not been built or tested. The fork avoids the
problem by writing a color file with no frames (header size zero), which
the stock reader accepts.

## Control pipe reads are not line-buffered

`Sandbox::frame` reads up to 1023 bytes and parses them as whole lines,
so a command split across two reads is mis-parsed. The fork keeps the
incomplete last line for the next read.

## `colorMap` command keeps the old map's elevation range

The control pipe's `colorMap` command calls `ElevationColorMap::load`
and nothing else. The texture mapping plane, and the scaling of the
map's range by the scale factor, are calculated only at start-up, so a
map loaded later is stretched over the range of the map it replaced.
Loading a map with keys from -20 to 20 cm over the stock one (-40 to
25 cm) showed level sand as land 4.6 cm high.

The fork repeats the start-up steps after each load: `setScalarRange`
with the scale factor, then `calcTexturePlane` with the height map plane
if one is set, otherwise the base plane. Checked on synthetic input with
the default scale factor only.

## Stock colors and water are pale with Vrui 14.1's default configuration

Vrui 14.1's `Vrui.cfg` sets `useGammaCorrection true`, which gives
windows an sRGB frame buffer. ARSandbox's shaders write colors that are
already sRGB-encoded, so they are encoded twice: the elevation map's
`0 97 71` green is displayed as about `61 174 155`, and water comes out
pale lilac instead of blue. Seen on a real box (Kinect v1, RTX 3060) as
well as in replays.

With `useGammaCorrection false` in a merged configuration file the
elevation colors match `HeightColorMap.cpt` and water is blue again. The
fork's launch scripts do that. Whether upstream intends the paler look
has not been asked.

## Water simulation: the step-size measurement is the avoidable cost

Measured on a real box (Kinect v1 at 640x480, RTX 3060, NVIDIA 580
driver, 1600x1200 projector). A benchmark that ran 3000 simulation steps
in one loop, with parts left out, gave per step at the default 640x480
water grid:

| Part of a step | Time |
| --- | --- |
| Whole stock step | 412 us |
| Step-size reduction passes and read-back | 144 us |
| Second derivative and Runge-Kutta pass | 116 us |
| Rain render and water update passes | 39 us |
| Boundary pass | 4 us |
| One derivative pass alone, no state changes | 46 us |

- **The passes are pixel work.** One derivative pass took 46 us at
  640x480, 11 us at 320x240, and 3 us at 160x120. Switching frame
  buffers added about 10 us, switching shaders nothing measurable.
- **The step-size measurement is a fixed cost.** The ten reduction
  passes and the `glReadPixels` that waits for them took 145 to 175 us
  at every grid size: a third of a step at 640x480, two thirds at
  320x240.

`RungeKutta` steps do not need a fresh measurement each time. The fork
measures on every n-th step of a frame and reuses the result, times a
safety factor, in between (`Sandbox::advanceWater`). With n = 16 and a
factor of 0.9, a scenario of 3 s of rain and 5 s of run-off on real
sand, started from the same dry state and stepped both ways
(`Sandbox::compareWaterStepping`), gave:

| Water grid | Stock stepping | Every 16th step | Faster by | Largest depth difference |
| --- | --- | --- | --- | --- |
| 640x480 | 2475 ms | 1887 ms | 1.31 | 0.007 cm of 5.0 cm |
| 480x360 | 1346 ms | 883 ms | 1.52 | 0.002 cm |
| 320x240 | 778 ms | 439 ms | 1.77 | 0.002 cm |

Total water volume differed by less than 1 part in 100 000. With n = 1
the two runs are identical to the last bit, so the comparison itself
adds no noise.

Things that did not help, and were not kept: unregistering the rain
function while no hand is raining (the block under `#if 0` in
`Sandbox::frame`), and a version of the reuse with a factor of 0.8 and
no periodic re-measurement. "Ran out of time" means a frame hit
`waterMaxSteps` (30): the simulated time left over is dropped, so the
water runs in slow motion for that frame. Not measured on a slower card.
