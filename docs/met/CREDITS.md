# Credits

- **Oliver Kreylos** wrote the Augmented Reality Sandbox, the Vrui VR
  toolkit, and the Kinect 3D video package, on which all of this is
  built. Copyright in the original files remains his; their GPL headers
  are unchanged.
- **UC Davis DataLab** maintains the current releases in the `vrui-vr`
  GitHub organization.
- **(name to be added)**, the student whose colormap scripts started
  this project.

## Colormaps

Exported by `tools/colormaps/make_colormaps.py` from the sources below.
The "checked" column says where the license statement was read.

| Map | Source | License | Checked |
| --- | --- | --- | --- |
| `viridis`, `plasma` | matplotlib 3.6.3; by Nathaniel J. Smith, Stefan van der Walt, Eric Firing | CC0 | Not on this machine; as stated by the matplotlib project |
| `cividis` | matplotlib 3.6.3; by Jamie R. Nuñez, Christopher R. Anderton, Ryan S. Renslow | matplotlib license (BSD-style) | Not on this machine |
| `balance`, `topo` | cmocean 4.0.3; by Kristen M. Thyng and others | MIT | Read in the installed package's `LICENSE.txt` |
| `sarndbox-height` | ARSandbox's `etc/HeightColorMap.cpt`, rescaled to 0 to 1 | GPL v2 or later | Part of this program |
| `gray` | Written for this project | GPL v2 or later | |

Held back, not shipped:

| Map | Source | License | Open question |
| --- | --- | --- | --- |
| `turbo` | matplotlib 3.6.3; by Anton Mikhailov, Google | Apache 2.0 | Apache 2.0 is not compatible with GPL v2 alone, only with version 3. ARSandbox is "version 2 or later", so shipping turbo may mean distributing the combination under version 3 |
| `rdbu` | matplotlib 3.6.3; ColorBrewer, by Cynthia Brewer and others | "Apache-style", per matplotlib's source | The same question |

The three "not on this machine" entries and the two open questions need
a check against the upstream license files before release.

## Third-party code

None added by the fork. The stock water shader includes simplex noise
code by Ian McEwan, David Sheets, Stefan Gustavson, and Mark Richardson
under the MIT license.
