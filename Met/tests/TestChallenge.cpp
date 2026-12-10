/***********************************************************************
TestChallenge - Unit tests for challenge target files and scoring.
Needs only a C++ compiler.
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

#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>

#include "../MetFields.h"
#include "../Challenge.h"
#include "../SyntheticField.h"

namespace {

int numFailed=0;
int numChecked=0;

void check(bool condition,const char* what)
	{
	++numChecked;
	if(!condition)
		{
		++numFailed;
		std::printf("FAILED: %s\n",what);
		}
	else
		std::printf("ok      %s\n",what);
	}

void checkClose(double actual,double expected,double tolerance,const char* what)
	{
	++numChecked;
	if(!(std::fabs(actual-expected)<=tolerance))
		{
		++numFailed;
		std::printf("FAILED: %s: got %g, expected %g\n",what,actual,expected);
		}
	else
		std::printf("ok      %s: %g (expected %g)\n",what,actual,expected);
	}

const int gridW=160,gridH=120;
const double boxWidthCm=100.0,boxHeightCm=75.0;
const double cellSize=3.0e6/double(gridW);
const double cmPerCell=boxWidthCm/double(gridW);
const double sigma1=150.0e3,sigma2=300.0e3;
const int border=8; // 150 km

Met::Grid makeGrid(const char* spec,int w =gridW,int h =gridH)
	{
	Met::SyntheticField field(spec);
	Met::Grid grid(w,h);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			grid(x,y)=float(field((double(x)+0.5)*boxWidthCm/double(w)-boxWidthCm*0.5,(double(y)+0.5)*boxHeightCm/double(h)-boxHeightCm*0.5));
	return grid;
	}

Met::Score score(const char* student,const char* target,const Met::Dynamics& dynamics =Met::Dynamics())
	{
	Met::Preset preset=Met::Preset::upperAir();
	Met::Fields s,t;
	Met::calcFields(makeGrid(student),preset,cellSize,sigma1,sigma2,s);
	Met::calcFields(makeGrid(target),preset,cellSize,sigma1,sigma2,t);
	return Met::calcScore(s,t,preset,dynamics,border);
	}

void writeFile(const char* name,const std::string& contents)
	{
	std::ofstream file(name);
	file<<contents;
	}

bool rejects(const char* name,const std::string& contents,const char* expectedInMessage)
	{
	writeFile(name,contents);
	Met::Target target;
	try
		{
		Met::loadTarget(name,target);
		}
	catch(const std::runtime_error& err)
		{
		if(std::string(err.what()).find(expectedInMessage)==std::string::npos)
			std::printf("        unexpected message: %s\n",err.what());
		return std::string(err.what()).find(expectedInMessage)!=std::string::npos;
		}
	return false;
	}

}

int main(void)
	{
	using namespace Met;
	const char* tmp="TestChallenge.tmp.mst";
	
	/* Target files: */
	{
	writeFile(tmp,"MetSandboxTarget 1\n# a comment\nname Two lows  and a ridge\npreset surface\nrefValue 1004\nscalePerCm 4\ncontourInterval 2\nmapWidthKm 2400\ncolormap cividis\nfillRange 980 1030\norientation north\nsource test\nfutureKey whatever\ngridSize 3 2\nboxSizeCm 100 75\ndata\n0 1.5 -2\n3 4 5e-1\n");
	Target target;
	bool loaded=true;
	try
		{
		loadTarget(tmp,target);
		}
	catch(const std::runtime_error& err)
		{
		std::printf("        %s\n",err.what());
		loaded=false;
		}
	check(loaded,"a well-formed target file loads, unknown keys and comments included");
	if(loaded)
		{
		check(target.name=="Two lows  and a ridge","the name keeps its inner spaces");
		check(target.preset.kind==Preset::Surface&&target.preset.refValue==1004.0&&target.preset.scalePerCm==4.0&&target.preset.contourInterval==2.0,"preset, reference value, scale, and interval are read");
		check(target.mapWidthKm==2400.0&&target.colormap=="cividis"&&target.boxSizeCm[1]==75.0,"map width, color map, and box size are read");
		check(target.haveFillRange&&target.fillRange[0]==980.0&&target.fillRange[1]==1030.0,"the fill range is read");
		check(target.heightCm.width==3&&target.heightCm.height==2,"the grid has the stated size");
		check(target.heightCm(1,0)==1.5f&&target.heightCm(2,0)==-2.0f&&target.heightCm(0,1)==3.0f&&target.heightCm(2,1)==0.5f,"the first row is the south edge, the first number the west end");
		}
	
	check(rejects(tmp,"MetSandboxTarget 2\npreset upper\ngridSize 2 2\ndata\n0 0 0 0\n","version 1"),"another version is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\npreset upper\ngridSize 2 2\n","no data section"),"a file with no data section is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\ngridSize 2 2\ndata\n0 0 0 0\n","no preset"),"a file with no preset is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\npreset upper\ndata\n0 0 0 0\n","no gridSize"),"a file with no grid size is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\npreset upper\ngridSize 2 2\ndata\n0 0 0\n","row 2, column 2"),"short data is rejected, naming the place");
	check(rejects(tmp,"MetSandboxTarget 1\npreset upper\ngridSize 2 2\ndata\n0 0 0 0 0\n","more data"),"extra data is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\npreset upper\ngridSize 2 2\ndata\n0 nan 0 0\n","row 1, column 2"),"a value that is not a number is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\npreset tropics\ngridSize 2 2\ndata\n0 0 0 0\n","upper or surface"),"an unknown preset is rejected");
	check(rejects(tmp,"MetSandboxTarget 1\npreset upper\nscalePerCm -3\ngridSize 2 2\ndata\n0 0 0 0\n","positive"),"a negative vertical scale is rejected");
	std::remove(tmp);
	}
	
	/* Resampling: */
	{
	Grid coarse=makeGrid("tilt:0.1,-0.05",80,60);
	Grid fine;
	resampleGrid(coarse,gridW,gridH,fine);
	Grid direct=makeGrid("tilt:0.1,-0.05");
	double worst=0.0;
	for(int y=2;y<gridH-2;++y)
		for(int x=2;x<gridW-2;++x)
			worst=std::fmax(worst,std::fabs(double(fine(x,y))-double(direct(x,y))));
	checkClose(worst,0.0,1.0e-4,"an 80x60 plane resampled to 160x120 matches the plane (cm)");
	}
	
	/* Scores: */
	{
	const char* target="gauss:-18,0,-6,9;gauss:22,5,5,8";
	
	Score s=score(target,target);
	checkClose(s.heightBias,0.0,1.0e-6,"the target itself: height bias (m)");
	checkClose(s.heightRmse,0.0,1.0e-3,"the target itself: height error (m)");
	checkClose(s.heightCorrelation,1.0,1.0e-9,"the target itself: height correlation");
	check(s.haveVorticity,"the target itself: has a vorticity score");
	checkClose(s.vorticityRmse,0.0,1.0e-6,"the target itself: vorticity error (1e-5/s)");
	checkClose(s.vorticityCorrelation,1.0,1.0e-9,"the target itself: vorticity correlation");
	check(s.numCells==(gridW-2*border)*(gridH-2*border),"the border band is left out");
	
	/* Everything 1 cm too high is 60 m of bias and nothing else: */
	Dynamics dynamics;
	Preset preset=Preset::upperAir();
	Fields sf,tf;
	Grid raised=makeGrid(target);
	for(size_t i=0;i<raised.values.size();++i)
		raised.values[i]+=1.0f;
	calcFields(raised,preset,cellSize,sigma1,sigma2,sf);
	calcFields(makeGrid(target),preset,cellSize,sigma1,sigma2,tf);
	s=calcScore(sf,tf,preset,dynamics,border);
	checkClose(s.heightBias,60.0,1.0e-3,"1 cm too high everywhere: height bias (m)");
	checkClose(s.heightRmse,0.0,0.01,"1 cm too high everywhere: height error after removing the bias (m)");
	checkClose(s.vorticityRmse,0.0,0.01,"1 cm too high everywhere: vorticity error (1e-5/s)");
	
	/* Half as deep and half as high: same pattern, wrong amplitude: */
	s=score("gauss:-18,0,-3,9;gauss:22,5,2.5,8",target);
	checkClose(s.heightCorrelation,1.0,1.0e-6,"half the amplitude: height correlation stays 1");
	check(s.heightRmse>20.0,"half the amplitude: height error is large");
	checkClose(s.vorticityCorrelation,1.0,1.0e-6,"half the amplitude: vorticity correlation stays 1");
	Score whole=score("flat",target);
	checkClose(s.vorticityRmse,0.5*whole.vorticityRmse,1.0e-3*whole.vorticityRmse,"half the amplitude: vorticity error is half that of flat sand");
	
	/* Flat sand against a target: */
	checkClose(whole.heightCorrelation,0.0,1.0e-9,"flat sand: height correlation is 0");
	checkClose(whole.vorticityCorrelation,0.0,1.0e-9,"flat sand: vorticity correlation is 0");
	check(whole.haveVorticity&&whole.vorticityRmse>0.5,"flat sand: vorticity error is reported");
	
	/* The point of the vorticity score: a low in the right place but too wide and shallow scores well on height and poorly on vorticity: */
	Score wide=score("gauss:0,0,-4,16","gauss:0,0,-6,9");
	std::printf("        too wide and shallow: height r=%.3f, vorticity r=%.3f, vorticity error %.2f\n",wide.heightCorrelation,wide.vorticityCorrelation,wide.vorticityRmse);
	check(wide.heightCorrelation>0.85,"a low that is too wide and shallow still correlates in height");
	Score none=score("flat","gauss:0,0,-6,9");
	std::printf("        flat sand against the same target: vorticity error %.2f\n",none.vorticityRmse);
	check(wide.vorticityCorrelation<wide.heightCorrelation,"its vorticity correlates worse than its height");
	check(wide.vorticityRmse>0.5*none.vorticityRmse,"and its vorticity error is more than half that of not building the low at all");
	
	/* A background slope alone no longer passes for a trough: the match is taken after each field's tilt is removed: */
	s=score("tilt:0,-0.08","tilt:0,-0.08;gauss:0,5,-4,8");
	check(s.heightCorrelation<0.2,"a plain slope does not match a trough on that slope");
	
	/* Trough axes: three hollows in a row make a trough leaning one way; mirrored, it leans the other: */
	const char* leaningEast="gauss:-6,-8,-3,6;gauss:0,0,-3,6;gauss:6,8,-3,6";
	const char* leaningWest="gauss:6,-8,-3,6;gauss:0,0,-3,6;gauss:-6,8,-3,6";
	s=score(leaningEast,leaningEast);
	check(s.haveFeature&&s.featureIsTrough&&s.haveAxis,"a trough is found, with an axis");
	checkClose(s.axisAngleError,0.0,1.0e-6,"the same trough: axis angle error (degrees)");
	checkClose(s.featureOffset,0.0,1.0e-6,"the same trough: offset (m)");
	s=score(leaningWest,leaningEast);
	checkClose(s.axisAngleError,2.0*std::atan2(6.0,8.0)*180.0/3.14159265358979,3.0,"a trough leaning the other way: axis angle error (degrees)");
	std::printf("        a trough leaning the other way: shape match %.2f\n",s.heightCorrelation);
	check(s.heightCorrelation<0.99,"and its shape match is no longer perfect");
	s=score("gauss:4,-8,-3,6;gauss:10,0,-3,6;gauss:16,8,-3,6",leaningEast);
	checkClose(s.featureOffset,10.0*30.0e3,15.0e3,"the same trough built 10 cm east: offset (m)");
	checkClose(s.axisAngleError,0.0,2.0,"and its axis still lines up (degrees)");
	
	/* A round low has a position but no axis; a ridge is compared with a ridge: */
	s=score("gauss:5,0,-5,8","gauss:0,0,-5,8");
	check(s.haveFeature&&!s.haveAxis,"a round low has no axis");
	checkClose(s.featureOffset,5.0*30.0e3,10.0e3,"but its offset is measured (m)");
	s=score("gauss:0,0,5,8","gauss:-6,-8,3,6;gauss:0,0,3,6;gauss:6,8,3,6");
	check(s.haveFeature&&!s.featureIsTrough,"a target ridge is compared as a ridge");
	
	/* Highs and lows swapped: */
	s=score("gauss:-18,0,6,9;gauss:22,5,-5,8",target);
	checkClose(s.heightCorrelation,-1.0,1.0e-6,"highs and lows swapped: height correlation is -1");
	
	/* Without Coriolis there is no vorticity to score: */
	Dynamics noCoriolis;
	noCoriolis.coriolis=false;
	s=score(target,target,noCoriolis);
	check(!s.haveVorticity,"Coriolis off: no vorticity score");
	
	/* Two flat fields match: */
	s=score("flat","flat");
	check(s.heightCorrelation==1.0&&s.heightRmse==0.0&&!s.haveVorticity,"flat sand against a flat target matches, with no vorticity score");
	
	/* Mismatched grids are refused: */
	bool threw=false;
	try
		{
		Fields small;
		calcFields(makeGrid("flat",80,60),preset,cellSize*2.0,sigma1,sigma2,small);
		calcScore(small,tf,preset,dynamics,border);
		}
	catch(const std::runtime_error&)
		{
		threw=true;
		}
	check(threw,"grids of different sizes are refused");
	}
	
	/* The rating for younger groups: */
	{
	Score s=Score();
	s.heightRmse=30.0; // In m; at 48 m per cm this is 0.6 cm
	s.heightCorrelation=0.95;
	check(simpleRating(s,1.0/48.0)==5,"within 1 cm with a matching shape rates 5 of 5");
	s.heightCorrelation=0.7;
	check(simpleRating(s,1.0/48.0)==3,"the same sand with a looser shape rates 3");
	s.heightRmse=150.0; // 3.1 cm
	s.heightCorrelation=0.95;
	check(simpleRating(s,1.0/48.0)==2,"the right shape 3 cm off rates 2");
	s.heightCorrelation=-0.5;
	check(simpleRating(s,1.0/48.0)==1,"highs and lows swapped rates 1");
	check(std::string(ratingWords(5))=="Spot on"&&std::string(ratingWords(0))=="Keep shaping","every rating has its words");
	}
	
	std::printf("%d checks, %d failed\n",numChecked,numFailed);
	return numFailed==0?0:1;
	}
