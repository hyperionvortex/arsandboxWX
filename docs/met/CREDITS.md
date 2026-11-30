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

The colormaps currently shipped in `etc/Met/Colormaps` are hand-entered
approximations for development, not exports:

| File | Source | Note |
| --- | --- | --- |
| `viridis-approx.cpt` | Ten key colors approximating matplotlib's viridis | To be replaced by an exact export; viridis is CC0 |
| `bluered-approx.cpt` | Seven key colors of a blue-white-red diverging scheme in the style of ColorBrewer RdBu | To be replaced by an exact export, with its license checked |
| `gray.cpt` | Written for this project | |

No colormap license has been checked for GPL v2 compatibility yet.

## Third-party code

None added by the fork. The stock water shader includes simplex noise
code by Ian McEwan, David Sheets, Stefan Gustavson, and Mark Richardson
under the MIT license.
