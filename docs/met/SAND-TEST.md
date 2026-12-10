# Sand test sheet

For the next session at the box. About 30 minutes. Everything here was
checked on recordings of real sand, but nobody has looked at it on the
sand itself. Photos are the most useful record.

Start as in `DEMO.md`:

    scripts/run-met-sandbox.sh --projector -met -uhm
    python3 tools/panel/met_panel.py

Keys work while the panel window is in front. Build one low and one
high before step 1.

| # | Do | Look for | Result |
| --- | --- | --- | --- |
| 1 | Press any key, such as **O** twice | A notice on the sand below the far wall for about 4 seconds. Readable from the near side? Too small, too large, in the way? | ☐ |
| 2 | **Y** | Wind as arrows, centered on their points, longer where the contours are packed. Readable? Press **Y** again for barbs | ☐ |
| 3 | **V** | Vorticity: red in the low, blue in the high, with a dashed zero line. **V** again to switch off | ☐ |
| 4 | **A** (gradient wind), then **N** | Convergence: blue and green. This is the palest of the overlays. Can the two colors be told apart on sand? | ☐ |
| 5 | Panel, Display: **Next convergence colors**, up to four times | The same field in balance, delta, fusion, prinsenvlag. Which reads best? Leave it on that one | Best: ______ |
| 6 | Pile one high as sharp as the sand allows | Hatching over the peak, no barbs inside it, and the legend line "Hatched: no balanced wind". Flatten it and the hatching goes | ☐ |
| 7 | **N** off, **A** back to geostrophic. Flatten all the sand by hand | Barb speeds over level sand (about 13 kt on the recording) | ______ kt |
| 8 | Panel, Display: step **Vertical scale** down from 48: 44, 40, 36, 32 | The notice says "1 cm of sand is 44 m". At which value does flat sand calm down to 5 to 10 kt? | ______ m |
| 9 | At that value, build the steepest low you can | Strongest barb. Is it still a jet (100 kt or more)? Choose the scale to keep; **Save current settings as default** keeps it | Keep: ______ m |
| 10 | Panel, Temperature advection: **Set up the exercise**, then build a trough | Blue and orange-red shading, different from steps 3 and 4. Then **0** and pick the upper level | ☐ |
| 11 | Panel, Challenge: **Load target...** `lesson-neutral-trough.mst` | Dashed target contours with dark-on-white labels, and one thicker dashed line for level sand. Easy to tell from the sand's own solid contours? | ☐ |
| 12 | **Start**, build the trough from the printed handout (or tick **Show the target's contours** for a hint), then **S** | The score along the far wall. Write it down: nothing says yet what a good score on real sand is | Height off by ____ cm, shape ____, axis ____ deg, ____ cm |
| 13 | Challenge: difference map **Height** | Light blue where the sand is too low, orange where too high. A fourth look, unlike steps 3, 4, and 10? | ☐ |
| 14 | Change **Vertical scale** while the target is still loaded, then **Clear** | The notice "Scale not changed: the challenge target sets it" | ☐ |
| 15 | **M** for topography mode | A notice "Topography mode" over the elevation colors | ☐ |
| 16 | **Rain for 10 s**, change **Liquid**, **K**, move **Sea level**, **Z** twice | A notice for each, readable over water and over the land colors. "Rain OFF" appears by itself when the rain stops | ☐ |
| 17 | Upper level, build a trough, press **U** | Vorticity advection: orange downstream of the trough, blue upstream. Is the shading too strong or too weak (range is `vorticityAdvectionMax`, now 10)? | ☐ |
| 18 | Press **Q**, then move the marker with West / East / North / South in the panel | The readout beside the marker can be read on the sand, and its wind agrees with the nearest barb | ☐ |
| 19 | In a challenge, tick **Simple score**, then **S** | "Match: N of 5" on the far wall. Note the rating a careful build gets, and whether it feels fair: ____ | ☐ |

## Notes

- Step 9's choice is saved for each level separately. To go back, type
  48 in the box, or press **Restore original defaults**.
- A lower scale also puts fewer contours on the same sand. If the map
  looks empty at the scale you keep, **I** steps to a smaller contour interval.
- Handouts made by `make_target.py` state their own scale (how many cm of
  sand each contour is), which is why the scale cannot be
  changed while a target is loaded.

Anything else noticed:

    ____________________________________________________________

    ____________________________________________________________
