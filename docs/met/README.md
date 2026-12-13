# ARSandboxWX

A fork of Oliver Kreylos's Augmented Reality Sandbox (SARndbox 5.1) that
adds a meteorology mode. The sand is read as a 500 hPa height field or a
sea-level pressure field; the sandbox draws smoothed contours, computes
wind from the slope of the sand with adjustable Coriolis and friction,
plots wind barbs, and shades vorticity or convergence. The original
topography mode, with its water simulation, is unchanged.

Licensed under the GNU General Public License, version 2, like the
original. See `COPYING` and `docs/met/CREDITS.md`.

**Status:** work in progress. Everything here has been checked against
synthetic input on a development machine only. It has not yet been run
with a Kinect, sand, a projector, or on the target computer. See
`docs/met/HARDWARE-CHECKLIST.md`.

## Building

`./install.sh` in the repository root installs the packages, builds Vrui,
the Kinect package, and the sandbox, and is described step by step in
`INSTALL.md`. The fork itself builds the same way as the original,
against the same Vrui and Kinect packages:

    make VRUI_MAKEDIR=<Vrui build system location>

Versions the fork starts from:

| Package | Version | Upstream commit |
| --- | --- | --- |
| Vrui | 14.1, build 001 | `c24c99776581e9d4c5eec86a448c5fc0f00ce23e` |
| Kinect | 5.1 | `fe8d8e0d635c288abb2b2529c6df3cf35f76ef54` |
| ARSandbox | 5.1 | `ee021ca709fed7504fe4e93a2df49ab55b33b194` |

Built and run on Linux Mint 22.3 (Cinnamon), kernel 7.0.0-44, g++ 13,
NVIDIA driver 580.196.07. The system packages needed are listed at the
top of `install.sh`.

## Running

    scripts/run-met-sandbox.sh -met -fpv

starts the sandbox in meteorology mode with its control pipe and status
file where the keypad daemon and control panel expect them
(`$XDG_RUNTIME_DIR/met-sandbox/`). All of SARndbox's own options still
work. New options:

| Option | Meaning |
| --- | --- |
| `-met` | Start in meteorology mode |
| `-synth <field>` | Use a synthetic camera looking at an analytic sand surface, with its own box layout; no camera or sand needed |

To try it with no hardware at all:

    scripts/run-met-sandbox.sh -met -synth "low:-15,0,6,25;high:25,5,4,20" \
        -fpv Met/SyntheticProjectorMatrix.dat

A synthetic field is a list of features separated by semicolons, with
positions and sizes in cm from the box center:

| Feature | Meaning |
| --- | --- |
| `flat` | Level sand |
| `low:x,y,A,L` | Bowl-shaped low, depth A, radius L |
| `high:x,y,A,L` | The same bowl turned upside down |
| `gauss:x,y,A,s` | Gaussian bump of height A (negative for a hollow), standard deviation s |
| `tilt:gx,gy` | Plane with slope gx, gy in cm per cm |

## Commands

The keypad daemon, the control panel, and scripts all send the same text
commands, one per line, to the control pipe (`-cp <pipe>`). The stock
commands (`colorMap`, `rainStrength`, `contourLineSpacing`, ...) still
work. Switches take `on`, `off`, or `toggle`; with no argument they
toggle.

| Command | Does |
| --- | --- |
| `mode met\|topo\|toggle` | Meteorology or topography mode |
| `coriolis <switch>` | Coriolis on or off; off sends the flow straight into lows |
| `hemisphere` | Jumps to the same latitude in the other hemisphere |
| `latitude <degrees>\|up\|down` | Signed latitude, -90 to 90, in 5 degree steps straight through the equator. Stepping switches Coriolis on |
| `friction <switch>` | Friction on or off. It acts only at the surface: aloft the switch changes nothing, and the legend says so |
| `balance geostrophic\|gradient\|toggle` | The wind balance. Gradient wind adds the centrifugal force of curved flow: slower than geostrophic around lows, faster around highs |
| `preset upper\|lower\|surface\|toggle\|next` | What the sand represents: the upper level (300 hPa height), the lower level (850 hPa height), or the surface (sea-level pressure). `toggle` goes between the upper level and the surface; `next` steps through all three, top down |
| `windSymbols barbs\|arrows\|toggle` | Draw the wind as barbs, or as arrows centered on each point whose length grows with the wind |
| `temperature off\|gradient\|front\|next` | A fixed temperature field, drawn as dashed, labeled isotherms: colder to the north, either evenly or across a front |
| `advection <switch>` | Shade temperature advection, in degrees C per day, for the wind as plotted; red is warming. It uses the overlay |
| `vorticityAdvection <switch>` | Shade vorticity advection, in 1e-9 per second squared, for the wind as plotted: orange where cyclonic vorticity is arriving, blue where it is leaving, in either hemisphere. The box sits at one latitude, so there is no planetary vorticity to advect. It uses the overlay |
| `probe on\|off\|toggle`, `probe <x> <y>`, `probe left\|right\|up\|down` | The point readout: a marker on the sand with the height or pressure, the wind (direction it blows from, to 10 degrees, and speed to 5 kt), and the vorticity (cyclonic positive, 1e-5/s) at that point. `<x> <y>` place it by percent of the box from the west and south walls; the four directions move it a step. The panel shows the same numbers |
| `advectionExercise` | Sets up the exercise in one step: 850 hPa, the temperature gradient, advection shaded, color fill off |
| `shading height\|speed\|toggle` | What the color fill shows: the field itself, or wind speed from 0 to `speedFillMax` kt |
| `colors next\|<name>` | The colormap key for both modes: steps the fill colormaps in meteorology mode and the elevation colormaps (`topoColormaps` in `SARndbox.cfg`) in topography mode |
| `frictionAngle <degrees>\|up\|down` | Cross-contour angle, 0 to 85, in 5 degree steps. Stepping switches friction on |
| `fill`, `contours`, `barbs`, `markers`, `labels`, `legend`, `frameTime` `<switch>` | Layers |
| `vorticity <switch>`, `convergence <switch>` | The shaded overlay. They share one overlay, so switching one on switches the other off |
| `scalePerCm <value>\|up\|down` | How many meters (or hPa) one cm of sand stands for, on the current level. Smaller makes every wind gentler and puts fewer contours on the same sand; the relation stays linear. `up` and `down` step by a twelfth of the configured value (4 m at the upper level). Limited to a quarter of and three times the configured value. Refused while a challenge target is loaded, since a target and its handout carry their own scale |
| `convergenceColors next\|<name>` | Switch the convergence overlay among the diverging colormaps in `overlayColormaps` (balance, delta, fusion, prinsenvlag), to compare them on the sand |
| `metContourInterval <value>\|next` | Contour interval; `next` steps through half, one, and two times the preset's default |
| `metColormap <name>\|next` | Fill colormap. Limited to one change a second, and cross-faded |
| `fillRange <low> <high>` | Field values at the two ends of the fill colormap |
| `smoothing <km> <km>` | Smoothing widths for contours and wind, and for vorticity and convergence |
| `barbSpacing <km>` | Distance between wind barbs |
| `labels off\|small\|large\|next` | Contour and isotherm labels: off, or one of two sizes (1.4 and 1.9 cm of sand); `next` steps through the three |
| `reset` | Back to the defaults, keeping the mode and preset: the saved ones if there are any, otherwise the configured ones |
| `saveDefaults` | Save the current settings as the ones the sandbox starts with and `reset` returns to. Refused during a lesson (a challenge target loaded, or the temperature field on) |
| `restoreDefaults` | Forget the saved settings and go back to `SARndbox.cfg` |
| `pause [on\|off]` | Freeze or release the sand reading |
| `seaLevel <cm>\|up\|down` | Topography mode: where the elevation colors put sea level, in cm relative to level sand. Stock puts it at level sand, which turns every valley blue; the start-up value is `seaLevel` in `SARndbox.cfg` (-3). Water still pools wherever the sand is low |
| `waterStepInterval <n> [<safety>]` | Measure the water simulation's largest stable step size only on every n-th step of a frame, reusing it times the safety factor in between. 1 is stock; the start-up values are in `SARndbox.cfg` (16 and 0.9) |
| `waterCompare <n> <safety>` | Run the same rain-and-run-off scenario with stock stepping and with the given interval, from the same dry start, and print step counts, times, and how far the water depths differ. The picture freezes for a few seconds and the box is left dry. Use `pause on` first so the sand cannot change in between |
| `waterStats [on\|off]` | Time the water simulation and print a summary to the terminal every second: steps and milliseconds per frame, and how often it fell behind. Timing slows the frame a little, so it is off by default |
| `waterColor stock\|default\|blue\|ocean\|lava\|toxic\|next` | Topography mode: the liquid the water is drawn as. The start-up choice is `waterColor` in `SARndbox.cfg` |
| `rain [on\|off\|toggle\|<seconds>]`, `drain [...]` | Topography mode: rain on, or drain, the whole box, as the stock Manage Water tool does. Both switch themselves off after 30 s, or after the given time, so a front end that dies cannot flood the box |
| `screenshot <file.png>` | Save the rendered frame |
| `record <prefix>`, `record stop` | Record raw depth frames to `<prefix>.depth` (with a `<prefix>.color` stub); replay with `-f <prefix>` |
| `synth <field>` | Replace the synthetic sand surface (with `-synth` only) |
| `statusFile <file>` | File the sandbox rewrites whenever a setting changes |
| `challenge load <name or path>` | Load a target. A bare name is looked up as `<name>.mst` in `etc/Met/Targets`. The surface dips to dark and comes back with the target's preset, vertical mapping, value range, and colormap |
| `challenge style simple\|full\|toggle` | How the score is worded on the sand: the numbers, or a rating from 1 to 5 with a few words, for younger groups. The rating needs the sand within 1, 1.5, 2.5, or 4 cm of the target and a shape match of at least 0.9, 0.8, 0.6, or 0.3 for 5, 4, 3, or 2. These limits are a first guess: nobody has yet measured what a careful build reaches on real sand |
| `challenge start` | Begin a round: hide the target's contours, the difference map, and the score |
| `challenge hint <switch>`, `challenge reveal <switch>` | The target's contours, dashed with a light casing, over the sand's own solid ones. Both names switch the same layer |
| `challenge score`, `challenge score off` | Score the sand as it is now and project the result along the north wall; hide it again |
| `challenge difference off\|height\|vorticity\|next` | Shaded map of sand minus target. It uses the overlay, so it replaces vorticity or convergence while on |
| `challenge clear` | Unload the target and return to the configured presets |

The status file has one `key value` line per setting, and is how the
control panel reads the current state back.

## Settings

Every setting is in the `Met` section of `etc/SARndbox.cfg`, with a
comment. The values shown there are the built-in defaults. Distances are
in km of map distance; the box's long side stands for `mapWidth` km.

### Saved defaults

The control panel's System section has **Save current settings as
default** and **Restore original defaults**, so nobody has to edit a
file to make the sandbox start the way they like.

- **What is saved:** the preset, wind balance, Coriolis, latitude,
  friction, every layer, label size, shading, colormaps (the
  convergence overlay's included), contour intervals, the vertical
  scale of each level, value ranges, smoothing, barb spacing, and for topography
  mode the liquid, sea level, and elevation colors.
- **What is not:** whether the sandbox starts in topography or
  meteorology mode. That stays in `SARndbox.cfg` (`startInMetMode`) and
  on the command line (`-met`).
- **Not during a lesson.** With a challenge target loaded or the
  temperature field on, saving is refused, so a lesson's setup cannot
  become the start-up state by accident.
- **Where:** `~/.config/met-sandbox/defaults.txt`, a short text file in
  the user's own folder, so it survives a software update. Deleting it
  does the same as Restore original defaults.

## Slower computers

Meteorology mode is light: the fields are computed on the CPU on a
160x120 grid. Topography mode's water simulation is the heavy part, and
three settings in `etc/SARndbox.cfg` trade its cost against quality:

| Setting | Default | Effect |
| --- | --- | --- |
| `waterTableSize` (or `-wts` on the command line) | (640, 480) | The water grid. Cost falls steeply with size, since a smaller grid has fewer cells and also needs fewer steps per frame. On an RTX 3060, (480, 360) took about half the time and (320, 240) about a quarter, with coarser water |
| `waterStepInterval` in section `Met` | 16 | How often the simulation re-measures its stable step size. 16 is about 1.3 times faster than stock (1) at the default grid and up to 1.8 times at smaller ones, with the same water to within 0.01 cm |
| `waterMaxSteps` | 30 | Most simulation steps per frame. "Ran out of time" in the terminal means deep water hit this limit and ran in slow motion for a frame |

To see what a setting does on a given machine, start the sandbox, send
`waterStats on`, make it rain, and read the per-second summary in the
terminal: steps and milliseconds per frame, and how many frames fell
behind. `waterCompare 16 0.9` checks that the faster stepping gives the
same water on that machine. None of this has been measured on anything
slower than an RTX 3060.

## How it works

- **Fields are computed on the CPU.** A background thread resamples each
  filtered depth frame onto a grid aligned with the box (160 cells along
  the long side by default), converts sand height to field units,
  smooths it at two widths, and takes the gradient and one curvature
  field. The physics is plain C++ in `Met/MetFields.cpp`, with no
  dependencies, and is unit-tested against analytic answers.
- **The GPU draws them.** `share/Shaders/MetSurfaceShader.fs` colors the
  sand surface from two small textures: color fill tied to fixed
  physical values, the overlay, and antialiased contour lines. Barbs,
  letters, labels, and the legend are plain lines and text.
- **Controls are instant.** Wind is the stored gradient, rotated and
  scaled by the Coriolis parameter f and the friction coefficient r;
  vorticity and convergence are the stored curvature times a constant.
  Changing latitude, hemisphere, or friction recomputes only the barbs.
- **Stock code is nearly untouched.** Changes to stock files are confined
  to `Sandbox.cpp`, `Sandbox.h`, the makefile, and `SARndbox.cfg`, and
  every one is marked `ARSandboxWX`. With meteorology mode off, the
  topography path runs as the stock code does.

### Wind balance

**Geostrophic, with friction at the surface.** Steady balance of
pressure gradient force G, Coriolis, and linear friction:
`V = (r G - f k x G) / (f^2 + r^2)`. Speed is `|G| / sqrt(f^2 + r^2)`,
and the wind crosses contours toward lower values at `arctan(r / f)`.
`c` in G is g for the upper-air preset and 1/rho for the surface preset.

**Friction is felt only near the ground.** Each level says whether
friction acts there: yes at the surface, no at the upper and lower
levels. Aloft the friction switch still toggles, and the sand shows
"Friction ON: no effect at this level", but nothing else changes.

**Coriolis off** turns the wind to blow straight toward lower heights
and leaves its speed as it was with Coriolis on at that latitude.
Coriolis changes the wind's direction, not its speed; in reality the air
would then keep accelerating, which the sandbox does not show.

**Near the Equator** (below about 15 degrees) Coriolis is too weak to
balance the pressure gradient. Speeds are held at their 15 degree value,
the wind crosses the contours, and the legend says that switching
Coriolis changes little there.

**Gradient wind** (`balance gradient`) keeps the direction and scales
the speed by `2 / (1 + sqrt(1 + x))`, with `x = 4 c T / f^2` and T the
field's second derivative along its own contour (contour curvature
times gradient magnitude, positive around lows). That is the solution
of `K V^2 + |f| V = |f| Vg` that tends to Vg for straight flow: winds
are subgeostrophic around lows and supergeostrophic around highs, up to
twice geostrophic at `x = -1`. Past that a high is curved too tightly
for any balanced wind. Sand ridges often are: such areas are hatched,
get no barbs, and the legend says "no balanced wind, the high is too
sharp". Flattening the high clears the hatching, which is the lesson.
With Coriolis off there is no adjustment.

**Vorticity** is geostrophic, `f c lap / (f^2 + r^2)` with `lap` the
Laplacian of the more strongly smoothed field, and is labeled so even
when gradient wind is selected. It is shaded as cyclonic (positive) or
anticyclonic, so lows have the same color in both hemispheres.

**Convergence** is the negative divergence of the wind as plotted,
taken by finite differences from the more strongly smoothed field. So:

- geostrophic wind aloft shows none, which is the point;
- gradient wind aloft converges upstream of a trough and diverges
  downstream of it;
- at the surface, friction turns the wind into lows, and convergence
  there is `r c lap / (f^2 + r^2)` plus the gradient wind's share.

It is shaded only, with no zero line, and left blank in and next to
areas with no balanced wind.

### Levels

| Level | Sand is | Level sand | Per cm of sand | Contours |
| --- | --- | --- | --- | --- |
| Upper level | 300 hPa height | 9120 m | 48 m | 60 m |
| Lower level | 850 hPa height | 1500 m | 15 m | 30 m |
| Surface | Sea-level pressure | 1000 hPa | 3.2 hPa | 4 hPa |

The upper level is 300 hPa because both vorticity and divergence belong
at jet level. 500 hPa is still there: set `upperLevel 500` and the 500
hPa values in `SARndbox.cfg` (the comment there lists them), and make
challenge targets with `--preset upper500`. A target file carries its
own level, so a 500 hPa target loads correctly either way.

### Temperature advection exercise

Students build the 850 hPa height pattern; the temperature field is
given and does not move. The sandbox shades `-V . grad(T)` for the wind
as plotted: build a trough, and air behind it comes from the north and
cools while air ahead of it comes from the south and warms; flatten the
sand, and the wind runs along the isotherms and the shading fades.

- The dashed isotherms are fixed in place. The shading is the advection
  at this instant, not a forecast; nothing is carried along.
- **Friction is assumed to have no effect at 850 hPa.** In the real
  atmosphere it can reach that level in places. Here the friction switch
  does nothing at 850 hPa, exactly as at 500 hPa, so it is not a
  question students have to settle during the exercise.
- 850 hPa heights use 15 m per cm of sand around 1500 m, with contours
  every 30 m. On the recorded trough and ridge that gives winds of 10 to
  25 kt and advection up to about 15 degrees C per day across the
  default gradient of 8 degrees C per 1000 km.

### Scales

At the upper level, level sand is 9120 m and each cm of sand is 48 m,
so the floor of the box this was developed on (10 cm down) is 8640 m
and a 10 cm pile is 9600 m; the color fill runs from 8640 to 9600 m. The box's long side is
3000 km. On recordings of that box at 45 degrees latitude, geostrophic
winds came out as follows:

| Sand | Median | Strongest |
| --- | --- | --- |
| Flattened by hand (0.5 cm standard deviation) | 13 kt | 40 kt |
| A trough and ridge | 63 kt | 132 kt |
| The steepest hole and pile the box allows | | 195 kt |

All of these scale together: a smaller `upperAirScale` lowers every
wind by the same factor. Sand flattened by hand still gives 10 to 15 kt,
because half a cm of sand is 24 m of height.

## Challenge mode

Students get a printed map and build it in sand; the sandbox scores the
result and can then show the target.

**Making a challenge** (development machine, `tools/challenge/make_target.py`):

    # An idealized pattern; positions in km east and north of the box center
    tools/challenge/make_target.py etc/Met/Targets/cutoff --name "Cut-off low" \
        --feature low:-400,0,240,350 --feature ridge:700,0,120,300,900,0 \
        --gradient 0,-60

    # A GFS analysis already on disk, or fetched from the public AWS archive
    tools/challenge/make_target.py etc/Met/Targets/jan15 --gfs gfs.t12z.pgrb2.0p25.anl --center 45,-95
    tools/challenge/make_target.py etc/Met/Targets/jan15 --gfs-time 2026-01-15T12 --center 45,-95

    # Ready-made lesson patterns: tilted troughs, foldover and bent-back ridges
    tools/challenge/make_target.py --lesson list
    tools/challenge/make_target.py etc/Met/Targets/lesson --lesson all

It writes `<prefix>.mst`, the target file for the sandbox, and three
letter-size PDFs: `-contours` (the default handout), `-color`, and
`-key` (the answer key, with the target's vorticity). `--help` lists
every option; `--preset surface` makes a sea-level pressure target and
`--large-print` a large-print map.

- **Lesson patterns.** `--lesson` builds one of five ready-made 500 hPa
  patterns on a westerly current: a neutral, a positively tilted
  (axis northeast to southwest), and a negatively tilted (northwest to
  southeast) trough, a foldover ridge (its northern end curls east over
  a low), and a bent-back ridge (its mirror image, curling west). They
  are in `etc/Met/Targets` as `lesson-*`, each with its handout and
  answer key. The two ridge shapes are one reading of those names;
  change `LESSONS` near the top of the script if yours differ.
- **Curved features.** A trough or ridge takes an optional seventh
  number, the bend: its axis becomes an arc turning by that many
  degrees, clockwise positive, from one end to the other.
- **Idealized patterns are centered on level sand,** so what is dug out
  is exactly what gets piled up.
- **Sand limits.** The script reports the deepest dig and highest ridge
  each target needs, and stops if they exceed `--max-dig` (default 10 cm)
  or `--max-ridge` (default 12 cm). On the box this was developed on,
  the floor is 10.2 cm below level sand and the tallest pile reached
  15.9 cm. `--rescale` shrinks the pattern to
  fit instead and says by how much. Set the two limits to the real box.
- **Sand is conserved.** Level sand stands for the target's own average,
  rounded to a contour, and that value is printed on the map. A fixed
  `--ref-value` far from the average gets a warning that sand would have
  to be added or removed.
- **Map projection for GFS targets:** azimuthal equidistant about the box
  center, north up, so distances and directions from the center are
  true.
- **Print scale.** The box is printed at the largest simple fraction
  that fits the page: 1/5 for a 100 cm by 75 cm box on letter paper,
  stated on the map with a 500 km scale bar. Print at 100%, not "fit to
  page".
- **Tested with real data once each:** the 500 hPa height and sea-level
  pressure analyses for 28 November 2026 12Z, fetched from the AWS
  archive (about 1 MB per field). The values at the box center matched
  the files' own values at that point to 0.2 m and 0.02 hPa. The
  regridding is also tested with a synthetic latitude-longitude file.
- **Answer key vorticity** uses the sandbox's default friction for the
  preset: off for upper air, a 30 degree cross-contour angle for
  surface. `--friction-angle` changes it.

**Running a round:** load the target from the control panel's Challenge
section (or `challenge load`), press Start, let students build, then
Score. Reveal shows the target's contours dashed; the difference maps
shade sand minus target for height or for vorticity.

**Scores** compare the sand with the target over the box interior, with
the border band left out and both smoothed the same way:

| Score | Meaning |
| --- | --- |
| Height: too high / too low | Mean of sand minus target, in cm of sand |
| Height: off by | Root-mean-square difference after removing that mean, in cm of sand |
| Height: shape match | Correlation of the two fields after each one's overall tilt is taken out, 1 for the same shape. Without that step a map's background slope dominates: a plain slope scored 0.84 against a trough on that slope, and now scores 0.03 |
| Trough or ridge axis | Angle between the axis of the sand's main trough (or ridge) and the target's, and how far apart their centers are. A positively tilted trough built for a negatively tilted target reads about 70 degrees off |
| Vorticity: off by | Root-mean-square difference in 10⁻⁵ s⁻¹ |
| Vorticity: match | Correlation of the two vorticity fields |

A low in the right place that is too wide and shallow keeps a good
height match and loses on vorticity; that is the intended lesson. The
sandbox scores its most recent filtered frame: the stock depth filter
holds the last steady value wherever hands are in the way.
`Met/tests/ScoreTarget` scores a target against another target or a
synthetic surface from the command line, with no sandbox running.

The target file format is documented in `Met/Challenge.h`.
Every change made from the keypad or panel shows as a short notice on
the sand for a few seconds ("Friction ON: no effect at this level"), so
everyone at the box can see what a key press did. This holds in
topography mode too: rain and drain on and off (also when they switch
themselves off), the liquid, the elevation colors, sea level, freezing
the sand reading, reset, and the change of mode itself.

`etc/Met/Targets` holds four ready-made examples: `example-low-and-high`
(idealized), and `example-gfs-300-2026-11-28`, `example-gfs-2026-11-28`,
and `example-gfs-slp-2026-11-28` (the real 300 hPa, 500 hPa, and
sea-level pressure analyses over central North America for one time;
GFS data are in the public domain).

## Colormaps

The sandbox reads plain `value R G B` files and has no Python
dependency. The shipped set is listed in `tools/colormaps/catalog.txt`:

| Layer | Maps | Where |
| --- | --- | --- |
| Height or pressure | viridis (default), cividis, plasma, sarndbox-height, gray | `etc/Met/Colormaps`, cycled by `metColormap next` in the order of `fillColormaps` in `SARndbox.cfg` |
| Vorticity | balance: blue to red, cyclonic red | `etc/Met/Colormaps`, chosen by `vorticityColormap` |
| Convergence | delta (its middle 40%): blue to green, converging green | chosen by `convergenceColormap`, and switched while running with `convergenceColors` |
| Temperature advection | fusion (reversed): blue to orange-red, warming red | chosen by `advectionColormap` |
| Challenge difference maps | prinsenvlag (reversed): light blue to orange, sand too high orange | chosen by `differenceColormap` |
| Topography | topo (sea and land); land-plasma, land-terrain, and land-viridis (land only, so blue on the sand can only be water); plus the stock `etc/HeightColorMap.cpt` | `etc/Met/TopoColormaps`, loaded with the stock command `colorMap Met/TopoColormaps/land-plasma.cpt` or from the control panel |

Stock SARndbox colors the sand in topography mode only when started
with `-uhm`; without it the sand is white with contour lines.

To change the set, edit the catalog and run, with a Python that has
matplotlib, cmocean, and cmasher:

    python3 tools/colormaps/make_colormaps.py

Every map is checked first under simulated protanopia, deuteranopia,
and tritanopia (Machado et al. 2009), and a failing map is not written.
The limits are CIE76 color differences of at least 25 between the two
ends, 20 between the center and each end, and, for diverging and
land-and-sea maps, 25 between the points halfway out on each side. The
limits are a judgment call and the check is a simulation, not a test
with viewers. Each overlay has its own map so that a vorticity map
cannot be taken for a convergence map. The choice is narrow: of the 21
diverging maps in cmocean and cmasher, only balance, fusion,
prinsenvlag, and the middle of delta pass, and every one of them has
blue on one side, because blue against a warm color is what survives
red-green color blindness. Green against purple or pink (curl, tarn,
waterlily, viola, holly) fails. Of the maps the build spec names, cmocean's curl fails:
both its ends are near black (a difference of 6 for a protan viewer).
`land-terrain` also fails: for a deutan viewer its valley green and its
mid-level tan differ by only 4. It is shipped because it was asked for,
marked `ship-unchecked` in the catalog, and is never a default.

turbo and RdBu, which the build spec also names, are left out: both
carry Apache-style licenses, and balance covers the blue-to-red role.

## Tools

| Tool | Purpose |
| --- | --- |
| `tools/keypad/met_keypad.py` | Keypad daemon. Reads a USB number pad through python3-evdev, claims it exclusively, and sends the commands in `tools/keypad/keymap.txt` |
| `tools/panel/met_panel.py` | Control panel (Python, GTK 3). A separate program; closing or killing it never stops the sandbox |
| `tools/challenge/make_target.py` | Development machine only. Makes a challenge target file and its printable maps |
| `Met/tests/ScoreTarget` | Scores a target against another target or a synthetic surface, with no sandbox running |
| `tools/keypad/setup_keymap.py` | Sets up any keypad or macro pad that Linux sees as a keyboard: press a key on the pad, then press the key you want for each of the sandbox's 30 functions, or skip it. Writes `~/.config/met-sandbox/keymap.txt`, which the keypad daemon then uses in place of the shipped map. Not for picture-key pads that only talk to their maker's software |
| `tools/macropad/met_pad.py` | Daemon for a macro pad with 15 picture keys and 3 plain buttons. Shows a meteorology page or a topography page of pictures, following the sandbox's mode; each picture follows its setting. Keys and pictures are set in `tools/macropad/layout.txt`. A key marked `hold <seconds>` there (rain, drain) works only while held, for at most that long. Written for the Stream Dock M18 (USB `5548:1000`; `tools/macropad/streamdock.py`), and needs the rule `tools/macropad/70-met-sandbox-pad.rules`, which the installer installs. Started by `scripts/start-all.sh`; it waits for a pad and survives unplugging. While no sandbox is running, the keys show one picture across the pad: the built-in one, or your own if you save an image as `~/.config/met-sandbox/pad-idle.png` (or name one with `--idle-picture`). The light strip's color for each mode is set by the `light` lines in the layout file; `--light-brightness <0-100>` sets how bright. `--test` numbers the keys and prints each press, `--brightness <0-100>` sets the picture brightness, `--preview <file.png>` draws the pad as it would look with no pad, and `--press <key>` sends a key's command |
| `tools/macropad/make_icons.py` | Development machine only. Draws the pad's 54 pictures into `etc/Met/PadIcons` |
| `tools/colormaps/make_colormaps.py` | Development machine only. Exports the maps listed in `tools/colormaps/catalog.txt` from matplotlib, cmocean, and cmasher into `etc/Met/Colormaps` and `etc/Met/TopoColormaps`, after the color-vision check |
| `tools/colormaps/cvd.py` | The color-vision check on its own, for any `value R G B` colormap file. Standard library only |
| `bin/MakeSyntheticFrames` | Writes an analytic sand surface as `.depth`/`.color` files that an unmodified SARndbox plays back with `-f` |

## Tests

    make -C Met/tests test          # CPU physics, needs only a C++ compiler
    python3 tools/keypad/test_keymap.py
    python3 tools/colormaps/test_colormaps.py   # color-vision check and shipped maps
    python3 tools/challenge/test_make_target.py # target prep; needs numpy and matplotlib

All four run under GitHub Actions on every commit
(`.github/workflows/met-tests.yml`).
