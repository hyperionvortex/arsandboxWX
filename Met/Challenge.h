/***********************************************************************
Challenge - Challenge targets: a field for students to build in sand,
read from a target file, and the scores that compare the sand to it.
Copyright (c) 2026 Met Sandbox contributors

This file is part of the Met Sandbox, a fork of the Augmented Reality
Sandbox (SARndbox) by Oliver Kreylos.

The Met Sandbox is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by the
Free Software Foundation; either version 2 of the License, or (at your
option) any later version.

The Met Sandbox is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License along
with the Met Sandbox; if not, write to the Free Software Foundation,
Inc., 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
***********************************************************************/

#ifndef MET_CHALLENGE_INCLUDED
#define MET_CHALLENGE_INCLUDED

#include <string>

#include "MetFields.h"

namespace Met {

/*
Target file format, version 1. A plain text file written by
tools/challenge/make_target.py:

  MetSandboxTarget 1
  <key> <value>           one header line per key, in any order
  ...
  data
  <height> <height> ...   gridSize[1] rows of gridSize[0] numbers

Header keys:
  name <text>             shown in the legend and on the printed map
  preset upper|surface    what the sand represents
  level <hPa>             pressure level of an upper preset (300 if absent)
  refValue <number>       field value at the base plane (m or hPa)
  scalePerCm <number>     field units per cm of sand height
  contourInterval <n>     field units between contours
  mapWidthKm <number>     map distance along the box's long side
  colormap <name>         fill color map used on the printed map
  fillRange <low> <high>  field values at the ends of the fill color map
  orientation <dir>       compass direction at the far long side: north
  source <text>           where the field came from
  gridSize <w> <h>        size of the data grid
  boxSizeCm <w> <h>       inside size of the box the target was made for

The data are sand heights in cm above the base plane, not smoothed. The
first row is the south (near) edge, the first number in a row the west
(left) end. Lines starting with # are comments. Unknown keys are
ignored, so later versions can add keys.
*/

struct Target
	{
	std::string name;
	Preset preset;
	double mapWidthKm;
	std::string colormap;
	bool haveFillRange;
	double fillRange[2];
	std::string orientation;
	std::string source;
	double boxSizeCm[2];
	Grid heightCm; // Sand heights in cm above the base plane
	};

void loadTarget(const char* fileName,Target& target); // Reads a target file; throws std::runtime_error with a message fit to show a user
void resampleGrid(const Grid& source,int newWidth,int newHeight,Grid& result); // Resamples a grid covering the same box onto a different number of cells

/* How well a sand surface matches a target: */

struct Score
	{
	int numCells; // Number of grid cells compared
	double heightBias; // Mean of student minus target, in field units; positive means built too high
	double heightRmse; // Root-mean-square difference after removing the bias, in field units
	double heightCorrelation; // Pattern correlation of the two fields after taking each one's overall tilt out, so a background slope cannot pass for a matching trough
	bool haveFeature; // Whether the target has a trough or ridge to compare, and the sand has one of the same kind
	bool featureIsTrough; // Whether that feature is a trough (or low) rather than a ridge (or high)
	double featureOffset; // Distance in m between the feature's center in the sand and in the target
	bool haveAxis; // Whether the target's feature is long enough to have an axis
	double axisAngleError; // Angle in degrees, 0 to 90, between the feature's axis in the sand and in the target
	bool haveVorticity; // False if there is no vorticity to compare (Coriolis off, or both fields flat)
	double vorticityRmse; // Root-mean-square vorticity difference in 1e-5/s
	double vorticityCorrelation; // Pattern correlation of the two vorticity fields
	};

int simpleRating(const Score& score,double cmPerUnit); // A rating from 1 to 5 for younger groups, from how far off the sand is in cm and how well its shape matches. The limits are a first guess, not yet checked against what careful builders reach on real sand
const char* ratingWords(int rating); // A few encouraging words for a rating
Score calcScore(const Fields& student,const Fields& target,const Preset& preset,const Dynamics& dynamics,int border); // Compares two sets of fields derived with the same preset and smoothing, leaving out a band of the given width in cells along the box walls

}

#endif
