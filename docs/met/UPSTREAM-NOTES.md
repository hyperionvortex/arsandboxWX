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

## Water simulation cost is per step, not per pixel

Measured on a real box (Kinect v1, RTX 3060, 1600x1200 projector) with
the fork's `waterStats` command, which waits for the graphics card
before and after the simulation loop:

| Water grid | Steps per frame with water | Time per step | Time per frame |
| --- | --- | --- | --- |
| 640x480 (default) | about 20 | 0.44 ms | 8.5 to 10 ms |
| 320x240 | about 10 to 14 | 0.42 ms | 4.9 to 5.7 ms |

A step costs the same at a quarter of the pixels, so on this card the
cost is fixed overhead per step (render target and shader switches, and
the read-back of the step size), and only the number of steps matters.
Skipping the step-size measurement on all but a frame's first step
saved about 12% per step but needed about 25% more steps at a safety
factor of 0.8, so it was not kept. "Ran out of time" means the frame hit
`waterMaxSteps` (30), which happens after a long frame or in deep, fast
water. Not measured on a slower card.

Unregistering the rain function while no hand is raining (the block
upstream has under `#if 0` in `Sandbox::frame`), which lets the water
table skip two of its seven passes per step, made no measurable
difference either (0.42 to 0.45 ms per step) and was not kept. Timing
sections of a step with `glFinish` between them gave 0.06 to 0.09 ms per
pass, evenly spread, with no single slow part. The lever that works is
the number of steps: a 480x360 grid took 5.8 to 6.8 ms per frame where
640x480 took 7.8 to 9.6 ms. Cutting the cost per step would mean doing
more work per pass or per draw call, which is a restructuring of the
solver and has not been attempted.

