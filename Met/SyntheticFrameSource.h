/***********************************************************************
SyntheticFrameSource - A 3D camera that sees an analytic sand surface,
used to run the sandbox without a camera or sand. It delivers depth
frames at 30 Hz through the same interface as a real camera, so they
pass through the stock frame filter and everything after it.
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

#ifndef MET_SYNTHETICFRAMESOURCE_INCLUDED
#define MET_SYNTHETICFRAMESOURCE_INCLUDED

#include <string>
#include <vector>
#include <Misc/FunctionCalls.h>
#include <Threads/Thread.h>
#include <Threads/Mutex.h>
#include <Realtime/Time.h>
#include <Kinect/FrameBuffer.h>
#include <Kinect/FrameSource.h>

#include "SyntheticField.h"

namespace Met {

class SyntheticFrameSource:public Kinect::FrameSource
	{
	/* Elements: */
	private:
	Kinect::Size depthSize,colorSize;
	Threads::Mutex fieldMutex; // Protects the exact depth image
	std::vector<double> exact; // Exact fractional raw depth of each pixel
	double noise; // Amplitude of per-frame depth noise in raw depth units
	volatile bool keepRunning;
	StreamingCallback* depthStreamingCallback;
	Threads::Thread streamingThread;
	
	/* Private methods: */
	void* streamingThreadMethod(void)
		{
		unsigned int seed=12345U;
		Realtime::TimePointMonotonic next;
		unsigned int frameIndex=0;
		while(keepRunning)
			{
			Kinect::FrameBuffer frame(depthSize,depthSize.volume()*sizeof(DepthPixel));
			frame.timeStamp=double(frameIndex++)/30.0;
			DepthPixel* dPtr=frame.getData<DepthPixel>();
			{
			Threads::Mutex::Lock fieldLock(fieldMutex);
			for(size_t i=0;i<exact.size();++i)
				{
				/* Add noise before rounding, so the frame filter's averaging recovers fractional depths as it does with a real camera: */
				seed=seed*1664525U+1013904223U;
				double d=exact[i]+(double(seed>>8)/16777216.0-0.5)*2.0*noise+0.5;
				dPtr[i]=d<0.0?0:(d>2046.0?2046:DepthPixel(d));
				}
			}
			if(depthStreamingCallback!=0)
				(*depthStreamingCallback)(frame);
			
			next+=Realtime::TimeVector(1.0/30.0);
			Realtime::TimePointMonotonic::sleep(next);
			}
		return 0;
		}
	
	/* Constructors and destructors: */
	public:
	SyntheticFrameSource(const std::string& fieldSpec,double sNoise =0.5)
		:depthSize(SyntheticCamera::width,SyntheticCamera::height),colorSize(SyntheticCamera::width,SyntheticCamera::height),
		 exact(size_t(SyntheticCamera::width)*size_t(SyntheticCamera::height)),
		 noise(sNoise),
		 keepRunning(false),depthStreamingCallback(0)
		{
		setField(fieldSpec);
		}
	virtual ~SyntheticFrameSource(void)
		{
		stopStreaming();
		}
	
	/* Methods from class Kinect::FrameSource: */
	virtual IntrinsicParameters getIntrinsicParameters(void)
		{
		IntrinsicParameters result;
		double m[16];
		SyntheticCamera::depthProjection(m);
		result.depthProjection=IntrinsicParameters::PTransform::fromRowMajor(m);
		result.colorProjection=IntrinsicParameters::PTransform::identity;
		result.updateTransforms();
		return result;
		}
	virtual ExtrinsicParameters getExtrinsicParameters(void)
		{
		return ExtrinsicParameters::identity;
		}
	virtual const Kinect::Size& getActualFrameSize(int sensor) const
		{
		return sensor==DEPTH?depthSize:colorSize;
		}
	virtual void startStreaming(StreamingCallback* newColorStreamingCallback,StreamingCallback* newDepthStreamingCallback)
		{
		/* There is no color stream: */
		delete newColorStreamingCallback;
		depthStreamingCallback=newDepthStreamingCallback;
		keepRunning=true;
		streamingThread.start(this,&SyntheticFrameSource::streamingThreadMethod);
		}
	virtual void stopStreaming(void)
		{
		if(keepRunning)
			{
			keepRunning=false;
			streamingThread.join();
			}
		delete depthStreamingCallback;
		depthStreamingCallback=0;
		}
	
	/* New methods: */
	void setField(const std::string& fieldSpec) // Replaces the sand surface; throws an exception and keeps the old surface if the description is malformed
		{
		SyntheticField field(fieldSpec);
		std::vector<double> newExact(exact.size());
		for(unsigned int y=0;y<SyntheticCamera::height;++y)
			for(unsigned int x=0;x<SyntheticCamera::width;++x)
				newExact[size_t(y)*SyntheticCamera::width+x]=SyntheticCamera::pixelRawDepth(field,x,y);
		Threads::Mutex::Lock fieldLock(fieldMutex);
		exact.swap(newExact);
		}
	};

}

#endif
