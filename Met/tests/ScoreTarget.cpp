/***********************************************************************
ScoreTarget - Command-line tool: scores a sand surface against a
challenge target with no sandbox running. Needs only a C++ compiler.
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
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>

#include "../MetFields.h"
#include "../Challenge.h"
#include "../SyntheticField.h"

/*
Usage: ScoreTarget <target file> [student] [options]

  student               another target file, or a synthetic field such as
                        "gauss:0,0,-6,9" (see SyntheticField.h); default:
                        the target itself
  -smoothing <s1> <s2>  smoothing widths in km (default 150 300)
  -latitude <degrees>   latitude for vorticity (default 45)
  -border <km>          width of the band left out along the walls
                        (default 150)
  -fields               also print the smoothed field and vorticity at
                        every cell, for comparing with the prep script

Prints the scores as "key value" lines.
*/

int main(int argc,char* argv[])
	{
	using namespace Met;
	const char* targetName=0;
	const char* studentSpec=0;
	double sigma1=150.0,sigma2=300.0,latitude=45.0,borderKm=150.0;
	bool printFields=false;
	for(int i=1;i<argc;++i)
		{
		if(std::strcmp(argv[i],"-smoothing")==0&&i+2<argc)
			{
			sigma1=std::atof(argv[i+1]);
			sigma2=std::atof(argv[i+2]);
			i+=2;
			}
		else if(std::strcmp(argv[i],"-latitude")==0&&i+1<argc)
			latitude=std::atof(argv[++i]);
		else if(std::strcmp(argv[i],"-border")==0&&i+1<argc)
			borderKm=std::atof(argv[++i]);
		else if(std::strcmp(argv[i],"-fields")==0)
			printFields=true;
		else if(targetName==0)
			targetName=argv[i];
		else if(studentSpec==0)
			studentSpec=argv[i];
		else
			{
			std::fprintf(stderr,"ScoreTarget: unexpected argument %s\n",argv[i]);
			return 2;
			}
		}
	if(targetName==0)
		{
		std::fprintf(stderr,"Usage: ScoreTarget <target file> [student target file or synthetic field] [-smoothing <s1> <s2>] [-latitude <degrees>] [-border <km>] [-fields]\n");
		return 2;
		}
	
	try
		{
		Target target;
		loadTarget(targetName,target);
		int w=target.heightCm.width,h=target.heightCm.height;
		double cellSize=target.mapWidthKm*1000.0/double(w);
		
		/* Get the student's sand on the target's grid: */
		Grid student;
		if(studentSpec==0)
			student=target.heightCm;
		else if(std::strchr(studentSpec,':')!=0||std::strcmp(studentSpec,"flat")==0)
			{
			double boxW=target.boxSizeCm[0]>0.0?target.boxSizeCm[0]:100.0;
			double boxH=target.boxSizeCm[1]>0.0?target.boxSizeCm[1]:boxW*double(h)/double(w);
			SyntheticField field(studentSpec);
			student.resize(w,h);
			for(int y=0;y<h;++y)
				for(int x=0;x<w;++x)
					student(x,y)=float(field((double(x)+0.5)*boxW/double(w)-boxW*0.5,(double(y)+0.5)*boxH/double(h)-boxH*0.5));
			}
		else
			{
			Target other;
			loadTarget(studentSpec,other);
			resampleGrid(other.heightCm,w,h,student);
			}
		
		Dynamics dynamics;
		dynamics.latitude=latitude;
		Fields sf,tf;
		calcFields(student,target.preset,cellSize,sigma1*1000.0,sigma2*1000.0,sf);
		calcFields(target.heightCm,target.preset,cellSize,sigma1*1000.0,sigma2*1000.0,tf);
		Score score=calcScore(sf,tf,target.preset,dynamics,int(std::ceil(borderKm*1000.0/cellSize)));
		
		std::printf("name %s\n",target.name.c_str());
		std::printf("units %s\n",target.preset.units());
		std::printf("cells %d\n",score.numCells);
		std::printf("heightBias %.6g\n",score.heightBias);
		std::printf("heightRmse %.6g\n",score.heightRmse);
		std::printf("heightCorrelation %.6f\n",score.heightCorrelation);
		if(score.haveVorticity)
			{
			std::printf("vorticityRmse %.6g\n",score.vorticityRmse);
			std::printf("vorticityCorrelation %.6f\n",score.vorticityCorrelation);
			}
		else
			std::printf("vorticity none\n");
		
		if(score.haveFeature)
			{
			std::printf("feature %s\n",score.featureIsTrough?"trough":"ridge");
			std::printf("featureOffsetKm %.1f\n",score.featureOffset*0.001);
			if(score.haveAxis)
				std::printf("axisAngleError %.1f\n",score.axisAngleError);
			}
		else
			std::printf("feature none\n");
		
		if(printFields)
			{
			std::printf("fields %d %d\n",w,h);
			for(int y=0;y<h;++y)
				for(int x=0;x<w;++x)
					std::printf("%.6f %.6f\n",double(tf.value(x,y)),calcVorticity(tf.laplacian(x,y),target.preset,dynamics)*1.0e5);
			}
		}
	catch(const std::runtime_error& err)
		{
		std::fprintf(stderr,"ScoreTarget: %s\n",err.what());
		return 1;
		}
	return 0;
	}
