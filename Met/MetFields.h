/***********************************************************************
MetFields - Meteorological fields computed on the CPU from a grid of
sand surface heights: vertical mapping, smoothing, gradient, wind from a
steady balance of pressure gradient, Coriolis, and linear friction,
vorticity, convergence, wind barb decomposition, and highs and lows.
This file has no dependencies beyond the C++ standard library, so the
physics can be unit-tested on any machine.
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

#ifndef MET_METFIELDS_INCLUDED
#define MET_METFIELDS_INCLUDED

#include <cmath>
#include <vector>

namespace Met {

/* Physical constants: */
const double earthOmega=7.2921e-5; // Earth's rotation rate in rad/s
const double gravity=9.80665; // m/s^2
const double airDensity=1.2; // Surface air density in kg/m^3
const double msToKnots=1.943844;
const double pi=3.14159265358979323846;

/* A regular grid of float values. Row 0 is the south edge of the box,
column 0 the west edge; x runs along the box's long side. */

class Grid
	{
	public:
	int width,height;
	std::vector<float> values;
	
	Grid(void)
		:width(0),height(0)
		{
		}
	Grid(int sWidth,int sHeight,float initial =0.0f)
		:width(sWidth),height(sHeight),values(size_t(sWidth)*size_t(sHeight),initial)
		{
		}
	void resize(int newWidth,int newHeight)
		{
		width=newWidth;
		height=newHeight;
		values.assign(size_t(width)*size_t(height),0.0f);
		}
	float& operator()(int x,int y)
		{
		return values[size_t(y)*size_t(width)+size_t(x)];
		}
	float operator()(int x,int y) const
		{
		return values[size_t(y)*size_t(width)+size_t(x)];
		}
	float clamped(int x,int y) const // Returns the value at the nearest in-range cell
		{
		x=x<0?0:(x>=width?width-1:x);
		y=y<0?0:(y>=height?height-1:y);
		return (*this)(x,y);
		}
	float sample(double x,double y) const; // Returns the bilinearly interpolated value at a fractional cell position (cell centers at integers)
	};

/* What the sand represents, and how sand height maps to it: */

struct Preset
	{
	enum Kind
		{
		UpperAir=0, // 500 hPa geopotential height in m
		Surface // Sea-level pressure in hPa
		};
	Kind kind;
	double refValue; // Field value at the base plane (5520 m or 1000 hPa)
	double scalePerCm; // Field units per cm of sand height
	double contourInterval; // Field units between contours
	bool frictionFelt; // Whether the level is near enough to the ground for friction to act: true at the surface, false aloft
	double level; // Pressure level in hPa, or 0 for the surface
	
	static Preset upperAir(void)
		{
		Preset result={UpperAir,5520.0,60.0,60.0,false,500.0};
		return result;
		}
	static Preset surface(void)
		{
		Preset result={Surface,1000.0,4.0,4.0,true,0.0};
		return result;
		}
	static Preset upperAir300(void) // 300 hPa height: jet level, where both vorticity and divergence are at home
		{
		Preset result={UpperAir,9120.0,48.0,60.0,false,300.0};
		return result;
		}
	static Preset lowerAir(void) // 850 hPa height. Friction can reach this level in places, but the sandbox assumes it does not, so the friction switch is not part of any exercise there
		{
		Preset result={UpperAir,1500.0,15.0,30.0,false,850.0};
		return result;
		}
	const char* units(void) const
		{
		return kind==UpperAir?"m":"hPa";
		}
	double value(double heightCm) const // Field value for a sand height above the base plane
		{
		return refValue+scalePerCm*heightCm;
		}
	bool frictionApplies(void) const // Friction is felt near the ground, not aloft: switching it on at an upper level changes nothing
		{
		return frictionFelt;
		}
	double forceFactor(void) const // Factor c such that the pressure gradient force per unit mass is -c*grad(field), with the gradient in field units per m
		{
		return kind==UpperAir?gravity:100.0/airDensity;
		}
	};

/* The adjustable wind balance: */

struct Dynamics
	{
	double latitude; // Signed latitude in degrees, -90 to 90
	bool coriolis; // Coriolis on or off
	bool friction; // Friction on or off; it acts only where the preset says friction applies, which is at the surface
	bool gradient; // Wind balance: false for geostrophic, true for gradient wind, which adds the centrifugal force of flow along curved contours
	double frictionAngle; // Requested cross-contour angle in degrees when friction is on
	double minRate; // Lower bound on sqrt(f^2+r^2) in 1/s, which keeps wind speeds bounded where f is zero or small
	
	Dynamics(void)
		:latitude(45.0),coriolis(true),friction(false),gradient(false),frictionAngle(30.0),
		 minRate(2.0*earthOmega*0.25881904510252074) // 2*Omega*sin(15 degrees)
		{
		}
	double f(void) const // Coriolis parameter in 1/s
		{
		return coriolis?2.0*earthOmega*std::sin(latitude*pi/180.0):0.0;
		}
	double r(bool frictionApplies =true) const; // Linear friction coefficient in 1/s, after applying the lower bound; friction itself counts only if it applies at the level in question
	double crossAngle(bool frictionApplies =true) const // Actual angle in degrees at which the wind crosses contours toward lower values
		{
		return std::atan2(r(frictionApplies),std::fabs(f()))*180.0/pi;
		}
	};

/* All fields derived from one frame of sand heights: */

struct Fields
	{
	Grid value; // Smoothed field in display units (m or hPa), used for contours, fill, and wind
	Grid gradX,gradY; // Gradient of the smoothed field in field units per m
	Grid curvature; // Curvature term of the smoothed field in field units per m^2: its second derivative along the contour, which is contour curvature times gradient magnitude; positive around lows
	Grid laplacian; // Laplacian of the more strongly smoothed field in field units per m^2
	Grid gradX2,gradY2; // Gradient of the more strongly smoothed field, for the divergence of the wind
	Grid curvature2; // Curvature term of the more strongly smoothed field
	double cellSize; // Grid spacing in m of map distance
	};

struct Wind
	{
	double u,v; // Eastward and northward components in m/s
	double speed(void) const
		{
		return std::sqrt(u*u+v*v);
		}
	};

struct Barb // A wind barb, decomposed by the standard convention
	{
	bool calm; // Draw a circle instead of a barb
	int flags; // 50 kt pennants
	int full; // 10 kt barbs
	int half; // 5 kt barbs (0 or 1)
	};

struct Extremum // A marked high or low
	{
	bool high;
	int x,y;
	float value;
	};

/* Field calculations: */

void gaussianSmooth(const Grid& source,double sigmaCells,Grid& result); // Separable Gaussian smoothing, mirroring the field past the edges
void calcFields(const Grid& heightCm,const Preset& preset,double cellSize,double sigma1,double sigma2,Fields& fields); // Derives all fields from sand heights; cellSize, sigma1 (contours and wind), and sigma2 (vorticity and convergence) are in m of map distance

Wind calcWind(double gradX,double gradY,const Preset& preset,const Dynamics& dynamics); // Geostrophic wind, with friction where it applies, for a field gradient in field units per m
Wind calcWind(double gradX,double gradY,double curvature,const Preset& preset,const Dynamics& dynamics); // The same, adjusted to gradient wind balance if the dynamics ask for it
bool gradientBalanceExists(double curvature,const Preset& preset,const Dynamics& dynamics); // False where gradient wind is selected and a high is curved too tightly for any balanced wind
double gradientWindFactor(double curvature,const Preset& preset,const Dynamics& dynamics); // Ratio of gradient to geostrophic wind speed for the given curvature term: below 1 around lows, above 1 and up to 2 around highs, and 0 where no balance exists
void calcAdvection(const Fields& fields,const Preset& preset,const Dynamics& dynamics,const Grid& quantity,Grid& advection); // Advection -V.grad(q) of any quantity on the field grid, per second, for the wind as plotted; positive where the wind is bringing higher values
void calcVorticityAdvection(const Fields& fields,const Preset& preset,const Dynamics& dynamics,Grid& advection); // Advection of relative vorticity in 1/s^2, for the wind as plotted. The box sits at one latitude, so there is no planetary vorticity to advect
void calcTemperatureAdvection(const Fields& fields,const Preset& preset,const Dynamics& dynamics,const Grid& temperature,Grid& advection); // Temperature advection -V.grad(T) in degrees per second, for the wind as plotted and a temperature grid in degrees; positive is warming
void calcDivergence(const Fields& fields,const Preset& preset,const Dynamics& dynamics,Grid& divergence); // Divergence in 1/s of the wind that calcWind gives, taken from the more strongly smoothed field
double calcVorticity(double laplacian,const Preset& preset,const Dynamics& dynamics); // Relative vorticity in 1/s
double calcConvergence(double laplacian,const Preset& preset,const Dynamics& dynamics); // Convergence (negative divergence) in 1/s

Barb calcBarb(double speedKnots,double maxKnots =200.0); // Rounds a speed to the nearest 5 kt, caps it, and splits it into flags and barbs
int barbStep(double speedKnots,int previousStep); // Returns the 5 kt step for a speed, with hysteresis against the previously displayed step

void findExtrema(const Grid& value,int radius,int border,float minProminence,std::vector<Extremum>& extrema); // Finds highs and lows that stand out from their surroundings by at least the given amount

}

#endif
