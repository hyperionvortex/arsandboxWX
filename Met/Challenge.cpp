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

#include "Challenge.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace Met {

namespace {

std::string trim(const std::string& s)
	{
	size_t begin=s.find_first_not_of(" \t\r");
	if(begin==std::string::npos)
		return std::string();
	size_t end=s.find_last_not_of(" \t\r");
	return s.substr(begin,end-begin+1);
	}

void fail(const char* fileName,const std::string& what)
	{
	throw std::runtime_error(std::string("Target file ")+fileName+": "+what);
	}

bool parseNumbers(const std::string& text,int count,double* numbers)
	{
	std::istringstream in(text);
	for(int i=0;i<count;++i)
		if(!(in>>numbers[i])||!std::isfinite(numbers[i]))
			return false;
	std::string rest;
	return !(in>>rest);
	}

}

void loadTarget(const char* fileName,Target& target)
	{
	std::ifstream file(fileName);
	if(!file)
		fail(fileName,"cannot be opened");
	
	std::string line;
	if(!std::getline(file,line)||trim(line)!="MetSandboxTarget 1")
		fail(fileName,"is not a version 1 Met Sandbox target");
	
	/* Defaults for everything optional: */
	target.name="Target";
	target.preset=Preset::upperAir();
	target.mapWidthKm=3000.0;
	target.colormap.clear();
	target.haveFillRange=false;
	target.fillRange[0]=target.fillRange[1]=0.0;
	target.orientation="north";
	target.source.clear();
	target.boxSizeCm[0]=target.boxSizeCm[1]=0.0;
	int gridSize[2]={0,0};
	bool havePreset=false,haveRef=false,haveScale=false,haveInterval=false;
	double ref=0.0,scale=0.0,interval=0.0;
	
	/* Read the header: */
	bool haveData=false;
	while(std::getline(file,line))
		{
		line=trim(line);
		if(line.empty()||line[0]=='#')
			continue;
		if(line=="data")
			{
			haveData=true;
			break;
			}
		size_t split=line.find_first_of(" \t");
		std::string key=line.substr(0,split);
		std::string value=split==std::string::npos?std::string():trim(line.substr(split));
		double numbers[2];
		if(key=="name")
			target.name=value;
		else if(key=="preset")
			{
			if(value=="upper")
				target.preset=Preset::upperAir();
			else if(value=="surface")
				target.preset=Preset::surface();
			else
				fail(fileName,"preset must be upper or surface, not "+value);
			havePreset=true;
			}
		else if(key=="refValue")
			{
			if(!parseNumbers(value,1,&ref))
				fail(fileName,"refValue is not a number");
			haveRef=true;
			}
		else if(key=="scalePerCm")
			{
			if(!parseNumbers(value,1,&scale)||scale<=0.0)
				fail(fileName,"scalePerCm must be a positive number");
			haveScale=true;
			}
		else if(key=="contourInterval")
			{
			if(!parseNumbers(value,1,&interval)||interval<=0.0)
				fail(fileName,"contourInterval must be a positive number");
			haveInterval=true;
			}
		else if(key=="mapWidthKm")
			{
			if(!parseNumbers(value,1,&target.mapWidthKm)||target.mapWidthKm<=0.0)
				fail(fileName,"mapWidthKm must be a positive number");
			}
		else if(key=="colormap")
			target.colormap=value;
		else if(key=="fillRange")
			{
			if(!parseNumbers(value,2,target.fillRange)||target.fillRange[1]<=target.fillRange[0])
				fail(fileName,"fillRange must be two increasing numbers");
			target.haveFillRange=true;
			}
		else if(key=="orientation")
			target.orientation=value;
		else if(key=="source")
			target.source=value;
		else if(key=="gridSize")
			{
			if(!parseNumbers(value,2,numbers)||numbers[0]<2.0||numbers[1]<2.0||numbers[0]>4096.0||numbers[1]>4096.0||numbers[0]!=std::floor(numbers[0])||numbers[1]!=std::floor(numbers[1]))
				fail(fileName,"gridSize must be two whole numbers from 2 to 4096");
			gridSize[0]=int(numbers[0]);
			gridSize[1]=int(numbers[1]);
			}
		else if(key=="boxSizeCm")
			{
			if(!parseNumbers(value,2,target.boxSizeCm)||target.boxSizeCm[0]<=0.0||target.boxSizeCm[1]<=0.0)
				fail(fileName,"boxSizeCm must be two positive numbers");
			}
		}
	if(!haveData)
		fail(fileName,"has no data section");
	if(!havePreset)
		fail(fileName,"has no preset line");
	if(gridSize[0]==0)
		fail(fileName,"has no gridSize line");
	if(haveRef)
		target.preset.refValue=ref;
	if(haveScale)
		target.preset.scalePerCm=scale;
	if(haveInterval)
		target.preset.contourInterval=interval;
	
	/* Read the grid: */
	target.heightCm.resize(gridSize[0],gridSize[1]);
	for(int y=0;y<gridSize[1];++y)
		for(int x=0;x<gridSize[0];++x)
			{
			double value;
			if(!(file>>value)||!std::isfinite(value))
				{
				std::ostringstream what;
				what<<"data ends or is not a number at row "<<y+1<<", column "<<x+1<<" of a "<<gridSize[0]<<" by "<<gridSize[1]<<" grid";
				fail(fileName,what.str());
				}
			target.heightCm(x,y)=float(value);
			}
	std::string rest;
	if(file>>rest)
		fail(fileName,"has more data than its gridSize says");
	}

void resampleGrid(const Grid& source,int newWidth,int newHeight,Grid& result)
	{
	result.resize(newWidth,newHeight);
	for(int y=0;y<newHeight;++y)
		for(int x=0;x<newWidth;++x)
			{
			/* Both grids cover the same box, with cell centers at half-integer fractions: */
			double sx=(double(x)+0.5)*double(source.width)/double(newWidth)-0.5;
			double sy=(double(y)+0.5)*double(source.height)/double(newHeight)-0.5;
			result(x,y)=source.sample(sx,sy);
			}
	}

namespace {

struct Comparison // Accumulates the statistics of two fields over the same cells
	{
	double n,sumA,sumB,sumAA,sumBB,sumAB;
	Comparison(void)
		:n(0.0),sumA(0.0),sumB(0.0),sumAA(0.0),sumBB(0.0),sumAB(0.0)
		{
		}
	void add(double a,double b)
		{
		n+=1.0;
		sumA+=a;
		sumB+=b;
		sumAA+=a*a;
		sumBB+=b*b;
		sumAB+=a*b;
		}
	double bias(void) const // Mean of a minus b
		{
		return (sumA-sumB)/n;
		}
	double rmse(bool removeBias) const
		{
		double meanSquare=(sumAA-2.0*sumAB+sumBB)/n;
		if(removeBias)
			meanSquare-=bias()*bias();
		return meanSquare>0.0?std::sqrt(meanSquare):0.0;
		}
	double varA(void) const
		{
		return sumAA/n-(sumA/n)*(sumA/n);
		}
	double varB(void) const
		{
		return sumBB/n-(sumB/n)*(sumB/n);
		}
	double correlation(void) const // Pattern correlation about each field's own mean
		{
		double cov=sumAB/n-(sumA/n)*(sumB/n);
		return cov/std::sqrt(varA()*varB());
		}
	};

}

Score calcScore(const Fields& student,const Fields& target,const Preset& preset,const Dynamics& dynamics,int border)
	{
	int w=student.value.width,h=student.value.height;
	if(target.value.width!=w||target.value.height!=h)
		throw std::runtime_error("calcScore: student and target grids differ in size");
	if(border<0)
		border=0;
	if(w-2*border<2||h-2*border<2)
		throw std::runtime_error("calcScore: the border leaves nothing to compare");
	
	/* Vorticity is the Laplacian times one factor for the whole grid: */
	double vortFactor=calcVorticity(1.0,preset,dynamics)*1.0e5;
	
	Comparison height,vorticity;
	for(int y=border;y<h-border;++y)
		for(int x=border;x<w-border;++x)
			{
			/* Take values relative to the base plane, so the sums keep their precision: */
			height.add(double(student.value(x,y))-preset.refValue,double(target.value(x,y))-preset.refValue);
			vorticity.add(double(student.laplacian(x,y))*vortFactor,double(target.laplacian(x,y))*vortFactor);
			}
	
	Score result;
	result.numCells=int(height.n);
	result.heightBias=height.bias();
	result.heightRmse=height.rmse(true);
	
	/* A flat field has no pattern to correlate; two flat fields match, a flat and a shaped one do not: */
	double flat=1.0e-6*preset.contourInterval;
	flat*=flat;
	if(height.varA()<flat&&height.varB()<flat)
		result.heightCorrelation=1.0;
	else if(height.varA()<flat||height.varB()<flat)
		result.heightCorrelation=0.0;
	else
		result.heightCorrelation=height.correlation();
	
	const double flatVorticity=1.0e-12; // (1e-5/s)^2
	result.haveVorticity=vortFactor!=0.0&&(vorticity.varA()>=flatVorticity||vorticity.varB()>=flatVorticity);
	result.vorticityRmse=vorticity.rmse(false);
	if(!result.haveVorticity||vorticity.varA()<flatVorticity||vorticity.varB()<flatVorticity)
		result.vorticityCorrelation=0.0;
	else
		result.vorticityCorrelation=vorticity.correlation();
	
	return result;
	}

}
