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
#include <vector>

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
	double ref=0.0,scale=0.0,interval=0.0,level=0.0;
	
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
		else if(key=="level")
			{
			if(!parseNumbers(value,1,&level)||level<=0.0)
				fail(fileName,"level must be a positive number");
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
	if(target.preset.kind==Preset::UpperAir)
		target.preset=level==500.0?Preset::upperAir():Preset::upperAir300();
	if(level>0.0&&target.preset.kind==Preset::UpperAir)
		target.preset.level=level;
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

namespace {

struct Feature // The main trough or ridge of a field, from the part of its anomaly that stands out most
	{
	bool found;
	double x,y; // Center in cells
	double angle; // Direction of the long axis in radians, 0 to pi
	double elongation; // Ratio of the long to the short extent
	};

Feature findFeature(const std::vector<double>& anomaly,int w,int h,bool trough)
	{
	/* Keep what stands out beyond 30% of the strongest anomaly of the wanted sign, and weight it by how far it stands out: */
	double extreme=0.0;
	for(size_t i=0;i<anomaly.size();++i)
		{
		double a=trough?-anomaly[i]:anomaly[i];
		if(extreme<a)
			extreme=a;
		}
	Feature result;
	result.found=false;
	result.x=result.y=result.angle=0.0;
	result.elongation=1.0;
	if(extreme<=0.0)
		return result;
	double sum=0.0,sx=0.0,sy=0.0;
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			double weight=(trough?-anomaly[size_t(y)*size_t(w)+size_t(x)]:anomaly[size_t(y)*size_t(w)+size_t(x)])-0.3*extreme;
			if(weight>0.0)
				{
				sum+=weight;
				sx+=weight*double(x);
				sy+=weight*double(y);
				}
			}
	if(sum<=0.0)
		return result;
	result.found=true;
	result.x=sx/sum;
	result.y=sy/sum;
	
	/* The long axis is the direction of greatest spread: */
	double sxx=0.0,sxy=0.0,syy=0.0;
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			double weight=(trough?-anomaly[size_t(y)*size_t(w)+size_t(x)]:anomaly[size_t(y)*size_t(w)+size_t(x)])-0.3*extreme;
			if(weight>0.0)
				{
				double dx=double(x)-result.x,dy=double(y)-result.y;
				sxx+=weight*dx*dx;
				sxy+=weight*dx*dy;
				syy+=weight*dy*dy;
				}
			}
	double mean=0.5*(sxx+syy),difference=std::sqrt(0.25*(sxx-syy)*(sxx-syy)+sxy*sxy);
	result.angle=0.5*std::atan2(2.0*sxy,sxx-syy);
	if(result.angle<0.0)
		result.angle+=pi;
	result.elongation=mean-difference>0.0?std::sqrt((mean+difference)/(mean-difference)):1.0e6;
	return result;
	}

void removeTilt(std::vector<double>& values,int w,int h)
	{
	/* Least-squares plane over a regular grid: the x and y terms separate */
	double n=double(values.size());
	double mx=0.5*double(w-1),my=0.5*double(h-1);
	double sum=0.0,sxv=0.0,syv=0.0,sxx=0.0,syy=0.0;
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			double v=values[size_t(y)*size_t(w)+size_t(x)];
			sum+=v;
			sxv+=(double(x)-mx)*v;
			syv+=(double(y)-my)*v;
			sxx+=(double(x)-mx)*(double(x)-mx);
			syy+=(double(y)-my)*(double(y)-my);
			}
	double a=sxx>0.0?sxv/sxx:0.0,b=syy>0.0?syv/syy:0.0,mean=sum/n;
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			values[size_t(y)*size_t(w)+size_t(x)]-=mean+a*(double(x)-mx)+b*(double(y)-my);
	}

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
	int iw=w-2*border,ih=h-2*border;
	std::vector<double> studentShape(size_t(iw)*size_t(ih)),targetShape(size_t(iw)*size_t(ih));
	for(int y=border;y<h-border;++y)
		for(int x=border;x<w-border;++x)
			{
			/* Take values relative to the base plane, so the sums keep their precision: */
			height.add(double(student.value(x,y))-preset.refValue,double(target.value(x,y))-preset.refValue);
			vorticity.add(double(student.laplacian(x,y))*vortFactor,double(target.laplacian(x,y))*vortFactor);
			studentShape[size_t(y-border)*size_t(iw)+size_t(x-border)]=double(student.value(x,y))-preset.refValue;
			targetShape[size_t(y-border)*size_t(iw)+size_t(x-border)]=double(target.value(x,y))-preset.refValue;
			}
	
	/* The pattern match and the feature comparison use what is left after each field's overall tilt is taken out. A map's background slope is easy to build and would otherwise dominate the match, hiding whether the trough or ridge itself is right: */
	removeTilt(studentShape,iw,ih);
	removeTilt(targetShape,iw,ih);
	Comparison shape;
	double targetLow=0.0,targetHigh=0.0;
	for(size_t i=0;i<targetShape.size();++i)
		{
		shape.add(studentShape[i],targetShape[i]);
		if(targetLow>targetShape[i])
			targetLow=targetShape[i];
		if(targetHigh<targetShape[i])
			targetHigh=targetShape[i];
		}
	
	Score result;
	result.numCells=int(height.n);
	result.heightBias=height.bias();
	result.heightRmse=height.rmse(true);
	
	/* A flat field has no pattern to correlate; two flat fields match, a flat and a shaped one do not: */
	double flat=1.0e-6*preset.contourInterval;
	flat*=flat;
	if(shape.varA()<flat&&shape.varB()<flat)
		result.heightCorrelation=1.0;
	else if(shape.varA()<flat||shape.varB()<flat)
		result.heightCorrelation=0.0;
	else
		result.heightCorrelation=shape.correlation();
	
	/* The target's main feature is a trough if its strongest anomaly is a low one; compare it with the sand's feature of the same kind: */
	result.featureIsTrough=-targetLow>=targetHigh;
	result.haveFeature=result.haveAxis=false;
	result.featureOffset=result.axisAngleError=0.0;
	if(shape.varB()>=flat)
		{
		Feature targetFeature=findFeature(targetShape,iw,ih,result.featureIsTrough);
		Feature studentFeature=findFeature(studentShape,iw,ih,result.featureIsTrough);
		if(targetFeature.found&&studentFeature.found&&shape.varA()>=flat)
			{
			result.haveFeature=true;
			result.featureOffset=std::sqrt((studentFeature.x-targetFeature.x)*(studentFeature.x-targetFeature.x)+(studentFeature.y-targetFeature.y)*(studentFeature.y-targetFeature.y))*student.cellSize;
			
			/* A round low or high has no axis to speak of: */
			if(targetFeature.elongation>=1.3)
				{
				result.haveAxis=true;
				double difference=std::fabs(studentFeature.angle-targetFeature.angle)*180.0/pi;
				result.axisAngleError=difference>90.0?180.0-difference:difference;
				}
			}
		}
	
	const double flatVorticity=1.0e-12; // (1e-5/s)^2
	result.haveVorticity=vortFactor!=0.0&&(vorticity.varA()>=flatVorticity||vorticity.varB()>=flatVorticity);
	result.vorticityRmse=vorticity.rmse(false);
	if(!result.haveVorticity||vorticity.varA()<flatVorticity||vorticity.varB()<flatVorticity)
		result.vorticityCorrelation=0.0;
	else
		result.vorticityCorrelation=vorticity.correlation();
	
	return result;
	}

int simpleRating(const Score& score,double cmPerUnit)
	{
	/* Both must hold for a rating: the sand within so many cm of the target, and the shape matching this well: */
	static const double maxOffCm[4]={1.0,1.5,2.5,4.0};
	static const double minShape[4]={0.9,0.8,0.6,0.3};
	double offCm=score.heightRmse*cmPerUnit;
	for(int i=0;i<4;++i)
		if(offCm<=maxOffCm[i]&&score.heightCorrelation>=minShape[i])
			return 5-i;
	return 1;
	}

const char* ratingWords(int rating)
	{
	static const char* words[5]={"Keep shaping","Right idea","Getting there","Very close","Spot on"};
	return words[rating<1?0:(rating>5?4:rating-1)];
	}

}
