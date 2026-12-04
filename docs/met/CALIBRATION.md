# Calibrating the box and the projector

Do this once after the camera or projector is mounted, and again
whenever either one moves. Everything runs from the repository root.

## 0. Camera driver

Linux loads a webcam driver for the Kinect that competes with Vrui for
the camera; with it loaded, about one start in eight got no depth
frames. Blacklist it once:

    echo "blacklist gspca_kinect" | sudo tee /etc/modprobe.d/blacklist-kinect.conf
    sudo rmmod gspca_kinect

The keypad daemon reads the keypad directly, which needs the account
that runs the sandbox to be in the `input` group. Run this once for
that account, then log out and back in:

    sudo usermod -aG input <account name>

Then fetch the camera's factory calibration once per camera:

    <Vrui prefix>/bin/KinectUtil getCalib 0

## 1. Box layout

Flatten the sand, clear the box, and step back.

    bin/GrabDepthFrames 0 -n 150 -raw /tmp/flat.txt
    python3 tools/setup/measure_box.py /tmp/flat.txt
    python3 tools/setup/measure_box.py /tmp/flat.txt --inset 1 --write etc/BoxLayout.txt

The first `measure_box.py` call only reports: the sand's distance and
tilt, the size of the sand area, and how far inside the camera's view
each corner is. Re-aim the camera until all four corners are inside.
The second writes the layout, with each edge moved in 1 cm to keep the
walls out.

- **Which side is near.** The person at the keypad is taken to stand at
  the low-y side of the camera's view. If east ends up on the wrong
  side, pass `--near high-y` (or `low-x`, `high-x`). To find the side,
  draw a mark in the sand and look at the image from
  `bin/GrabDepthFrames 0 -o /tmp/depth.pgm`: its top row is the low-y
  side.
- This replaces the stock steps in RawKinectViewer (base plane, then
  four corners), which still work and write the same file.

## 2. Projector

You need the stock calibration target: a disc (an old CD with white
paper glued on) with two lines crossing at its exact center.

    scripts/calibrate-projector.sh

It opens full-screen on the projector, at the projector's own
resolution. The screen is red while it records the empty sand, then
black with white crosshairs.

1. Keep the keyboard focus on the calibration window: do not click on
   the other screen once it has started.
2. Hold the disc flat (parallel to the level sand) so the crosshairs
   meet at its center. Take your hands away, or hold it from below on a
   stick: anything else above the sand confuses the camera.
3. Check that a green disc appears where the target is. Yellow blobs
   are other objects the camera sees.
4. Press **1** and hold still until the crosshairs move on.
5. Repeat for all 12 points. Vary the height: some points on the sand,
   some 5 to 15 cm above it. A calibration made at one height is poor.
6. To capture a point below the level sand, dig a hole, take everything
   out of the box, press **2**, wait for red to turn black, then
   continue.
7. After the twelfth point the matrix is written to
   `etc/ProjectorMatrix.dat`, and red crosshairs follow the disc. Move
   the disc around: the crosshairs should stay on its center
   everywhere. Capture more points to improve it; the file is rewritten
   after each.
8. Close with Esc.

## 3. Check

    scripts/run-met-sandbox.sh --projector -met -uhm

Colors and contours should sit on the sand features that cause them.
Press a hand into the sand and take it out: the contour should close
around the dent within a second or two.

`etc/BoxLayout.txt` and `etc/ProjectorMatrix.dat` belong to one
installation and are not committed.
