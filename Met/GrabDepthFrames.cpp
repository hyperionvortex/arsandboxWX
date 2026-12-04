/***********************************************************************
GrabDepthFrames - Diagnostic tool: reads depth frames from a camera
with no window, and reports what it sees.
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
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <unistd.h>
#include <Misc/FunctionCalls.h>
#include <Threads/Mutex.h>
#include <Geometry/Point.h>
#include <Geometry/ProjectiveTransformation.h>
#include <Kinect/FrameBuffer.h>
#include <Kinect/FrameSource.h>
#include <Kinect/DirectFrameSource.h>
#include <Kinect/OpenDirectFrameSource.h>

/*
Usage: GrabDepthFrames [camera index] [-n <frames>] [-o <file.pgm>] [-raw <file>]

Collects raw depth frames (default 60, about 2 s), then prints the frame
rate, how much of the image has valid depth, the distance to what is in
the middle of the view, and the plane that best fits the middle half of
the view. With -o, writes the time-averaged depth as a gray image:
near is bright, far is dark, no reading is black. With -raw, writes the
averaged raw depth as text for other tools: a line with the image size,
four lines with the matrix from depth image space to camera space in
cm, then one row of numbers per image row, -1 where there is no reading.
*/

namespace {

Threads::Mutex mutex;
unsigned int width=0,height=0;
std::vector<double> sums;
std::vector<unsigned int> counts;
unsigned int numFrames=0;
double firstTime=0.0,lastTime=0.0;

void depthFrame(const Kinect::FrameBuffer& frame)
	{
	Threads::Mutex::Lock lock(mutex);
	const unsigned short* depth=frame.getData<unsigned short>();
	for(size_t i=0;i<sums.size();++i)
		if(depth[i]<0x07ffU)
			{
			sums[i]+=double(depth[i]);
			++counts[i];
			}
	if(numFrames==0)
		firstTime=frame.timeStamp;
	lastTime=frame.timeStamp;
	++numFrames;
	}

}

int main(int argc,char* argv[])
	{
	int cameraIndex=0;
	unsigned int wanted=60;
	const char* imageName=0;
	const char* rawName=0;
	for(int i=1;i<argc;++i)
		{
		if(std::strcmp(argv[i],"-n")==0&&i+1<argc)
			wanted=(unsigned int)(std::atoi(argv[++i]));
		else if(std::strcmp(argv[i],"-o")==0&&i+1<argc)
			imageName=argv[++i];
		else if(std::strcmp(argv[i],"-raw")==0&&i+1<argc)
			rawName=argv[++i];
		else
			cameraIndex=std::atoi(argv[i]);
		}
	
	try
		{
		Kinect::DirectFrameSource* camera=Kinect::openDirectFrameSource(cameraIndex,false);
		Kinect::FrameSource::IntrinsicParameters ips=camera->getIntrinsicParameters();
		const Kinect::Size& size=camera->getActualFrameSize(Kinect::FrameSource::DEPTH);
		width=size[0];
		height=size[1];
		sums.assign(size_t(width)*size_t(height),0.0);
		counts.assign(sums.size(),0U);
		std::cout<<"Camera "<<cameraIndex<<": depth frames are "<<width<<" x "<<height<<std::endl;
		
		camera->startStreaming(0,Misc::createFunctionCall(depthFrame));
		for(int waited=0;waited<150;++waited) // Up to 15 s
			{
			usleep(100000);
			Threads::Mutex::Lock lock(mutex);
			if(numFrames>=wanted)
				break;
			}
		camera->stopStreaming();
		delete camera;
		
		Threads::Mutex::Lock lock(mutex);
		if(numFrames==0)
			{
			std::cout<<"No depth frames arrived in 15 s."<<std::endl;
			return 1;
			}
		std::cout<<"Frames received: "<<numFrames;
		if(numFrames>1&&lastTime>firstTime)
			std::cout<<" at "<<double(numFrames-1)/(lastTime-firstTime)<<" per second";
		std::cout<<std::endl;
		
		/* Average each pixel over the frames in which it had a reading: */
		std::vector<float> mean(sums.size(),-1.0f);
		std::vector<float> valid;
		size_t steady=0;
		for(size_t i=0;i<sums.size();++i)
			if(counts[i]>0)
				{
				mean[i]=float(sums[i]/double(counts[i]));
				valid.push_back(mean[i]);
				if(counts[i]*10U>=numFrames*9U)
					++steady;
				}
		std::cout<<"Pixels with a depth reading: "<<100.0*double(valid.size())/double(sums.size())<<"% in at least one frame, "<<100.0*double(steady)/double(sums.size())<<"% in nine frames out of ten"<<std::endl;
		if(valid.empty())
			return 1;
		std::sort(valid.begin(),valid.end());
		float low=valid[valid.size()/50],median=valid[valid.size()/2],high=valid[valid.size()-1-valid.size()/50];
		std::cout<<"Raw depth values: 2% of pixels below "<<low<<", median "<<median<<", 2% above "<<high<<std::endl;
		
		/* Distances along the camera's viewing direction, in cm: */
		typedef Kinect::FrameSource::IntrinsicParameters::PTransform PTransform;
		typedef PTransform::Point Point;
		struct Distance
			{
			static double of(const PTransform& projection,double x,double y,double depth)
				{
				return -projection.transform(Point(x+0.5,y+0.5,depth))[2];
				}
			};
		std::cout<<"Distance from the camera: nearest 2% within "<<Distance::of(ips.depthProjection,width/2,height/2,low)<<" cm, median "<<Distance::of(ips.depthProjection,width/2,height/2,median)<<" cm, farthest 2% beyond "<<Distance::of(ips.depthProjection,width/2,height/2,high)<<" cm"<<std::endl;
		
		/* Fit a plane z = a*x + b*y + c, in camera space, to the middle half of the view: */
		double sx=0.0,sy=0.0,sz=0.0,sxx=0.0,sxy=0.0,syy=0.0,sxz=0.0,syz=0.0,n=0.0;
		std::vector<Point> points;
		for(unsigned int y=height/4;y<height*3/4;++y)
			for(unsigned int x=width/4;x<width*3/4;++x)
				{
				float d=mean[size_t(y)*size_t(width)+size_t(x)];
				if(d<0.0f)
					continue;
				Point p=ips.depthProjection.transform(Point(double(x)+0.5,double(y)+0.5,double(d)));
				points.push_back(p);
				n+=1.0;
				sx+=p[0];
				sy+=p[1];
				sz+=p[2];
				}
		if(n>=100.0)
			{
			double mx=sx/n,my=sy/n,mz=sz/n;
			for(size_t i=0;i<points.size();++i)
				{
				double dx=points[i][0]-mx,dy=points[i][1]-my,dz=points[i][2]-mz;
				sxx+=dx*dx;
				sxy+=dx*dy;
				syy+=dy*dy;
				sxz+=dx*dz;
				syz+=dy*dz;
				}
			double det=sxx*syy-sxy*sxy;
			double a=(sxz*syy-syz*sxy)/det,b=(syz*sxx-sxz*sxy)/det;
			std::vector<double> residuals;
			for(size_t i=0;i<points.size();++i)
				residuals.push_back(points[i][2]-mz-a*(points[i][0]-mx)-b*(points[i][1]-my));
			std::sort(residuals.begin(),residuals.end());
			double tilt=std::atan(std::sqrt(a*a+b*b))*180.0/3.14159265358979;
			std::cout<<"Middle half of the view: "<<-mz<<" cm from the camera on average, tilted "<<tilt<<" degrees from square-on to the camera"<<std::endl;
			std::cout<<"  It covers about "<<points[points.size()-1][0]-points[0][0]<<" cm across."<<std::endl;
			std::cout<<"  Height relative to the best-fit plane: 2% lower than "<<residuals[residuals.size()/50]<<" cm, 2% higher than "<<residuals[residuals.size()-1-residuals.size()/50]<<" cm"<<std::endl;
			}
		
		if(rawName!=0)
			{
			std::ofstream raw(rawName);
			raw.precision(10);
			raw<<width<<' '<<height<<'\n';
			for(int i=0;i<4;++i)
				{
				for(int j=0;j<4;++j)
					raw<<ips.depthProjection.getMatrix()(i,j)<<' ';
				raw<<'\n';
				}
			raw.precision(6);
			for(unsigned int y=0;y<height;++y)
				{
				for(unsigned int x=0;x<width;++x)
					raw<<mean[size_t(y)*size_t(width)+size_t(x)]<<' ';
				raw<<'\n';
				}
			std::cout<<"Wrote "<<rawName<<std::endl;
			}
		
		if(imageName!=0)
			{
			std::ofstream image(imageName,std::ios::binary);
			image<<"P5\n"<<width<<' '<<height<<"\n255\n";
			for(size_t i=0;i<mean.size();++i)
				{
				unsigned char value=0;
				if(mean[i]>=0.0f)
					{
					float t=(mean[i]-low)/(high>low?high-low:1.0f);
					t=t<0.0f?0.0f:(t>1.0f?1.0f:t);
					value=(unsigned char)(250.0f-220.0f*t);
					}
				image.put(char(value));
				}
			std::cout<<"Wrote "<<imageName<<std::endl;
			}
		}
	catch(const std::runtime_error& err)
		{
		std::cerr<<"GrabDepthFrames: "<<err.what()<<std::endl;
		return 1;
		}
	return 0;
	}
