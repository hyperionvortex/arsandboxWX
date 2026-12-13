# Demo quick start

For showing the sandbox to a class. Nothing here needs the internet.
The Kinect and projector must be plugged in and switched on before you
start, and the sand should be roughly level to begin with.

Open two terminals. Every command is run from the sandbox folder:

    cd ~/arsandboxWX

## 1. Start the sandbox (terminal 1)

Meteorology mode:

    scripts/run-met-sandbox.sh --projector -met -uhm

Topography mode (the classic sandbox, with water):

    scripts/run-met-sandbox.sh --projector -uhm

Either one opens full-screen on the projector after a few seconds. You
do not need to restart to change modes: the control panel switches
between them while it runs.

**To stop:** press Ctrl+C in terminal 1.

## 2. Open the control panel (terminal 2)

    python3 tools/panel/met_panel.py

It opens on the monitor and connects by itself. The top line says
"Connected to the sandbox". All the keys below work only while the
panel window is in front, so click on it first.

## 3. Meteorology mode

The sand is the upper-level (300 hPa) height surface: hills are highs,
hollows are lows. Contours are every 60 m, the thick one is level sand
(9120 m), and the barbs show the wind that balances the slope. Every key
press shows a short notice on the sand saying what changed.

| Key | Does | Worth showing |
| --- | --- | --- |
| O | Coriolis on / off | Off: wind blows straight into the low, at the same speed. On: it turns and follows the contours |
| E | Other hemisphere | Circulation around a low reverses |
| R | Friction on / off | At the surface (press P first): wind spirals in across the contours. At the upper level: nothing changes, and the sand says "no effect at this level" |
| A | Geostrophic / gradient wind | Gradient: slower around lows, faster around highs. A high that is too sharp is hatched: no balanced wind exists there, so flatten it |
| Y | Wind as barbs / arrows | Arrows for groups that have not learned barbs |
| W | Shade height / wind speed | Wind speed lights up where the contours are packed |
| P | Upper level / Surface | Switches to sea-level pressure in hPa, contours every 4 |
| V | Vorticity shading | Red where the air spins cyclonically, blue the other way, in either hemisphere |
| N | Convergence shading | Green where the air converges, blue where it diverges. Blank for geostrophic wind aloft. Press A for gradient wind: converging upstream of a trough, diverging downstream. At the surface, friction adds convergence into lows |
| U | Vorticity advection shading | At the upper level: orange downstream of a trough, where cyclonic spin is arriving and air tends to rise; blue upstream |
| Q | Point readout | A marker with the height, wind and vorticity at one point. Move it with the West, East, North, South buttons in the panel |
| B | Wind barbs on / off | |
| H | H and L markers on / off | |
| L | Contour labels: off, small, large | |
| F | Color fill on / off | |
| K | Next colormap | Works in both modes |
| I | Next contour interval | |
| G | Legend on / off | |
| Z | Freeze / release the sand reading | Freeze before pointing at something with your hand |
| 0 | Reset to defaults | |

Latitude and the friction angle have no key: use their number boxes in
the panel's Dynamics section. The Display section has two more: the
vertical scale (how many meters one cm of sand stands for; smaller
gives gentler winds) and **Next convergence colors**. Latitude steps by 5 degrees; negative is
south; near the equator the wind stops following the contours.

A good sequence: build one low and one high, show the barbs circling
them, turn Coriolis off and on (O), flip hemispheres (E), switch
friction on (R) and then convergence (N), then let students reshape the
low and watch the wind speed change with the slope.

## 4. Topography mode

Press **M** in the panel to switch (M again to go back). The surface
dips to dark and returns as elevation colors with contour lines.

Everything here is in the panel's "Topography mode" section:

| Control | Does |
| --- | --- |
| Hold to rain | Rains on the whole box while held |
| Rain for 10 s | The same, timed |
| Hold to drain / Drain for 30 s | Removes water |
| Liquid | Ocean (the start-up choice), Blue, Lava, Toxic, Default (the original sandbox water) |
| Elevation colors, or K | Stock (sea and land), three land-only maps, an ocean chart |
| Sea level | Where the colors put the shoreline, in cm from level sand (default -3) |
| Contour lines, Contour spacing | |

Each of these shows a short notice on the sand, as in meteorology
mode.

**Rain from a hand:** hold one hand flat, fingers spread, 20 to 30 cm
above the sand for a few seconds. It rains underneath.

A good sequence: build a ridge with a valley beside it, rain on the
ridge with a hand, watch the water run to the valley, then switch the
liquid to Lava.

## 5. Temperature advection exercise (optional)

In the panel's "Temperature advection" section, press **Set up the
exercise**. The sand becomes the lower-level (850 hPa) height surface, dashed lines
show a fixed temperature field (cold to the north, labeled along the
left side), and the shading shows temperature advection: orange-red where the
wind is bringing warmer air, blue where it brings colder air.

- Ask students to build a trough and predict where it will warm and
  cool. Cold advection appears behind the trough, warm ahead of it.
- Flatten the sand: the wind runs along the isotherms and the shading
  fades.
- Switch the temperature field to **Front** to concentrate the gradient
  in a band across the middle.
- The isotherms never move: the shading is the advection right now, not
  a forecast.
- Friction does nothing at 850 hPa here. That is an assumption of the
  sandbox, made so the exercise has one less thing to argue about.

Press **0** (reset), then pick the upper level in the Mode section, to
leave the exercise.

## 6. Challenge mode (optional)

In meteorology mode, in the panel's Challenge section:

1. **Load target...** and pick `example-low-and-high.mst`,
   `example-gfs-300-2026-11-28.mst` (a real 300 hPa map; the same day
   at 500 hPa and at the surface is there too), or one of the
   `lesson-*.mst` patterns (tilted troughs, foldover and bent-back
   ridges).
2. **Start**, and let students build it. The printable maps are next to
   the target files in `etc/Met/Targets` (the `-contours.pdf` is the
   handout), if you can print them beforehand.
3. **Score** (or press S). The score appears along the far wall. For
   younger groups, tick **Simple score** first: the sand then shows a
   rating from 1 to 5 instead of the numbers.
4. Tick **Show the target's contours** (or press D) to reveal the
   target as dashed lines, and pick Height or Vorticity for a shaded
   map of where the sand differs.
5. **Clear** when done.

## The macro pad (optional)

With a Stream Dock M18 plugged in, start its daemon in a third terminal
(start at login does this for you):

    python3 tools/macropad/met_pad.py

Each key's picture shows the setting as it is now. The three plain
buttons along the bottom are, left to right: **meteorology mode**,
**topography mode**, **reset**. The light around the pad is blue in
meteorology mode, amber in topography mode, and white while no sandbox
is running.

| Meteorology page | Keys, left to right |
| --- | --- |
| Top row | Coriolis, hemisphere, latitude up, latitude down, friction |
| Middle row | Level, wind balance, barbs or arrows, shade height or speed, next colors |
| Bottom row | Vorticity, convergence, H and L, contour labels, (unused) |

| Topography page | Keys, left to right |
| --- | --- |
| Top row | Rain, drain, liquid, next colors, (unused) |
| Middle row | Sea level up, sea level down |

Rain and drain work only while the key is held, and stop by themselves
after 10 seconds. To change what a key does or shows, edit
`tools/macropad/layout.txt`.

## Making your setup the default

Set the sandbox up the way you want it to start, then press **Save
current settings as default** in the panel's System section. From then
on it starts that way, and **0** (reset) returns to it. **Restore
original defaults** undoes this. Saving is refused while a challenge
target is loaded or the temperature exercise is on.

## If something goes wrong

- **Nothing appears on the projector, or the terminal says "No depth
  frames"**: press Ctrl+C and start it again. Check the Kinect's power
  supply and USB plug.
- **"Interface 0 is already claimed"**: a sandbox is already running.
  Find its terminal and press Ctrl+C there.
- **Colors and contours no longer sit on the sand**: the camera or
  projector has moved. Recalibration takes about ten minutes; see
  `CALIBRATION.md`.
- **A hand or arm held still shows up as a hill**: that is intended.
  Anything that holds still for a moment is treated as terrain.
- **The panel says "Sandbox not found"**: start the sandbox first with
  the command in step 1; the panel connects by itself.
- **Keys do nothing**: click on the panel window so it is in front.
- **Deep water moves in slow motion and the terminal prints "Ran out of
  time"**: harmless. Drain some water.

## What is not finished

Worth saying if students ask: the wall-mounted controls are not set up
yet (everything runs from the panel), and the legend on the sand is
small. The panel shows only the sections for the mode that is running.
