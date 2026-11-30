/***********************************************************************
SyntheticField - Analytic sand surface height fields used to test the
meteorology mode without a camera or sand.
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

#ifndef MET_SYNTHETICFIELD_INCLUDED
#define MET_SYNTHETICFIELD_INCLUDED

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include <stdexcept>

namespace Met {

/* A height field h(x,y) in cm above the base plane, with x and y in cm
from the box center. It is a sum of features, written as a string of
semicolon-separated terms:

  flat             nothing; the sand is level with the base plane
  low:x,y,A,L      bowl-shaped low centered at (x,y), depth A cm, radius
                   L cm: h = -A*(1-r^2/L^2) inside r<L, 0 outside. Its
                   Laplacian inside is the constant 4A/L^2.
  high:x,y,A,L     the same bowl turned upside down
  gauss:x,y,A,s    Gaussian bump of height A cm (negative for a hollow)
                   and standard deviation s cm
  tilt:gx,gy       plane through the box center with slope gx, gy in cm
                   of height per cm of distance */

class SyntheticField
	{
	private:
	struct Feature
		{
		int type; // 0: bowl, 1: Gaussian, 2: tilt
		double p[4];
		};
	std::vector<Feature> features;
	
	public:
	SyntheticField(void)
		{
		}
	SyntheticField(const std::string& spec)
		{
		parse(spec);
		}
	void parse(const std::string& spec)
		{
		features.clear();
		std::string::size_type start=0;
		while(start<spec.length())
			{
			std::string::size_type end=spec.find(';',start);
			if(end==std::string::npos)
				end=spec.length();
			std::string term=spec.substr(start,end-start);
			start=end+1;
			if(term.empty()||term=="flat")
				continue;
			std::string::size_type colon=term.find(':');
			if(colon==std::string::npos)
				throw std::runtime_error("SyntheticField: missing ':' in term "+term);
			std::string name=term.substr(0,colon);
			std::vector<double> values;
			const char* vPtr=term.c_str()+colon+1;
			while(*vPtr!='\0')
				{
				char* endPtr;
				values.push_back(strtod(vPtr,&endPtr));
				if(endPtr==vPtr)
					throw std::runtime_error("SyntheticField: malformed number in term "+term);
				vPtr=endPtr;
				if(*vPtr==',')
					++vPtr;
				}
			Feature f;
			size_t numValues=4;
			if(name=="low"||name=="high")
				f.type=0;
			else if(name=="gauss")
				f.type=1;
			else if(name=="tilt")
				{
				f.type=2;
				numValues=2;
				}
			else
				throw std::runtime_error("SyntheticField: unknown feature "+name);
			if(values.size()!=numValues)
				throw std::runtime_error("SyntheticField: wrong number of values in term "+term);
			for(size_t i=0;i<4;++i)
				f.p[i]=i<numValues?values[i]:0.0;
			if(name=="low")
				f.p[2]=-f.p[2];
			features.push_back(f);
			}
		}
	double operator()(double x,double y) const // Returns height above the base plane in cm
		{
		double h=0.0;
		for(std::vector<Feature>::const_iterator fIt=features.begin();fIt!=features.end();++fIt)
			{
			const double* p=fIt->p;
			if(fIt->type==2)
				h+=p[0]*x+p[1]*y;
			else
				{
				double r2=(x-p[0])*(x-p[0])+(y-p[1])*(y-p[1]);
				if(fIt->type==0)
					{
					double q=1.0-r2/(p[3]*p[3]);
					if(q>0.0)
						h+=p[2]*q;
					}
				else
					h+=p[2]*std::exp(-0.5*r2/(p[3]*p[3]));
				}
			}
		return h;
		}
	};

/* Geometry of the synthetic camera: a Kinect-v1-like depth camera looking
straight down at the middle of the box from a fixed height. All lengths
are in cm, as in SARndbox's camera space. */

struct SyntheticCamera
	{
	enum {width=640,height=480}; // Depth frame size in pixels
	static double baseDistance(void) // Distance from the camera to the base plane
		{
		return 100.0;
		}
	static double boxWidth(void) // Inside length of the box's long side
		{
		return 100.0;
		}
	static double boxHeight(void) // Inside length of the box's short side
		{
		return 75.0;
		}
	static double pixelScale(void) // Tangent of the angle covered by one pixel
		{
		return 1.0/590.0;
		}
	static double depthK(void) // Distance = K/(D0-rawDepth)
		{
		return 34800.0;
		}
	static double depthD0(void)
		{
		return 1090.0;
		}
	static double rawDepth(double distance) // Returns the fractional raw depth value for a distance along the optical axis
		{
		return depthD0()-depthK()/distance;
		}
	static void depthProjection(double m[16]) // Writes the 4x4 depth unprojection matrix in row-major order
		{
		for(int i=0;i<16;++i)
			m[i]=0.0;
		m[0]=pixelScale();
		m[3]=-pixelScale()*double(width)*0.5;
		m[5]=pixelScale();
		m[7]=-pixelScale()*double(height)*0.5;
		m[11]=-1.0;
		m[14]=-1.0/depthK();
		m[15]=depthD0()/depthK();
		}
	template <class FieldParam>
	static double pixelRawDepth(const FieldParam& field,unsigned int px,unsigned int py) // Returns the fractional raw depth the camera would see at a pixel
		{
		/* Intersect the pixel's ray with the surface z = -(baseDistance - h(x,y)) by fixed-point iteration: */
		double tx=pixelScale()*(double(px)+0.5-double(width)*0.5);
		double ty=pixelScale()*(double(py)+0.5-double(height)*0.5);
		double dist=baseDistance();
		for(int i=0;i<8;++i)
			dist=baseDistance()-field(tx*dist,ty*dist);
		return rawDepth(dist);
		}
	};

}

#endif
