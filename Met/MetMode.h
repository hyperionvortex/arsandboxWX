/***********************************************************************
MetMode - The sandbox's meteorology mode. Treats the sand surface as a
pressure or height field and draws smoothed contours, color fill, wind
barbs, highs and lows, and vorticity or convergence. Fields are computed
on a background CPU thread at low resolution and drawn by a short GPU
shader.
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

#ifndef MET_METMODE_INCLUDED
#define MET_METMODE_INCLUDED

#include <string>
#include <vector>
#include <iostream>
#include <Misc/ConfigurationFile.h>
#include <Threads/Thread.h>
#include <Threads/MutexCond.h>
#include <Threads/TripleBuffer.h>
#include <Geometry/OrthonormalTransformation.h>
#include <GL/gl.h>
#include <GL/GLObject.h>
#include <Kinect/FrameBuffer.h>

#include "../Types.h"
#include "../Shader.h"
#include "MetFields.h"
#include "Challenge.h"

/* Forward declarations: */
class GLFont;
class TextureTracker;
class DepthImageRenderer;

namespace Met {

class MetMode:public GLObject
	{
	/* Embedded classes: */
	public:
	typedef Geometry::OrthonormalTransformation<Scalar,3> ONTransform;
	
	struct State // Everything the keypad, the control panel, or a script can change
		{
		/* Elements: */
		public:
		bool active; // Meteorology mode is shown instead of topography mode
		int preset; // Index of the current preset: 0 upper air, 1 surface
		Preset presets[3]; // 500 hPa height, sea-level pressure, 850 hPa height
		double fillRange[3][2]; // Field values at the two ends of the fill color map, for each preset
		Dynamics dynamics;
		bool fill,contours,barbs,markers,labels,legend,vorticity,convergence,showFrameTime;
		int colormap; // Index of the current fill color map
		int convergenceMap; // Index of the convergence overlay's color map among the overlay color maps
		double sigma1,sigma2; // Smoothing widths in km of map distance
		double barbSpacing; // Distance between wind barbs in km of map distance
		int temperature; // The fixed temperature field drawn as dashed isotherms: 0 none, 1 an even north-south gradient, 2 a front
		bool advection; // The overlay shades temperature advection
		bool vorticityAdvection; // The overlay shades vorticity advection
		bool probe; // The point readout is shown
		double probeX,probeY; // Its position as a fraction of the box, from the west and south walls
		bool simpleScore; // Challenge: the score is shown as a rating from 1 to 5 instead of the numbers
		bool arrows; // Wind is drawn as arrows, centered on each point and as long as the wind is strong, in place of barbs
		bool labelsLarge; // Contour labels use the large size
		bool shadeSpeed; // The color fill shows wind speed instead of the field itself
		bool targetContours; // Challenge: the target's contours are drawn dashed (the hint, and the reveal)
		int difference; // Challenge: shaded sand-minus-target map: 0 off, 1 height or pressure, 2 vorticity
		bool showScore; // Challenge: the last score is projected
		};
	
	private:
	struct Result // Everything derived from one sand surface by the background thread
		{
		/* Elements: */
		public:
		Fields fields;
		Preset preset; // The preset the fields were calculated for
		std::vector<Extremum> extrema;
		};
	
	struct BarbInstance // A wind barb ready to draw
		{
		/* Elements: */
		public:
		float x,y,z; // Position in box space in cm
		float dx,dy; // Unit vector pointing downwind
		int step; // Displayed speed in 5 kt steps
		};
	
	struct LabelInstance // A contour label ready to draw
		{
		/* Elements: */
		public:
		float x,y,z; // Position in box space in cm
		float value; // Contour value
		};
	
	struct Fade // A value that moves toward its target at a fixed rate, so nothing on the sand changes abruptly
		{
		/* Elements: */
		public:
		float current,target;
		
		/* Constructors and destructors: */
		Fade(float initial =0.0f)
			:current(initial),target(initial)
			{
			}
		
		/* Methods: */
		bool update(float step) // Moves toward the target; returns true while still moving
			{
			if(current<target)
				current=current+step<target?current+step:target;
			else if(current>target)
				current=current-step>target?current-step:target;
			return current!=target;
			}
		};
	
	struct DataItem:public GLObject::DataItem
		{
		/* Elements: */
		public:
		Shader surfaceShader;
		GLuint fieldTexture;
		unsigned int fieldVersion;
		GLuint fillMapTexture;
		unsigned int fillMapVersion;
		GLuint overlayMapTexture;
		unsigned int overlayMapVersion;
		
		/* Constructors and destructors: */
		DataItem(void);
		virtual ~DataItem(void);
		};
	
	typedef std::vector<GLfloat> ColorMap; // 256 RGB triples
	
	/* Elements: */
	const DepthImageRenderer* depthImageRenderer;
	ONTransform boxTransform; // Transformation from camera space to box space (x along the long side, z up from the base plane, origin at the box center)
	double boxSize[2]; // Inside width and height of the box in cm
	int gridSize[2]; // Size of the field grid
	double mapWidth; // Map distance in km represented by the box's long side
	double boxFromDepth[16]; // Row-major matrix from depth image space to box space
	PTransform boxDepthProjection; // The same, scaled so the box covers [0,1]^2, for the shader
	
	State state,defaults,factoryDefaults; // The current settings, the ones Reset returns to (saved by the user, if any), and the ones from the configuration file
	unsigned int stateVersion,writtenStateVersion;
	std::string statusFileName;
	std::string extraStatus; // Lines the application adds to the status file
	
	/* Color maps: */
	std::string colormapDir;
	std::vector<std::string> colormapNames;
	ColorMap fillMaps[2]; // The current fill color map and the one being faded in
	ColorMap overlayMaps[5]; // Diverging color maps for the overlay: vorticity, convergence, sand-minus-target difference, temperature advection, vorticity advection
	static int overlayMapRow(int kind) // Returns which of the overlay color maps an overlay kind uses
		{
		return kind==2?1:(kind==3||kind==4?2:(kind==5?3:(kind==6?4:0)));
		}
	unsigned int fillMapVersion;
	double lastColormapChange; // Application time of the last color map change, to limit how fast they can follow each other
	
	/* Challenge mode: */
	std::string targetDir; // Directory in which target files are looked up
	bool haveTarget;
	Target target; // The loaded target, with its grid resampled to the field grid
	Target pendingTarget; // A target waiting for the surface to go dark
	Fields targetFields; // The target's fields, derived exactly as the sand's are
	bool haveScore;
	Score score; // The last score
	std::string challengeMessage; // Result of the last challenge command, for the control panel
	double differenceIntervals; // Height difference, in contour intervals, at the ends of the difference map's color map
	int overlayKind; // What the overlay currently shows: 0 nothing, 1 vorticity, 2 convergence, 3 height difference, 4 vorticity difference, 5 temperature advection, 6 vorticity advection
	
	/* Display settings that are not part of the state: */
	Grid temperatureGrid; // The fixed temperature field in degrees C on the field grid
	double temperatureGradient; // Its north-south gradient in degrees C per 1000 km
	double frontContrast,frontWidth; // Temperature drop across the front in degrees C, and the front's half-width in km
	double isothermInterval; // Degrees C between dashed isotherms
	double vorticityAdvectionMax; // Vorticity advection, in 1e-9/s^2, at the ends of the overlay color map
	double lastProbeStatus; // Application time at which the point readout last went to the status file
	double advectionMax; // Temperature advection, in degrees C per day, at the ends of the overlay color map
	double speedFillMax; // Wind speed in kt at the top of the fill color map when wind speed is shaded
	double overlayMax; // Vorticity or convergence, in 1e-5/s, at the ends of the overlay color map
	double borderWidth; // Width of the masked band along the box walls in km of map distance
	float contourWidth,baseContourWidth; // Line widths in pixels
	float barbLength,barbLineWidth; // Barb shaft length in cm and line width in pixels
	float markerHeight,textHeight; // Height of the H and L letters and of other text, in cm
	float labelHeights[2]; // Height of contour and isotherm labels in cm, for the small and the large setting
	float labelSpacing; // Minimum distance between contour labels in cm
	int extremaRadius; // Search radius for highs and lows in grid cells
	double markerProminence; // Amount, in contour intervals, by which a high or low must stand out
	double fadeTime; // Duration of a cross-fade in seconds
	
	/* Background processing: */
	Threads::MutexCond inputCond;
	Kinect::FrameBuffer inputFrame; // The most recent filtered depth frame
	unsigned int inputVersion; // Incremented for every new frame or change in processing settings
	unsigned int inputFrameVersion; // Incremented for every new frame
	Preset processPreset; // Processing settings, protected by inputCond
	double processSigma1,processSigma2;
	volatile bool keepRunning;
	Threads::Thread processingThread;
	Threads::TripleBuffer<Result> results;
	bool haveResult;
	unsigned int fieldVersion; // Incremented when a new result is locked
	
	/* Transient display state: */
	std::vector<BarbInstance> barbInstances;
	std::vector<int> barbSteps; // Previously displayed step of each barb, for hysteresis
	std::vector<LabelInstance> labelInstances;
	std::vector<LabelInstance> targetLabelInstances; // Labels for the challenge target's dashed contours
	std::vector<std::string> overlayMapNames; // The diverging color maps the convergence overlay can be switched among
	unsigned int overlayMapVersion; // Bumped whenever an overlay color map is replaced
	bool scaleRefused; // The last scalePerCm command was refused because a challenge target is loaded
	std::string bannerText; // Short notice of the last change, shown on the sand for a few seconds
	double bannerUntil; // Application time at which the notice is gone
	mutable bool haveNoBalance; // Whether the current sand has areas with no balanced gradient wind
	double arrowFullSpeed; // Wind speed in kt at which an arrow is as long as the distance between arrows
	int upperLevel; // Pressure level of the upper-level preset: 300 or 500 hPa
	double lastBarbUpdate;
	bool barbsDirty;
	Fade brightness,fillOpacity,overlayOpacity,contourOpacity,barbOpacity,markerOpacity,labelOpacity,legendOpacity,colormapFade,targetOpacity,challengeOpacity;
	int pendingAction; // Change to apply once the surface has faded to dark: 0 none, 1 switch preset, 2 leave meteorology mode, 3 show a loaded target, 4 clear the target
	int pendingPreset;
	double lastFrameTime;
	GLFont* font;
	
	/* Private methods: */
	void* processingThreadMethod(void);
	void pushProcessSettings(void); // Hands the current processing settings to the background thread
	void loadColorMap(const std::string& name,ColorMap& colorMap) const;
	void updateTargets(void); // Sets the fade targets from the current state
	void updateBarbs(void);
	void updateLabels(void);
	void drawLegend(bool linearOutput) const;
	void drawChallengeStrip(void) const; // Draws the challenge name and scores along the north wall
	int wantedOverlayKind(void) const; // The overlay the current state asks for
	void updateTargetFields(void); // Derives the target's fields with the current smoothing
	void applyTarget(void); // Makes the pending target the current one
	void clearTarget(void);
	bool challengeCommand(const std::vector<std::string>& tokens); // Executes a "challenge" command; returns false if it is malformed
	void changed(void) // Notes a change of state
		{
		++stateVersion;
		++fieldVersion; // Wind speed and divergence depend on the dynamics, so the field texture is rebuilt
		barbsDirty=true;
		}
	void buildTemperature(void); // Fills the temperature grid for the current pattern
	void drawTemperatureLabels(void) const; // Labels the dashed isotherms along the west wall
	void drawNorthArrow(void) const;
	bool readProbe(float position[3],double& value,Wind& wind,bool& balanced,double& vorticity) const; // Reads the fields at the point readout's position; false if there is nothing to read yet
	void drawProbe(void) const; // Draws an N and an arrow toward the far wall in the far right corner
	void writeStatus(void);
	void drawBarb(const BarbInstance& barb,bool feathersLeft) const;
	void drawArrow(const BarbInstance& barb,float fullLength) const; // Draws a wind arrow centered on the barb's position
	void drawBanner(void) const;
	void beginBoxSpace(const PTransform& projectionModelview) const; // Sets OpenGL up to draw lines and text in box space
	void endBoxSpace(void) const;
	std::string describeChange(const std::vector<std::string>& tokens) const; // Words for the notice that follows a command; empty for none
	void collectLabels(const Grid& value,const Preset& preset,std::vector<LabelInstance>& labels) const; // Finds where to label a field's contours
	
	/* Constructors and destructors: */
	public:
	MetMode(const Misc::ConfigurationFileSection& cfg,const std::string& configDir,const DepthImageRenderer* sDepthImageRenderer,const ONTransform& sBoxTransform,const Point basePlaneCorners[4]);
	virtual ~MetMode(void);
	
	/* Methods from class GLObject: */
	virtual void initContext(GLContextData& contextData) const;
	
	/* New methods: */
	void receiveFilteredFrame(const Kinect::FrameBuffer& frame); // Receives a filtered depth frame; can be called from any thread
	void frame(void); // Called once per Vrui frame
	bool command(const std::vector<std::string>& tokens); // Executes a text command; returns false if the command is not one of this object's
	bool isActive(void) const // Returns true if meteorology mode is to be drawn instead of topography mode
		{
		return state.active;
		}
	void setActive(bool newActive);
	void notify(const std::string& text); // Shows a short notice on the sand for a few seconds, in either mode
	void renderBanner(const PTransform& projectionModelview) const; // Draws only that notice; for topography mode
	bool inLesson(void) const // Returns true while a challenge target or the temperature exercise is set up; settings are not saved as defaults then
		{
		return haveTarget||state.temperature!=0;
		}
	void readDefaults(std::istream& file); // Applies saved default settings, as "key value" lines, on top of the configured ones; called before the first frame
	void writeDefaults(std::ostream& file) const; // Writes the current settings as "key value" lines
	void adoptDefaults(void); // Makes the current settings the ones Reset returns to
	void restoreFactoryDefaults(void); // Makes the configured settings the ones Reset returns to, and applies them
	void setExtraStatus(const std::string& newExtraStatus) // Sets "key value" lines the application adds to the status file
		{
		if(extraStatus!=newExtraStatus)
			{
			extraStatus=newExtraStatus;
			++stateVersion;
			}
		}
	const State& getState(void) const
		{
		return state;
		}
	void render(const PTransform& projectionModelview,GLContextData& contextData,TextureTracker& textureTracker) const; // Draws the sand surface and everything on it
	};

}

#endif
