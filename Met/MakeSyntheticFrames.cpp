/***********************************************************************
MakeSyntheticFrames - Utility to write a pair of 3D video files, in the
Kinect package's own format, showing an analytic sand surface. The files
can be played back by an unmodified SARndbox with its -f option.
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

#include <stdlib.h>
#include <string>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <Misc/SizedTypes.h>
#include <Misc/Marshaller.h>
#include <IO/File.h>
#include <IO/OpenFile.h>
#include <Geometry/GeometryMarshallers.h>
#include <Kinect/FrameBuffer.h>
#include <Kinect/FrameSource.h>
#include <Kinect/DepthFrameWriter.h>

#include "SyntheticField.h"

int main(int argc,char* argv[])
	{
	if(argc<3)
		{
		std::cout<<"Usage: "<<argv[0]<<" <output file name prefix> <field> [seconds] [noise]"<<std::endl;
		std::cout<<"  Writes <prefix>.color, <prefix>.depth, and <prefix>.BoxLayout.txt"<<std::endl;
		std::cout<<"  <field> is a list of features separated by semicolons, for example"<<std::endl;
		std::cout<<"    \"low:0,0,6,25\"   a bowl-shaped low, 6 cm deep, 25 cm radius, in the center"<<std::endl;
		std::cout<<"    \"low:-20,0,5,20;high:25,5,4,20\""<<std::endl;
		std::cout<<"    \"tilt:0.1,0\"     a plane rising 1 cm per 10 cm toward +x"<<std::endl;
		std::cout<<"  [seconds] is the length of the recording, default 20"<<std::endl;
		std::cout<<"  [noise] is the amplitude of per-frame depth noise in raw depth units, default 0.5"<<std::endl;
		return 1;
		}
	
	try
		{
		typedef Met::SyntheticCamera Cam;
		typedef Kinect::FrameSource::IntrinsicParameters IPs;
		
		std::string prefix=argv[1];
		Met::SyntheticField field(argv[2]);
		double seconds=argc>3?atof(argv[3]):20.0;
		double noise=argc>4?atof(argv[4]):0.5;
		Kinect::Size size(Cam::width,Cam::height);
		
		/* Open the two files and write their headers, following Kinect::FrameSaver: */
		IO::FilePtr colorFile=IO::openFile((prefix+".color").c_str(),IO::File::WriteOnly);
		colorFile->setEndianness(Misc::LittleEndian);
		IO::FilePtr depthFile=IO::openFile((prefix+".depth").c_str(),IO::File::WriteOnly);
		depthFile->setEndianness(Misc::LittleEndian);
		colorFile->write<Misc::UInt32>(2);
		depthFile->write<Misc::UInt32>(6);
		for(int i=0;i<3;++i)
			depthFile->write<Misc::SInt32>(0); // No per-pixel depth correction
		depthFile->write<Misc::UInt8>(0); // Lossless depth compression
		
		IPs ips;
		double dm[16];
		Cam::depthProjection(dm);
		ips.depthProjection=IPs::PTransform::fromRowMajor(dm);
		ips.colorProjection=IPs::PTransform::identity;
		IPs::writeLensDistortion(ips.colorLensDistortion,*colorFile);
		Misc::Marshaller<IPs::PTransform>::write(ips.colorProjection,*colorFile);
		IPs::writeLensDistortion(ips.depthLensDistortion,*depthFile);
		Misc::Marshaller<IPs::PTransform>::write(ips.depthProjection,*depthFile);
		Misc::Marshaller<Kinect::FrameSource::ExtrinsicParameters>::write(Kinect::FrameSource::ExtrinsicParameters::identity,*depthFile);
		
		/* Calculate the exact fractional raw depth of every pixel once: */
		double* exact=new double[Cam::width*Cam::height];
		for(unsigned int y=0;y<Cam::height;++y)
			for(unsigned int x=0;x<Cam::width;++x)
				exact[y*Cam::width+x]=Cam::pixelRawDepth(field,x,y);
		
		/*******************************************************************
		Write a color stream with no frames. A header size of zero tells
		Kinect::ColorFrameReader that the stream has no Theora data.
		Kinect::ColorFrameWriter is not used here because, as of Vrui 14.1,
		Video::TheoraPacket::write and ::read disagree about field sizes on
		64-bit hosts, so color streams it writes cannot be read back.
		*******************************************************************/
		
		colorFile->write<Misc::UInt32>(Misc::UInt32(Cam::width));
		colorFile->write<Misc::UInt32>(Misc::UInt32(Cam::height));
		colorFile->write<Misc::UInt32>(0);
		
		{
		Kinect::DepthFrameWriter depthWriter(*depthFile,size);
		
		/* Write depth frames at 30 Hz: */
		unsigned int numFrames=(unsigned int)(seconds*30.0+0.5);
		unsigned int seed=12345U;
		for(unsigned int frame=0;frame<numFrames;++frame)
			{
			Kinect::FrameBuffer depth(size,Cam::width*Cam::height*sizeof(Kinect::FrameSource::DepthPixel));
			depth.timeStamp=double(frame)/30.0;
			Kinect::FrameSource::DepthPixel* dPtr=depth.getData<Kinect::FrameSource::DepthPixel>();
			for(unsigned int i=0;i<Cam::width*Cam::height;++i)
				{
				/* Add noise before rounding, so the frame filter's averaging recovers fractional depths as it does with a real camera: */
				seed=seed*1664525U+1013904223U;
				double n=(double(seed>>8)/16777216.0-0.5)*2.0*noise;
				double d=exact[i]+n+0.5;
				dPtr[i]=d<0.0?0:(d>2046.0?2046:Kinect::FrameSource::DepthPixel(d));
				}
			depthWriter.writeFrame(depth);
			}
		}
		delete[] exact;
		
		/* Write the matching box layout file: base plane and the four box corners in camera space: */
		std::ofstream layout((prefix+".BoxLayout.txt").c_str());
		double hw=Cam::boxWidth()*0.5,hh=Cam::boxHeight()*0.5,z=-Cam::baseDistance();
		layout<<"(0.0, 0.0, 1.0), "<<z<<std::endl;
		layout<<"("<<-hw<<", "<<-hh<<", "<<z<<")"<<std::endl;
		layout<<"("<<hw<<", "<<-hh<<", "<<z<<")"<<std::endl;
		layout<<"("<<-hw<<", "<<hh<<", "<<z<<")"<<std::endl;
		layout<<"("<<hw<<", "<<hh<<", "<<z<<")"<<std::endl;
		}
	catch(const std::runtime_error& err)
		{
		std::cerr<<"MakeSyntheticFrames: "<<err.what()<<std::endl;
		return 1;
		}
	
	return 0;
	}
