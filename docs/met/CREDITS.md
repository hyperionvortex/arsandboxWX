# Credits

- **Oliver Kreylos** wrote the Augmented Reality Sandbox, the Vrui VR
  toolkit, and the Kinect 3D video package, on which all of this is
  built. Copyright in the original files remains his. The original files
  this fork changed keep their GPL headers, with a line added saying
  that they were modified, when, and for what.
- **UC Davis DataLab** maintains the current releases in the `vrui-vr`
  GitHub organization.

## Colormaps

Exported by `tools/colormaps/make_colormaps.py` from the sources below.
The "checked" column says where the license statement was read.

| Map | Source | License | Checked |
| --- | --- | --- | --- |
| `land-plasma`, `land-viridis` | Parts of matplotlib's plasma and viridis (the upper 60% and 65%) | CC0 | As for viridis and plasma |
| `land-terrain` | The upper 75% of matplotlib 3.6.3's terrain | matplotlib license (BSD-style) | Not on this machine |
| `viridis`, `plasma` | matplotlib 3.6.3; by Nathaniel J. Smith, Stefan van der Walt, Eric Firing | CC0 | Not on this machine; as stated by the matplotlib project |
| `cividis` | matplotlib 3.6.3; by Jamie R. Nuñez, Christopher R. Anderton, Ryan S. Renslow | matplotlib license (BSD-style) | Not on this machine |
| `balance`, `delta`, `topo` | cmocean 4.0.3; by Kristen M. Thyng and others. `delta` is the middle 40% of cmocean's | MIT | Read in the installed package's `LICENSE.txt` |
| `fusion`, `prinsenvlag` | CMasher 1.9.4; by Ellert van der Velden. Both are reversed, and `fusion` drops 8% at each end | BSD 3-Clause | Read in the installed package's `LICENSE` |
| `sarndbox-height` | ARSandbox's `etc/HeightColorMap.cpt`, rescaled to 0 to 1 | GPL v2 or later | Part of this program |
| `gray` | Written for this project | GPL v2 or later | |

turbo and ColorBrewer's RdBu, which the build spec names, are left out:
both carry Apache-style licenses, and cmocean's balance already covers
the blue-to-red role.

The three "not on this machine" entries need a check against the
upstream license files before release.

## Third-party code

None added by the fork. The stock water shader includes simplex noise
code by Ian McEwan, David Sheets, Stefan Gustavson, and Mark Richardson
under the MIT license.

## Macro pad protocol

The Stream Dock M18's USB protocol used by `tools/macropad/streamdock.py`
was taken from the description at
<https://github.com/bidoofgoo/streamdock-m18> (`PROTOCOL.md`), worked out
from the device by its author. No code was copied; our key order and
pictures were then checked on a real M18. One difference found there:
the light strip shows new colors only after a brightness command
follows them.
