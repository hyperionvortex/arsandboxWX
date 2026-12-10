/***********************************************************************
MetMode - The sandbox's meteorology mode.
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

#include "MetMode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <Misc/MessageLogger.h>
#include <Misc/StandardValueCoders.h>
#include <Misc/CompoundValueCoders.h>
#include <IO/OpenFile.h>
#include <IO/ValueSource.h>
#include <Geometry/Point.h>
#include <Geometry/Vector.h>
#include <GL/gl.h>
#include <GL/GLContextData.h>
#include <GL/GLFont.h>
#include <GL/Extensions/GLARBFragmentShader.h>
#include <GL/Extensions/GLARBMultitexture.h>
#include <GL/Extensions/GLARBTextureFloat.h>
#include <GL/Extensions/GLARBVertexShader.h>
#include <Vrui/Vrui.h>
#include <Vrui/VRWindow.h>

#include "../TextureTracker.h"
#include "../ShaderHelper.h"
#include "../DepthImageRenderer.h"

namespace Met {

namespace {

/****************
Helper functions:
****************/

bool is(const std::string& token,const char* pattern)
	{
	return strcasecmp(token.c_str(),pattern)==0;
	}

bool setSwitch(bool& value,const std::vector<std::string>& tokens) // Applies an on / off / toggle argument to a switch; returns false if the argument is malformed
	{
	if(tokens.size()==1||is(tokens[1],"toggle"))
		value=!value;
	else if(is(tokens[1],"on"))
		value=true;
	else if(is(tokens[1],"off"))
		value=false;
	else
		return false;
	return true;
	}

double clampValue(double value,double min,double max)
	{
	return value<min?min:(value>max?max:value);
	}

}

/**********************************
Methods of class MetMode::DataItem:
**********************************/

MetMode::DataItem::DataItem(void)
	:fieldTexture(0),fieldVersion(0),
	 fillMapTexture(0),fillMapVersion(0),
	 overlayMapTexture(0),overlayMapVersion(0)
	{
	glGenTextures(1,&fieldTexture);
	glGenTextures(1,&fillMapTexture);
	glGenTextures(1,&overlayMapTexture);
	}

MetMode::DataItem::~DataItem(void)
	{
	glDeleteTextures(1,&fieldTexture);
	glDeleteTextures(1,&fillMapTexture);
	glDeleteTextures(1,&overlayMapTexture);
	}

/************************
Methods of class MetMode:
************************/

void* MetMode::processingThreadMethod(void)
	{
	unsigned int lastVersion=0;
	Grid heightSum(gridSize[0],gridSize[1]),heightCount(gridSize[0],gridSize[1]),height(gridSize[0],gridSize[1]);
	bool haveHeight=false;
	unsigned int lastFrameVersion=0;
	
	while(true)
		{
		Kinect::FrameBuffer frame;
		unsigned int frameVersion;
		Preset preset;
		double sigma1,sigma2;
		{
		Threads::MutexCond::Lock inputLock(inputCond);
		while(keepRunning&&lastVersion==inputVersion)
			inputCond.wait(inputLock);
		if(!keepRunning)
			break;
		lastVersion=inputVersion;
		frame=inputFrame;
		frameVersion=inputFrameVersion;
		preset=processPreset;
		sigma1=processSigma1;
		sigma2=processSigma2;
		}
		
		if(frameVersion!=lastFrameVersion)
			{
			/*****************************************************************
			Resample the filtered depth frame, which is aligned with the
			camera, onto the grid, which is aligned with the box: unproject
			every depth pixel into box space and average the heights of all
			pixels landing in each cell.
			*****************************************************************/
			
			lastFrameVersion=frameVersion;
			std::fill(heightSum.values.begin(),heightSum.values.end(),0.0f);
			std::fill(heightCount.values.begin(),heightCount.values.end(),0.0f);
			const float* dPtr=frame.getData<float>();
			unsigned int frameWidth=frame.getSize(0),frameHeight=frame.getSize(1);
			const double* m=boxFromDepth;
			double cellX=double(gridSize[0])/boxSize[0];
			double cellY=double(gridSize[1])/boxSize[1];
			for(unsigned int y=0;y<frameHeight;++y)
				{
				double py=double(y)+0.5;
				for(unsigned int x=0;x<frameWidth;++x,++dPtr)
					{
					double px=double(x)+0.5;
					double d=double(*dPtr);
					double w=m[12]*px+m[13]*py+m[14]*d+m[15];
					double bx=(m[0]*px+m[1]*py+m[2]*d+m[3])/w;
					double by=(m[4]*px+m[5]*py+m[6]*d+m[7])/w;
					double bz=(m[8]*px+m[9]*py+m[10]*d+m[11])/w;
					int cx=int(floor((bx+boxSize[0]*0.5)*cellX));
					int cy=int(floor((by+boxSize[1]*0.5)*cellY));
					if(cx>=0&&cx<gridSize[0]&&cy>=0&&cy<gridSize[1])
						{
						heightSum(cx,cy)+=float(bz);
						heightCount(cx,cy)+=1.0f;
						}
					}
				}
			
			/* Average, then fill cells the camera did not see from their neighbors: */
			int numEmpty=0;
			for(size_t i=0;i<height.values.size();++i)
				{
				if(heightCount.values[i]>0.0f)
					height.values[i]=heightSum.values[i]/heightCount.values[i];
				else
					++numEmpty;
				}
			for(int pass=0;numEmpty>0&&numEmpty<gridSize[0]*gridSize[1]&&pass<gridSize[0]+gridSize[1];++pass)
				{
				std::vector<float> newCount(heightCount.values);
				numEmpty=0;
				for(int y=0;y<gridSize[1];++y)
					for(int x=0;x<gridSize[0];++x)
						if(heightCount(x,y)==0.0f)
							{
							float sum=0.0f;
							int count=0;
							for(int dy=-1;dy<=1;++dy)
								for(int dx=-1;dx<=1;++dx)
									{
									int nx=x+dx,ny=y+dy;
									if(nx>=0&&nx<gridSize[0]&&ny>=0&&ny<gridSize[1]&&heightCount(nx,ny)>0.0f)
										{
										sum+=height(nx,ny);
										++count;
										}
									}
							if(count>0)
								{
								height(x,y)=sum/float(count);
								newCount[size_t(y)*size_t(gridSize[0])+size_t(x)]=1.0f;
								}
							else
								++numEmpty;
							}
				heightCount.values.swap(newCount);
				}
			if(numEmpty==gridSize[0]*gridSize[1])
				std::fill(height.values.begin(),height.values.end(),0.0f);
			haveHeight=true;
			}
		
		if(haveHeight)
			{
			/* Derive all fields and post them to the foreground thread: */
			Result& result=results.startNewValue();
			result.preset=preset;
			calcFields(height,preset,mapWidth*1000.0/double(gridSize[0]),sigma1*1000.0,sigma2*1000.0,result.fields);
			findExtrema(result.fields.value,extremaRadius,int(ceil(borderWidth/mapWidth*double(gridSize[0]))),float(markerProminence*preset.contourInterval),result.extrema);
			results.postNewValue();
			Vrui::requestUpdate();
			}
		}
	
	return 0;
	}

void MetMode::pushProcessSettings(void)
	{
	Threads::MutexCond::Lock inputLock(inputCond);
	processPreset=state.presets[state.preset];
	processSigma1=state.sigma1;
	processSigma2=state.sigma2;
	++inputVersion;
	inputCond.signal();
	}

int MetMode::wantedOverlayKind(void) const
	{
	if(haveTarget&&state.difference!=0)
		return state.difference==1?3:4;
	if(state.advection&&state.temperature!=0)
		return 5;
	if(state.vorticityAdvection)
		return 6;
	return state.vorticity?1:(state.convergence?2:0);
	}

void MetMode::buildTemperature(void)
	{
	/* Temperature falls toward the pole: evenly, or mostly across a front through the middle of the box. It is 0 degrees C at the box center either way: */
	temperatureGrid.resize(gridSize[0],gridSize[1]);
	double cellKm=mapWidth/double(gridSize[0]);
	for(int y=0;y<gridSize[1];++y)
		{
		/* Colder toward the pole, which is the far wall in the northern hemisphere and the near wall in the southern: */
		double north=(double(y)+0.5-double(gridSize[1])*0.5)*cellKm*(state.dynamics.latitude<0.0?-1.0:1.0);
		double t=state.temperature==2?-0.5*frontContrast*tanh(north/frontWidth)-temperatureGradient*0.25*north/1000.0:-temperatureGradient*north/1000.0;
		for(int x=0;x<gridSize[0];++x)
			temperatureGrid(x,y)=float(t);
		}
	}

void MetMode::updateTargetFields(void)
	{
	if(!haveTarget)
		return;
	calcFields(target.heightCm,state.presets[state.preset],mapWidth*1000.0/double(gridSize[0]),state.sigma1*1000.0,state.sigma2*1000.0,targetFields);
	++fieldVersion;
	}

void MetMode::applyTarget(void)
	{
	target=pendingTarget;
	if(target.heightCm.width!=gridSize[0]||target.heightCm.height!=gridSize[1])
		{
		Grid resampled;
		resampleGrid(target.heightCm,gridSize[0],gridSize[1],resampled);
		target.heightCm=resampled;
		}
	haveTarget=true;
	haveScore=false;
	
	/* Show the sand the way the printed map shows the target: */
	state.preset=target.preset.kind==Preset::UpperAir?0:1;
	state.presets[state.preset]=target.preset;
	if(target.haveFillRange)
		{
		state.fillRange[state.preset][0]=target.fillRange[0];
		state.fillRange[state.preset][1]=target.fillRange[1];
		}
	state.dynamics.friction=state.preset==1;
	for(size_t i=0;i<colormapNames.size();++i)
		if(colormapNames[i]==target.colormap&&int(i)!=state.colormap)
			{
			state.colormap=int(i);
			loadColorMap(colormapNames[i],fillMaps[0]);
			fillMaps[1]=fillMaps[0];
			++fillMapVersion;
			colormapFade=Fade(0.0f);
			}
	state.targetContours=false;
	state.difference=0;
	state.showScore=false;
	barbSteps.clear();
	pushProcessSettings();
	updateTargetFields();
	}

void MetMode::clearTarget(void)
	{
	haveTarget=false;
	haveScore=false;
	for(int i=0;i<2;++i)
		{
		state.presets[i]=defaults.presets[i];
		state.fillRange[i][0]=defaults.fillRange[i][0];
		state.fillRange[i][1]=defaults.fillRange[i][1];
		}
	state.targetContours=false;
	state.difference=0;
	state.showScore=false;
	barbSteps.clear();
	pushProcessSettings();
	++fieldVersion;
	}

bool MetMode::challengeCommand(const std::vector<std::string>& tokens)
	{
	if(tokens.size()<2)
		return false;
	const std::string& sub=tokens[1];
	std::vector<std::string> rest(tokens.begin()+1,tokens.end());
	if(is(sub,"load")&&tokens.size()==3)
		{
		/* A bare name is looked up in the target directory: */
		std::string fileName=tokens[2];
		if(fileName.find('/')==std::string::npos)
			{
			fileName=targetDir+"/"+fileName;
			if(fileName.size()<4||fileName.compare(fileName.size()-4,4,".mst")!=0)
				fileName+=".mst";
			}
		try
			{
			loadTarget(fileName.c_str(),pendingTarget);
			}
		catch(const std::runtime_error& err)
			{
			challengeMessage=err.what();
			Misc::formattedUserWarning("MetMode: %s",err.what());
			return true;
			}
		challengeMessage="Loaded "+pendingTarget.name;
		if(state.active)
			{
			/* Swap targets while the surface is dark: */
			pendingAction=3;
			brightness.target=0.0f;
			}
		else
			applyTarget();
		}
	else if(is(sub,"clear")&&tokens.size()==2)
		{
		if(haveTarget)
			{
			challengeMessage="Target cleared";
			if(state.active)
				{
				pendingAction=4;
				brightness.target=0.0f;
				}
			else
				clearTarget();
			}
		}
	else if(!haveTarget)
		challengeMessage="No target is loaded";
	else if(is(sub,"start")&&tokens.size()==2)
		{
		/* Begin a round: nothing of the target is shown: */
		state.targetContours=false;
		state.difference=0;
		state.showScore=false;
		haveScore=false;
		challengeMessage="Started "+target.name;
		}
	else if(is(sub,"hint")||is(sub,"reveal"))
		return setSwitch(state.targetContours,rest);
	else if(is(sub,"style")&&tokens.size()==3)
		{
		/* How the score is worded: the numbers, or a rating from 1 to 5 for younger groups: */
		if(is(tokens[2],"simple"))
			state.simpleScore=true;
		else if(is(tokens[2],"full"))
			state.simpleScore=false;
		else if(is(tokens[2],"toggle"))
			state.simpleScore=!state.simpleScore;
		else
			return false;
		challengeMessage=state.simpleScore?"Score shown as a rating from 1 to 5":"Score shown in full";
		}
	else if(is(sub,"difference")&&tokens.size()==3)
		{
		if(is(tokens[2],"off"))
			state.difference=0;
		else if(is(tokens[2],"height"))
			state.difference=1;
		else if(is(tokens[2],"vorticity"))
			state.difference=2;
		else if(is(tokens[2],"next"))
			state.difference=(state.difference+1)%3;
		else
			return false;
		}
	else if(is(sub,"score")&&tokens.size()==3&&is(tokens[2],"off"))
		state.showScore=false;
	else if(is(sub,"score")&&tokens.size()==2)
		{
		/* Score the most recent filtered sand surface; the depth filter holds the last steady value wherever hands are in the way: */
		const Preset& preset=state.presets[state.preset];
		if(!haveResult)
			challengeMessage="No sand surface has been read yet";
		else if((target.preset.kind==Preset::UpperAir?0:1)!=state.preset)
			challengeMessage="Switch back to the target's preset before scoring";
		else if(results.getLockedValue().preset.refValue!=preset.refValue||results.getLockedValue().preset.scalePerCm!=preset.scalePerCm)
			challengeMessage="The sand is still being re-read; score again";
		else
			{
			score=calcScore(results.getLockedValue().fields,targetFields,preset,state.dynamics,int(ceil(borderWidth/mapWidth*double(gridSize[0]))));
			haveScore=true;
			state.showScore=true;
			challengeMessage="Scored "+target.name;
			}
		}
	else
		return false;
	return true;
	}

void MetMode::loadColorMap(const std::string& name,MetMode::ColorMap& colorMap) const
	{
	/* Read the color map's keys; the file has one "value red green blue" row per key, like SARndbox's height color maps: */
	std::vector<double> keys;
	std::vector<double> colors;
	try
		{
		std::string fileName=name[0]=='/'?name:colormapDir+"/"+name+".cpt";
		IO::ValueSource source(IO::openFile(fileName.c_str()));
		source.setPunctuation("\n");
		source.skipWs();
		while(!source.eof())
			{
			keys.push_back(source.readNumber());
			for(int i=0;i<3;++i)
				colors.push_back(source.readNumber()/255.0);
			if(!source.isLiteral('\n'))
				throw std::runtime_error("malformed color map row");
			}
		if(keys.size()<2)
			throw std::runtime_error("fewer than two rows");
		}
	catch(const std::runtime_error& err)
		{
		Misc::formattedUserWarning("MetMode: Cannot read color map %s due to exception %s; using gray instead",name.c_str(),err.what());
		keys.clear();
		colors.clear();
		keys.push_back(0.0);
		keys.push_back(1.0);
		for(int i=0;i<3;++i)
			colors.push_back(0.15);
		for(int i=0;i<3;++i)
			colors.push_back(0.95);
		}
	
	/* Resample the keys onto 256 evenly spaced entries across the key range: */
	colorMap.resize(256*3);
	size_t key=0;
	for(int i=0;i<256;++i)
		{
		double v=keys.front()+(keys.back()-keys.front())*double(i)/255.0;
		while(key+2<keys.size()&&v>keys[key+1])
			++key;
		double t=clampValue((v-keys[key])/(keys[key+1]-keys[key]),0.0,1.0);
		for(int c=0;c<3;++c)
			colorMap[size_t(i)*3+size_t(c)]=GLfloat(colors[key*3+size_t(c)]*(1.0-t)+colors[(key+1)*3+size_t(c)]*t);
		}
	}

void MetMode::updateTargets(void)
	{
	fillOpacity.target=state.fill?1.0f:0.0f;
	overlayOpacity.target=(overlayKind!=0&&overlayKind==wantedOverlayKind())?0.85f:0.0f; // A change of overlay fades out first; frame() then swaps and fades back in
	targetOpacity.target=(haveTarget&&state.targetContours)||state.temperature!=0?1.0f:0.0f; // The dashed layer shows the fixed temperature field when there is one
	challengeOpacity.target=haveTarget&&(state.legend||state.showScore)?1.0f:0.0f;
	contourOpacity.target=state.contours?1.0f:0.0f;
	barbOpacity.target=state.barbs?1.0f:0.0f;
	markerOpacity.target=state.markers?1.0f:0.0f;
	labelOpacity.target=state.labels&&state.contours?1.0f:0.0f;
	legendOpacity.target=state.legend?1.0f:0.0f;
	}

void MetMode::updateBarbs(void)
	{
	barbInstances.clear();
	if(!haveResult)
		return;
	const Result& result=results.getLockedValue();
	const Fields& fields=result.fields;
	
	/* Place barbs on a regular grid centered in the box, staying out of the border band: */
	double spacing=state.barbSpacing/mapWidth*boxSize[0]; // cm
	if(spacing<1.0)
		spacing=1.0;
	double border=borderWidth/mapWidth*boxSize[0];
	int nx=int(floor((boxSize[0]-2.0*border)/spacing))+1;
	int ny=int(floor((boxSize[1]-2.0*border)/spacing))+1;
	if(nx<1||ny<1)
		return;
	if(barbSteps.size()!=size_t(nx)*size_t(ny))
		barbSteps.assign(size_t(nx)*size_t(ny),-1);
	double x0=-0.5*double(nx-1)*spacing;
	double y0=-0.5*double(ny-1)*spacing;
	double cellsPerCm=double(gridSize[0])/boxSize[0];
	const Preset& preset=result.preset;
	for(int iy=0;iy<ny;++iy)
		for(int ix=0;ix<nx;++ix)
			{
			double bx=x0+double(ix)*spacing;
			double by=y0+double(iy)*spacing;
			double gx=(bx+boxSize[0]*0.5)*cellsPerCm-0.5;
			double gy=(by+boxSize[1]*0.5)*cellsPerCm-0.5;
			if(!gradientBalanceExists(fields.curvature.sample(gx,gy),preset,state.dynamics))
				continue; // No balanced wind here: the area is marked instead
			Wind wind=calcWind(fields.gradX.sample(gx,gy),fields.gradY.sample(gx,gy),fields.curvature.sample(gx,gy),preset,state.dynamics);
			double speed=wind.speed();
			int& step=barbSteps[size_t(iy)*size_t(nx)+size_t(ix)];
			step=barbStep(speed*msToKnots,step);
			if(step>40)
				step=40; // Displayed barbs are capped at 200 kt
			BarbInstance barb;
			barb.x=float(bx);
			barb.y=float(by);
			barb.z=float((double(fields.value.sample(gx,gy))-preset.refValue)/preset.scalePerCm);
			barb.dx=speed>0.0?float(wind.u/speed):1.0f;
			barb.dy=speed>0.0?float(wind.v/speed):0.0f;
			barb.step=step;
			barbInstances.push_back(barb);
			}
	}

void MetMode::collectLabels(const Grid& value,const Preset& preset,std::vector<LabelInstance>& labels) const
	{
	/* Walk along two east-west lines, away from the middle of the box where highs and lows tend to sit, and label each contour where it crosses: */
	int border=int(ceil(borderWidth/mapWidth*double(gridSize[0])));
	double cmPerCell=boxSize[0]/double(gridSize[0]);
	for(int line=0;line<2;++line)
		{
		int y=line==0?gridSize[1]*3/10:gridSize[1]*7/10;
		double lastLabelX=-1.0e10;
		for(int x=border;x<gridSize[0]-border-1;++x)
			{
			double v0=(double(value(x,y))-preset.refValue)/preset.contourInterval;
			double v1=(double(value(x+1,y))-preset.refValue)/preset.contourInterval;
			double level=floor(v0<v1?v1:v0);
			if((v0<level)!=(v1<level)&&v0!=v1)
				{
				double t=(level-v0)/(v1-v0);
				double bx=(double(x)+0.5+t)*cmPerCell-boxSize[0]*0.5;
				if(bx-lastLabelX>=double(labelSpacing))
					{
					LabelInstance label;
					label.x=float(bx);
					label.y=float((double(y)+0.5)*boxSize[1]/double(gridSize[1])-boxSize[1]*0.5);
					label.value=float(preset.refValue+level*preset.contourInterval);
					label.z=float((double(label.value)-preset.refValue)/preset.scalePerCm);
					labels.push_back(label);
					lastLabelX=bx;
					}
				}
			}
		}
	}

void MetMode::updateLabels(void)
	{
	labelInstances.clear();
	targetLabelInstances.clear();
	if(!haveResult)
		return;
	const Result& result=results.getLockedValue();
	collectLabels(result.fields.value,result.preset,labelInstances);
	
	/* The challenge target's dashed contours get labels too, so they can be matched to the printed map: */
	if(haveTarget&&state.targetContours&&state.temperature==0&&targetFields.value.values.size()==result.fields.value.values.size())
		collectLabels(targetFields.value,result.preset,targetLabelInstances);
	}

namespace {

inline GLfloat toOutput(GLfloat c,bool linearOutput) // Converts an sRGB color component to what the frame buffer expects
	{
	if(!linearOutput)
		return c;
	return c<=0.04045f?c/12.92f:powf((c+0.055f)/1.055f,2.4f);
	}

}

void MetMode::drawLegend(bool linearOutput) const
	{
	/*********************************************************************
	The legend is a strip along the south wall, inside the masked border
	band so it never covers data, facing the side where the keypad sits.
	*********************************************************************/
	
	const Preset& preset=state.presets[state.preset];
	GLfloat alpha=legendOpacity.current*brightness.current;
	float left=float(-boxSize[0]*0.5),bottom=float(-boxSize[1]*0.5);
	float stripHeight=float(borderWidth/mapWidth*boxSize[0]);
	float rowHeight=stripHeight*0.5f;
	float th=rowHeight*0.72f<textHeight?rowHeight*0.72f:textHeight;
	float margin=th*0.6f;
	
	/* The dark patch: */
	glColor4f(0.0f,0.0f,0.0f,0.8f*alpha);
	glBegin(GL_QUADS);
	glVertex3f(left,bottom,0.0f);
	glVertex3f(-left,bottom,0.0f);
	glVertex3f(-left,bottom+stripHeight,0.0f);
	glVertex3f(left,bottom+stripHeight,0.0f);
	glEnd();
	
	font->setTextHeight(th);
	font->setHAlignment(GLFont::Left);
	font->setVAlignment(GLFont::VCenter);
	font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha)); // The font modulates the whole string by its background opacity
	font->setForegroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
	char text[256];
	
	/* Top row: what the sand represents, and the wind balance: */
	float y=bottom+rowHeight*1.5f;
	float x=0.0f;
	float rowStart=0.0f;
	
	/* Each row is laid out twice: once to measure it, once to draw it centered: */
	for(int pass=0;pass<2;++pass)
	{
	bool draw=pass==1;
	x=draw?rowStart:0.0f;
	if(preset.kind==Preset::UpperAir)
		snprintf(text,sizeof(text),"%s level: %g hPa height, contours every %g m",preset.level>600.0?"Lower":"Upper",preset.level,preset.contourInterval);
	else
		snprintf(text,sizeof(text),"Surface: sea-level pressure, contours every %g hPa",preset.contourInterval);
	if(draw)
		font->drawString(GLFont::Vector(x,y,0.0f),text);
	x+=font->calcStringSize(text)[0]+margin*3.0f;
	
	double lat=state.dynamics.latitude;
	char dynamics[160];
	bool weakCoriolis=fabs(2.0*earthOmega*sin(lat*pi/180.0))<state.dynamics.minRate; // Too near the Equator for Coriolis to matter
	if(!state.dynamics.coriolis)
		snprintf(dynamics,sizeof(dynamics),"Coriolis OFF: wind blows straight toward lower %s",preset.kind==Preset::UpperAir?"heights":"pressure");
	else if(weakCoriolis)
		snprintf(dynamics,sizeof(dynamics),"Coriolis ON  %g %s: too weak this near the Equator to matter",fabs(lat),lat>0.0?"N":(lat<0.0?"S":""));
	else
		snprintf(dynamics,sizeof(dynamics),"Coriolis ON  %g %s",fabs(lat),lat>0.0?"N":(lat<0.0?"S":""));
	const char* balance=state.dynamics.gradient?"Gradient wind":"Geostrophic wind";
	if(state.temperature!=0)
		snprintf(text,sizeof(text),"%s   %s   Dashed: temperature every %g C, fixed in place",balance,dynamics,isothermInterval);
	else if(haveNoBalance)
		snprintf(text,sizeof(text),"%s   %s   Hatched: no balanced wind, the high is too sharp",balance,dynamics);
	else if(state.dynamics.friction&&!preset.frictionApplies())
		snprintf(text,sizeof(text),"%s   %s   Friction ON: no effect at this level",balance,dynamics);
	else if(state.dynamics.friction&&state.dynamics.coriolis&&!weakCoriolis)
		snprintf(text,sizeof(text),"%s   %s   Friction ON: wind crosses contours at %.0f deg",balance,dynamics,state.dynamics.crossAngle(true));
	else if(state.dynamics.friction)
		snprintf(text,sizeof(text),"%s   %s   Friction ON",balance,dynamics);
	else
		snprintf(text,sizeof(text),"%s   %s   Friction OFF",balance,dynamics);
	if(draw)
		if(draw)
			font->drawString(GLFont::Vector(x,y,0.0f),text);
	x+=font->calcStringSize(text)[0];
	rowStart=-x*0.5f;
	}
	
	/* Bottom row: color bars, barb key, frame time: */
	y=bottom+rowHeight*0.5f;
	float barLength=th*7.0f,barHeight=th*0.9f;
	for(int pass=0;pass<2;++pass)
	{
	bool draw=pass==1;
	x=draw?rowStart:0.0f;
	for(int bar=0;bar<2;++bar)
		{
		bool show=bar==0?(state.fill&&overlayKind==0):overlayKind!=0; // The fill's bar only while nothing covers the fill
		if(!show)
			continue;
		const ColorMap& map=bar==0?fillMaps[colormapFade.current>0.5f?1:0]:overlayMaps[overlayMapRow(overlayKind)];
		if(bar==0&&state.shadeSpeed)
			snprintf(text,sizeof(text),"0");
		else if(bar==0)
			snprintf(text,sizeof(text),"%g",state.fillRange[state.preset][0]);
		else
			snprintf(text,sizeof(text),"%g",overlayKind==3?-differenceIntervals*preset.contourInterval:(overlayKind==5?-advectionMax:(overlayKind==6?-vorticityAdvectionMax:-overlayMax)));
		if(draw)
			font->drawString(GLFont::Vector(x,y,0.0f),text);
		x+=font->calcStringSize(text)[0]+margin*0.5f;
		glBegin(GL_QUAD_STRIP);
		for(int i=0;draw&&i<=32;++i)
			{
			int index=i*255/32;
			glColor4f(toOutput(map[size_t(index)*3],linearOutput),toOutput(map[size_t(index)*3+1],linearOutput),toOutput(map[size_t(index)*3+2],linearOutput),alpha);
			float bx=x+barLength*float(i)/32.0f;
			glVertex3f(bx,y-barHeight*0.5f,0.0f);
			glVertex3f(bx,y+barHeight*0.5f,0.0f);
			}
		glEnd();
		x+=barLength+margin*0.5f;
		if(bar==0&&state.shadeSpeed)
			snprintf(text,sizeof(text),"%g kt wind speed",speedFillMax);
		else if(bar==0)
			snprintf(text,sizeof(text),"%g %s",state.fillRange[state.preset][1],preset.units());
		else if(overlayKind==3)
			snprintf(text,sizeof(text),"+%g %s: orange is sand too high, blue too low",differenceIntervals*preset.contourInterval,preset.units());
		else if(overlayKind==5)
			snprintf(text,sizeof(text),"+%g C/day temperature advection now (red: warming)",advectionMax);
		else if(overlayKind==6)
			snprintf(text,sizeof(text),"+%g x1e-9/s2 vorticity advection (orange: cyclonic spin arriving)",vorticityAdvectionMax);
		else
			snprintf(text,sizeof(text),"+%g x1e-5/s %s",overlayMax,overlayKind==4?"vorticity, sand minus target":(overlayKind==2?(preset.frictionApplies()?"convergence (rising air)":"convergence"):"geostrophic vorticity (cyclonic +)"));
		if(draw)
			font->drawString(GLFont::Vector(x,y,0.0f),text);
		x+=font->calcStringSize(text)[0]+margin*3.0f;
		}
	
	if(state.barbs&&state.arrows)
		{
		/* The arrow key: one arrow at 50 kt: */
		float full=float(state.barbSpacing/mapWidth*boxSize[0])*0.9f;
		float keyLength=full*float(50.0/arrowFullSpeed);
		BarbInstance arrow;
		arrow.x=x+keyLength*0.5f;
		arrow.y=y;
		arrow.z=0.0f;
		arrow.dx=1.0f;
		arrow.dy=0.0f;
		arrow.step=10;
		glLineWidth(barbLineWidth);
		glColor4f(1.0f,1.0f,1.0f,alpha);
		if(draw)
			drawArrow(arrow,full);
		x+=keyLength+margin*0.5f;
		if(draw)
			font->drawString(GLFont::Vector(x,y,0.0f),"50 kt wind");
		x+=font->calcStringSize("50 kt wind")[0]+margin*1.5f;
		}
	else if(state.barbs)
		{
		/* The barb key: 5, 10, and 50 kt, as west winds in the northern hemisphere and east winds in the southern, so the feathers stay inside the strip: */
		static const int keySteps[3]={1,2,10};
		static const char* keyLabels[3]={"5","10","50 kt"};
		float keyLength=th*1.6f;
		for(int i=0;i<3;++i)
			{
			BarbInstance barb;
			bool north=state.dynamics.latitude>=0.0;
			barb.x=north?x+keyLength:x;
			barb.y=y-th*0.3f;
			barb.z=0.0f;
			barb.dx=north?1.0f:-1.0f;
			barb.dy=0.0f;
			barb.step=keySteps[i];
			glLineWidth(barbLineWidth);
			glColor4f(1.0f,1.0f,1.0f,alpha);
			float savedLength=barbLength;
			const_cast<MetMode*>(this)->barbLength=keyLength;
			if(draw)
				drawBarb(barb,state.dynamics.latitude>=0.0);
			const_cast<MetMode*>(this)->barbLength=savedLength;
			x+=keyLength+margin*0.5f;
			if(draw)
				font->drawString(GLFont::Vector(x,y,0.0f),keyLabels[i]);
			x+=font->calcStringSize(keyLabels[i])[0]+margin*1.5f;
			}
		}
	rowStart=-x*0.5f;
	}
	
	if(state.showFrameTime)
		{
		snprintf(text,sizeof(text),"%.1f ms",lastFrameTime*1000.0);
		font->setHAlignment(GLFont::Right);
		font->drawString(GLFont::Vector(-left-margin,y,0.0f),text);
		}
	}

void MetMode::drawArrow(const MetMode::BarbInstance& barb,float fullLength) const
	{
	if(barb.step<=0)
		{
		/* Calm: a small circle, as for barbs: */
		glBegin(GL_LINE_LOOP);
		float radius=fullLength*0.08f;
		for(int i=0;i<16;++i)
			{
			float angle=float(i)*float(2.0*pi/16.0);
			glVertex3f(barb.x+cosf(angle)*radius,barb.y+sinf(angle)*radius,barb.z);
			}
		glEnd();
		return;
		}
	
	/* The arrow is centered on its point, so it sits on the contour it belongs to however long it gets: */
	float length=fullLength*float(double(barb.step)*5.0/arrowFullSpeed);
	if(length>fullLength*1.6f)
		length=fullLength*1.6f;
	float tailX=barb.x-barb.dx*length*0.5f,tailY=barb.y-barb.dy*length*0.5f;
	float tipX=barb.x+barb.dx*length*0.5f,tipY=barb.y+barb.dy*length*0.5f;
	float head=length*0.3f;
	if(head<fullLength*0.12f)
		head=fullLength*0.12f;
	if(head>fullLength*0.3f)
		head=fullLength*0.3f;
	float sideX=-barb.dy*head*0.45f,sideY=barb.dx*head*0.45f;
	float baseX=tipX-barb.dx*head,baseY=tipY-barb.dy*head;
	glBegin(GL_LINES);
	glVertex3f(tailX,tailY,barb.z);
	glVertex3f(baseX,baseY,barb.z);
	glEnd();
	glBegin(GL_TRIANGLES);
	glVertex3f(tipX,tipY,barb.z);
	glVertex3f(baseX+sideX,baseY+sideY,barb.z);
	glVertex3f(baseX-sideX,baseY-sideY,barb.z);
	glEnd();
	glBegin(GL_LINE_LOOP);
	glVertex3f(tipX,tipY,barb.z);
	glVertex3f(baseX+sideX,baseY+sideY,barb.z);
	glVertex3f(baseX-sideX,baseY-sideY,barb.z);
	glEnd();
	}

void MetMode::notify(const std::string& text)
	{
	bannerText=text;
	bannerUntil=Vrui::getApplicationTime()+4.0;
	}

void MetMode::drawBanner(void) const
	{
	/* A short notice of the last change, so everyone at the box sees what a key press did: */
	double left=bannerUntil-Vrui::getApplicationTime();
	if(left<=0.0||bannerText.empty())
		return;
	GLfloat alpha=GLfloat(left<0.5?left*2.0:1.0)*(state.active?brightness.current:1.0f); // Topography mode has no fade of its own
	float band=float(borderWidth/mapWidth*boxSize[0]);
	font->setTextHeight(textHeight*1.5f);
	font->setHAlignment(GLFont::Center);
	font->setVAlignment(GLFont::VCenter);
	font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
	font->setForegroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
	font->drawString(GLFont::Vector(0.0f,float(boxSize[1]*0.5)-band*1.7f,0.0f),bannerText.c_str());
	}

std::string MetMode::describeChange(const std::vector<std::string>& tokens) const
	{
	const std::string& c=tokens[0];
	const Preset& preset=state.presets[state.preset];
	char text[160];
	text[0]='\0';
	const char* onOff[2]={"OFF","ON"};
	if(is(c,"coriolis"))
		snprintf(text,sizeof(text),"Coriolis %s",onOff[state.dynamics.coriolis]);
	else if(is(c,"hemisphere"))
		snprintf(text,sizeof(text),"%s Hemisphere",state.dynamics.latitude<0.0?"Southern":"Northern");
	else if(is(c,"latitude"))
		snprintf(text,sizeof(text),"Latitude %g %s",fabs(state.dynamics.latitude),state.dynamics.latitude>0.0?"N":(state.dynamics.latitude<0.0?"S":""));
	else if(is(c,"friction")||is(c,"frictionAngle"))
		snprintf(text,sizeof(text),"Friction %s%s",onOff[state.dynamics.friction],state.dynamics.friction&&!preset.frictionApplies()?": no effect at this level":"");
	else if(is(c,"balance"))
		snprintf(text,sizeof(text),"%s",state.dynamics.gradient?"Gradient wind":"Geostrophic wind");
	else if(is(c,"shading"))
		snprintf(text,sizeof(text),"Colors show %s",state.shadeSpeed?"wind speed":(preset.kind==Preset::UpperAir?"height":"pressure"));
	else if(is(c,"windSymbols"))
		snprintf(text,sizeof(text),"Wind shown as %s",state.arrows?"arrows":"barbs");
	else if(is(c,"fill"))
		snprintf(text,sizeof(text),"Color fill %s",onOff[state.fill]);
	else if(is(c,"contours"))
		snprintf(text,sizeof(text),"Contours %s",onOff[state.contours]);
	else if(is(c,"barbs"))
		snprintf(text,sizeof(text),"Wind %s",onOff[state.barbs]);
	else if(is(c,"markers"))
		snprintf(text,sizeof(text),"H and L %s",onOff[state.markers]);
	else if(is(c,"labels"))
		snprintf(text,sizeof(text),"Contour labels %s",!state.labels?"OFF":(state.labelsLarge?"large":"small"));
	else if(is(c,"legend"))
		snprintf(text,sizeof(text),"Legend %s",onOff[state.legend]);
	else if(is(c,"vorticity"))
		snprintf(text,sizeof(text),"Vorticity shading %s",onOff[state.vorticity]);
	else if(is(c,"convergence"))
		snprintf(text,sizeof(text),"Convergence shading %s",onOff[state.convergence]);
	else if(is(c,"advection"))
		snprintf(text,sizeof(text),"Temperature advection shading %s",onOff[state.advection]);
	else if(is(c,"vorticityAdvection"))
		snprintf(text,sizeof(text),"Vorticity advection shading %s",onOff[state.vorticityAdvection]);
	else if(is(c,"probe")&&tokens.size()==2&&(is(tokens[1],"on")||is(tokens[1],"off")||is(tokens[1],"toggle")))
		snprintf(text,sizeof(text),"Point readout %s",onOff[state.probe]);
	else if(is(c,"temperature"))
		snprintf(text,sizeof(text),"Temperature field: %s",state.temperature==0?"none":(state.temperature==1?"even gradient":"front"));
	else if(is(c,"advectionExercise"))
		snprintf(text,sizeof(text),"Temperature advection exercise");
	else if(is(c,"metColormap"))
		snprintf(text,sizeof(text),"Colors: %s",colormapNames[size_t(state.colormap)].c_str());
	else if(is(c,"metContourInterval"))
		snprintf(text,sizeof(text),"Contours every %g %s",preset.contourInterval,preset.units());
	else if(is(c,"scalePerCm")&&scaleRefused)
		snprintf(text,sizeof(text),"Scale not changed: the challenge target sets it");
	else if(is(c,"scalePerCm"))
		snprintf(text,sizeof(text),"1 cm of sand is %.3g %s",preset.scalePerCm,preset.units());
	else if(is(c,"convergenceColors"))
		snprintf(text,sizeof(text),"Convergence colors: %s",overlayMapNames[size_t(state.convergenceMap)].c_str());
	else if(is(c,"reset"))
		snprintf(text,sizeof(text),"Reset to defaults");
	else if(is(c,"challenge"))
		snprintf(text,sizeof(text),"%s",challengeMessage.c_str());
	return text;
	}

void MetMode::drawTemperatureLabels(void) const
	{
	/* The isotherms run east-west, so one label per line just inside the west border band names them all: */
	if(temperatureGrid.values.empty())
		return;
	GLfloat alpha=targetOpacity.current*brightness.current;
	float band=float(borderWidth/mapWidth*boxSize[0]);
	int column=int(double(gridSize[0])*(borderWidth/mapWidth)*1.6);
	float x=float((double(column)+0.5)/double(gridSize[0])*boxSize[0]-boxSize[0]*0.5);
	font->setTextHeight(labelHeights[state.labelsLarge?1:0]);
	font->setHAlignment(GLFont::Center);
	font->setVAlignment(GLFont::VCenter);
	font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
	font->setForegroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
	for(int y=0;y+1<gridSize[1];++y)
		{
		/* Label wherever the temperature crosses a multiple of the isotherm interval between this row and the next: */
		double t0=double(temperatureGrid(column,y))/isothermInterval,t1=double(temperatureGrid(column,y+1))/isothermInterval;
		double level=floor(t0>t1?t0:t1);
		if(level<(t0<t1?t0:t1)||t0==t1)
			continue;
		float fy=float((double(y)+0.5+(level-t0)/(t1-t0))/double(gridSize[1])*boxSize[1]-boxSize[1]*0.5);
		if(fy<float(-boxSize[1]*0.5)+band*1.3f||fy>float(boxSize[1]*0.5)-band*1.3f)
			continue; // Keep clear of the legend and the far strip
		char text[32];
		snprintf(text,sizeof(text),"%+g C",level*isothermInterval);
		font->drawString(GLFont::Vector(x,fy,0.0f),text);
		}
	}

bool MetMode::readProbe(float position[3],double& value,Wind& wind,bool& balanced,double& vorticity) const
	{
	if(!haveResult)
		return false;
	const Result& result=results.getLockedValue();
	const Fields& fields=result.fields;
	const Preset& preset=result.preset;
	double gx=state.probeX*double(gridSize[0])-0.5;
	double gy=state.probeY*double(gridSize[1])-0.5;
	value=double(fields.value.sample(gx,gy));
	double curvature=fields.curvature.sample(gx,gy);
	balanced=gradientBalanceExists(curvature,preset,state.dynamics);
	wind=calcWind(fields.gradX.sample(gx,gy),fields.gradY.sample(gx,gy),curvature,preset,state.dynamics);
	/* Cyclonic positive in both hemispheres, in 1e-5/s, as the vorticity shading shows it: */
	vorticity=(state.dynamics.latitude<0.0?-1.0:1.0)*calcVorticity(fields.laplacian.sample(gx,gy),preset,state.dynamics)*1.0e5;
	position[0]=float((state.probeX-0.5)*boxSize[0]);
	position[1]=float((state.probeY-0.5)*boxSize[1]);
	position[2]=float((value-preset.refValue)/preset.scalePerCm);
	return true;
	}

void MetMode::drawProbe(void) const
	{
	float p[3];
	double value,vorticity;
	Wind wind;
	bool balanced;
	if(!readProbe(p,value,wind,balanced,vorticity))
		return;
	const Preset& preset=state.presets[state.preset];
	GLfloat alpha=brightness.current;
	
	/* A ring with a cross through it, dark under light so it shows on any color: */
	float radius=labelHeights[1]*0.9f;
	for(int pass=0;pass<2;++pass)
		{
		glLineWidth(pass==0?5.0f:2.0f);
		glColor4f(pass==0?0.0f:1.0f,pass==0?0.0f:1.0f,pass==0?0.0f:1.0f,alpha);
		glBegin(GL_LINE_LOOP);
		for(int i=0;i<32;++i)
			glVertex3f(p[0]+radius*float(cos(double(i)*pi/16.0)),p[1]+radius*float(sin(double(i)*pi/16.0)),p[2]);
		glEnd();
		glBegin(GL_LINES);
		glVertex3f(p[0]-radius*1.6f,p[1],p[2]);
		glVertex3f(p[0]+radius*1.6f,p[1],p[2]);
		glVertex3f(p[0],p[1]-radius*1.6f,p[2]);
		glVertex3f(p[0],p[1]+radius*1.6f,p[2]);
		glEnd();
		}
	
	/* The readout beside it, on whichever side has room: */
	char lines[3][64];
	snprintf(lines[0],sizeof(lines[0]),"%.0f %s",value,preset.units());
	if(balanced)
		{
		double from=atan2(-wind.u,-wind.v)*180.0/pi;
		snprintf(lines[1],sizeof(lines[1]),"from %03d at %d kt",int(floor((from<0.0?from+360.0:from)/10.0+0.5))*10%360,int(floor(wind.speed()*msToKnots/5.0+0.5))*5);
		}
	else
		snprintf(lines[1],sizeof(lines[1]),"no balanced wind");
	snprintf(lines[2],sizeof(lines[2]),"vorticity %+.1f",vorticity);
	float th=labelHeights[1];
	bool toLeft=state.probeX>0.7;
	font->setTextHeight(th);
	font->setHAlignment(toLeft?GLFont::Right:GLFont::Left);
	font->setVAlignment(GLFont::VCenter);
	font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
	font->setForegroundColor(GLFont::Color(1.0f,1.0f,0.6f,alpha));
	for(int i=0;i<3;++i)
		font->drawString(GLFont::Vector(p[0]+(toLeft?-1.0f:1.0f)*radius*2.2f,p[1]+th*1.25f*float(1-i),p[2]),lines[i]);
	}

void MetMode::drawNorthArrow(void) const
	{
	/* North is the far wall, whatever the hemisphere; say so in the far right corner, inside the masked border band: */
	GLfloat alpha=brightness.current;
	float band=float(borderWidth/mapWidth*boxSize[0]);
	float size=band*0.8f;
	float cx=float(boxSize[0]*0.5)-band*0.5f,cy=float(boxSize[1]*0.5)-band*0.5f;
	
	/* A dark patch, as under all text: */
	glColor4f(0.0f,0.0f,0.0f,0.8f*alpha);
	glBegin(GL_QUADS);
	glVertex3f(cx-size*0.75f,cy-size*0.55f,0.0f);
	glVertex3f(cx+size*0.5f,cy-size*0.55f,0.0f);
	glVertex3f(cx+size*0.5f,cy+size*0.55f,0.0f);
	glVertex3f(cx-size*0.75f,cy+size*0.55f,0.0f);
	glEnd();
	
	/* The arrow, pointing at the far wall: */
	glColor4f(1.0f,1.0f,1.0f,alpha);
	glLineWidth(barbLineWidth+1.0f);
	glBegin(GL_LINES);
	glVertex3f(cx+size*0.2f,cy-size*0.4f,0.0f);
	glVertex3f(cx+size*0.2f,cy+size*0.25f,0.0f);
	glEnd();
	glBegin(GL_TRIANGLES);
	glVertex3f(cx+size*0.2f,cy+size*0.45f,0.0f);
	glVertex3f(cx+size*0.02f,cy+size*0.12f,0.0f);
	glVertex3f(cx+size*0.38f,cy+size*0.12f,0.0f);
	glEnd();
	
	/* The letter: */
	font->setTextHeight(size*0.6f);
	font->setHAlignment(GLFont::Center);
	font->setVAlignment(GLFont::VCenter);
	font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
	font->setForegroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
	font->drawString(GLFont::Vector(cx-size*0.35f,cy,0.0f),"N");
	}

void MetMode::drawChallengeStrip(void) const
	{
	/* One row along the north wall, inside the masked border band like the legend: */
	GLfloat alpha=challengeOpacity.current*brightness.current;
	float left=float(-boxSize[0]*0.5),top=float(boxSize[1]*0.5);
	float rowHeight=float(borderWidth/mapWidth*boxSize[0])*0.5f;
	float th=rowHeight*0.72f<textHeight?rowHeight*0.72f:textHeight;
	float margin=th*0.6f;
	
	glColor4f(0.0f,0.0f,0.0f,0.8f*alpha);
	glBegin(GL_QUADS);
	glVertex3f(left,top-rowHeight,0.0f);
	glVertex3f(-left,top-rowHeight,0.0f);
	glVertex3f(-left,top,0.0f);
	glVertex3f(left,top,0.0f);
	glEnd();
	
	font->setTextHeight(th);
	font->setHAlignment(GLFont::Left);
	font->setVAlignment(GLFont::VCenter);
	font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
	font->setForegroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
	char text[200];
	float x=left+margin,y=top-rowHeight*0.5f;
	snprintf(text,sizeof(text),"Challenge: %s",target.name.c_str());
	font->drawString(GLFont::Vector(x,y,0.0f),text);
	x+=font->calcStringSize(text)[0]+margin*3.0f;
	
	const Preset& preset=state.presets[state.preset];
	if(state.showScore&&haveScore&&state.simpleScore)
		{
		int rating=simpleRating(score,1.0/preset.scalePerCm);
		snprintf(text,sizeof(text),"Match: %d of 5.  %s!",rating,ratingWords(rating));
		font->drawString(GLFont::Vector(x,y,0.0f),text);
		}
	else if(state.showScore&&haveScore)
		{
		/* Heights are given in cm of sand, which is what a builder can act on: */
		double cmPerUnit=1.0/preset.scalePerCm;
		double bias=floor(fabs(score.heightBias)*cmPerUnit*10.0+0.5)*0.1;
		if(bias==0.0)
			snprintf(text,sizeof(text),"Height: level on average, off by %.1f cm, shape match %.2f",score.heightRmse*cmPerUnit,score.heightCorrelation);
		else
			snprintf(text,sizeof(text),"Height: %.1f cm too %s, off by %.1f cm, shape match %.2f",bias,score.heightBias>0.0?"high":"low",score.heightRmse*cmPerUnit,score.heightCorrelation);
		font->drawString(GLFont::Vector(x,y,0.0f),text);
		x+=font->calcStringSize(text)[0]+margin*3.0f;
		if(score.haveFeature)
			{
			const char* feature=score.featureIsTrough?(score.haveAxis?"Trough axis":"Low"):(score.haveAxis?"Ridge axis":"High");
			double offsetCm=score.featureOffset*0.001/mapWidth*boxSize[0];
			if(score.haveAxis)
				snprintf(text,sizeof(text),"%s: %.0f deg off, %.0f cm away",feature,score.axisAngleError,offsetCm);
			else
				snprintf(text,sizeof(text),"%s: %.0f cm away",feature,offsetCm);
			font->drawString(GLFont::Vector(x,y,0.0f),text);
			x+=font->calcStringSize(text)[0]+margin*3.0f;
			}
		if(score.haveVorticity)
			snprintf(text,sizeof(text),"Vorticity: off by %.1f x1e-5/s, match %.2f",score.vorticityRmse,score.vorticityCorrelation);
		else
			snprintf(text,sizeof(text),"Vorticity: no score%s",state.dynamics.coriolis?"":" with Coriolis off");
		font->drawString(GLFont::Vector(x,y,0.0f),text);
		}
	else if(state.targetContours)
		font->drawString(GLFont::Vector(x,y,0.0f),"Dashed lines: the target");
	}

void MetMode::readDefaults(std::istream& file)
	{
	std::string line;
	while(std::getline(file,line))
		{
		std::istringstream in(line);
		std::string key;
		if(!(in>>key)||key[0]=='#')
			continue;
		std::string word;
		double number=0.0,number2=0.0;
		std::string rest;
		std::getline(in,rest);
		std::istringstream words(rest),numbers(rest);
		words>>word;
		numbers>>number>>number2;
		bool on=word=="on";
		if(key=="preset")
			state.preset=word=="surface"?1:(word=="850"?2:0);
		else if(key=="coriolis")
			state.dynamics.coriolis=on;
		else if(key=="vorticityAdvection")
			state.vorticityAdvection=on;
		else if(key=="scoreStyle")
			state.simpleScore=word=="simple";
		else if(key=="latitude")
			state.dynamics.latitude=clampValue(number,-90.0,90.0);
		else if(key=="friction")
			state.dynamics.friction=on;
		else if(key=="frictionAngle")
			state.dynamics.frictionAngle=clampValue(number,0.0,85.0);
		else if(key=="balance")
			state.dynamics.gradient=word=="gradient";
		else if(key=="fill")
			state.fill=on;
		else if(key=="contours")
			state.contours=on;
		else if(key=="barbs")
			state.barbs=on;
		else if(key=="markers")
			state.markers=on;
		else if(key=="labelSize")
			{
			state.labels=word!="off";
			if(state.labels)
				state.labelsLarge=word!="small";
			}
		else if(key=="legend")
			state.legend=on;
		else if(key=="frameTime")
			state.showFrameTime=on;
		else if(key=="vorticity")
			state.vorticity=on;
		else if(key=="convergence")
			state.convergence=on&&!state.vorticity;
		else if(key=="shading")
			state.shadeSpeed=word=="speed";
		else if(key=="windSymbols")
			state.arrows=word=="arrows";
		else if(key=="colormap")
			{
			for(size_t i=0;i<colormapNames.size();++i)
				if(colormapNames[i]==word)
					state.colormap=int(i);
			}
		else if(key=="convergenceColormap")
			{
			for(size_t i=0;i<overlayMapNames.size();++i)
				if(overlayMapNames[i]==word)
					state.convergenceMap=int(i);
			}
		else if(key.compare(0,10,"scalePerCm")==0&&key.size()==11&&key[10]>='0'&&key[10]<'3'&&number>0.0)
			state.presets[key[10]-'0'].scalePerCm=number;
		else if(key=="smoothing"&&number>=0.0&&number2>=number)
			{
			state.sigma1=number;
			state.sigma2=number2;
			}
		else if(key=="barbSpacing"&&number>0.0)
			state.barbSpacing=number;
		else if(key.compare(0,15,"contourInterval")==0&&key.size()==16&&key[15]>='0'&&key[15]<'3'&&number>0.0)
			state.presets[key[15]-'0'].contourInterval=number;
		else if(key.compare(0,9,"fillRange")==0&&key.size()==10&&key[9]>='0'&&key[9]<'3'&&number2>number)
			{
			state.fillRange[key[9]-'0'][0]=number;
			state.fillRange[key[9]-'0'][1]=number2;
			}
		}
	
	/* The saved settings are now the ones Reset returns to; reload what depends on them: */
	loadColorMap(colormapNames[size_t(state.colormap)],fillMaps[0]);
	fillMaps[1]=fillMaps[0];
	++fillMapVersion;
	loadColorMap(overlayMapNames[size_t(state.convergenceMap)],overlayMaps[1]);
	++overlayMapVersion;
	defaults=state;
	overlayKind=wantedOverlayKind();
	updateTargets();
	fillOpacity.current=fillOpacity.target;
	overlayOpacity.current=overlayOpacity.target;
	contourOpacity.current=contourOpacity.target;
	barbOpacity.current=barbOpacity.target;
	markerOpacity.current=markerOpacity.target;
	labelOpacity.current=labelOpacity.target;
	legendOpacity.current=legendOpacity.target;
	pushProcessSettings();
	changed();
	}

void MetMode::writeDefaults(std::ostream& file) const
	{
	/* The starting mode is deliberately not here: it belongs to the configuration file (startInMetMode) and the command line (-met) */
	file<<"preset "<<(state.preset==0?"upper":(state.preset==1?"surface":"850"))<<std::endl;
	file<<"coriolis "<<(state.dynamics.coriolis?"on":"off")<<std::endl;
	file<<"latitude "<<state.dynamics.latitude<<std::endl;
	file<<"friction "<<(state.dynamics.friction?"on":"off")<<std::endl;
	file<<"frictionAngle "<<state.dynamics.frictionAngle<<std::endl;
	file<<"balance "<<(state.dynamics.gradient?"gradient":"geostrophic")<<std::endl;
	file<<"fill "<<(state.fill?"on":"off")<<std::endl;
	file<<"contours "<<(state.contours?"on":"off")<<std::endl;
	file<<"barbs "<<(state.barbs?"on":"off")<<std::endl;
	file<<"markers "<<(state.markers?"on":"off")<<std::endl;
	file<<"labelSize "<<(!state.labels?"off":(state.labelsLarge?"large":"small"))<<std::endl;
	file<<"legend "<<(state.legend?"on":"off")<<std::endl;
	file<<"frameTime "<<(state.showFrameTime?"on":"off")<<std::endl;
	file<<"vorticity "<<(state.vorticity?"on":"off")<<std::endl;
	file<<"convergence "<<(state.convergence?"on":"off")<<std::endl;
	file<<"vorticityAdvection "<<(state.vorticityAdvection?"on":"off")<<std::endl;
	file<<"scoreStyle "<<(state.simpleScore?"simple":"full")<<std::endl;
	file<<"shading "<<(state.shadeSpeed?"speed":"height")<<std::endl;
	file<<"windSymbols "<<(state.arrows?"arrows":"barbs")<<std::endl;
	file<<"colormap "<<colormapNames[size_t(state.colormap)]<<std::endl;
	file<<"convergenceColormap "<<overlayMapNames[size_t(state.convergenceMap)]<<std::endl;
	file<<"smoothing "<<state.sigma1<<' '<<state.sigma2<<std::endl;
	file<<"barbSpacing "<<state.barbSpacing<<std::endl;
	for(int i=0;i<3;++i)
		{
		file<<"contourInterval"<<i<<' '<<state.presets[i].contourInterval<<std::endl;
		file<<"scalePerCm"<<i<<' '<<state.presets[i].scalePerCm<<std::endl;
		file<<"fillRange"<<i<<' '<<state.fillRange[i][0]<<' '<<state.fillRange[i][1]<<std::endl;
		}
	}

void MetMode::adoptDefaults(void)
	{
	defaults=state;
	changed();
	}

void MetMode::restoreFactoryDefaults(void)
	{
	defaults=factoryDefaults;
	std::vector<std::string> tokens;
	tokens.push_back("reset");
	command(tokens);
	}

void MetMode::writeStatus(void)
	{
	writtenStateVersion=stateVersion;
	if(statusFileName.empty())
		return;
	
	/* Write to a temporary file and rename it, so a reader never sees half a file: */
	std::string tempName=statusFileName+".tmp";
	{
	std::ofstream status(tempName.c_str());
	const Preset& preset=state.presets[state.preset];
	status<<"mode "<<(state.active?"met":"topo")<<std::endl;
	status<<"preset "<<(state.preset==0?"upper":(state.preset==1?"surface":"850"))<<std::endl;
	status<<"temperature "<<(state.temperature==0?"off":(state.temperature==1?"gradient":"front"))<<std::endl;
	status<<"advection "<<(state.advection?"on":"off")<<std::endl;
	status<<"vorticityAdvection "<<(state.vorticityAdvection?"on":"off")<<std::endl;
	status<<"probe "<<(state.probe?"on":"off")<<std::endl;
	if(state.probe)
		{
		float position[3];
		double value,vorticity;
		Wind wind;
		bool balanced;
		if(readProbe(position,value,wind,balanced,vorticity))
			{
			double from=atan2(-wind.u,-wind.v)*180.0/pi;
			status<<"probeValue "<<floor(value+0.5)<<std::endl;
			if(balanced)
				status<<"probeWind "<<int(floor((from<0.0?from+360.0:from)/10.0+0.5))*10%360<<' '<<int(floor(wind.speed()*msToKnots/5.0+0.5))*5<<std::endl;
			status<<"probeVorticity "<<floor(vorticity*10.0+0.5)*0.1<<std::endl;
			}
		}
	status<<"units "<<preset.units()<<std::endl;
	status<<"refValue "<<preset.refValue<<std::endl;
	status<<"scalePerCm "<<preset.scalePerCm<<std::endl;
	status<<"convergenceColormap "<<overlayMapNames[size_t(state.convergenceMap)]<<std::endl;
	status<<"overlayColormaps";
	for(size_t i=0;i<overlayMapNames.size();++i)
		status<<' '<<overlayMapNames[i];
	status<<std::endl;
	status<<"contourInterval "<<preset.contourInterval<<std::endl;
	status<<"fillRange "<<state.fillRange[state.preset][0]<<' '<<state.fillRange[state.preset][1]<<std::endl;
	status<<"coriolis "<<(state.dynamics.coriolis?"on":"off")<<std::endl;
	status<<"latitude "<<state.dynamics.latitude<<std::endl;
	status<<"friction "<<(state.dynamics.friction?"on":"off")<<std::endl;
	status<<"frictionAngle "<<state.dynamics.frictionAngle<<std::endl;
	status<<"crossAngle "<<state.dynamics.crossAngle(preset.frictionApplies())<<std::endl;
	status<<"balance "<<(state.dynamics.gradient?"gradient":"geostrophic")<<std::endl;
	status<<"shading "<<(state.shadeSpeed?"speed":"height")<<std::endl;
	status<<"windSymbols "<<(state.arrows?"arrows":"barbs")<<std::endl;
	status<<"upperLevel "<<upperLevel<<std::endl;
	status<<"frictionApplies "<<(preset.frictionApplies()?"yes":"no")<<std::endl;
	status<<"fill "<<(state.fill?"on":"off")<<std::endl;
	status<<"contours "<<(state.contours?"on":"off")<<std::endl;
	status<<"barbs "<<(state.barbs?"on":"off")<<std::endl;
	status<<"markers "<<(state.markers?"on":"off")<<std::endl;
	status<<"labels "<<(state.labels?"on":"off")<<std::endl;
	status<<"legend "<<(state.legend?"on":"off")<<std::endl;
	status<<"vorticity "<<(state.vorticity?"on":"off")<<std::endl;
	status<<"convergence "<<(state.convergence?"on":"off")<<std::endl;
	status<<"frameTime "<<(state.showFrameTime?"on":"off")<<std::endl;
	status<<"colormap "<<colormapNames[size_t(state.colormap)]<<std::endl;
	status<<"smoothing "<<state.sigma1<<' '<<state.sigma2<<std::endl;
	status<<"barbSpacing "<<state.barbSpacing<<std::endl;
	status<<"labelSize "<<(!state.labels?"off":(state.labelsLarge?"large":"small"))<<std::endl;
	status<<"frameTimeMs "<<lastFrameTime*1000.0<<std::endl;
	status<<extraStatus;
	status<<"target "<<(haveTarget?target.name:std::string("none"))<<std::endl;
	status<<"targetContours "<<(state.targetContours?"on":"off")<<std::endl;
	status<<"difference "<<(state.difference==0?"off":(state.difference==1?"height":"vorticity"))<<std::endl;
	status<<"showScore "<<(state.showScore?"on":"off")<<std::endl;
	status<<"scoreStyle "<<(state.simpleScore?"simple":"full")<<std::endl;
	status<<"challengeMessage "<<challengeMessage<<std::endl;
	if(haveTarget&&haveScore)
		{
		status<<"scoreHeightBias "<<score.heightBias<<std::endl;
		status<<"scoreHeightRmse "<<score.heightRmse<<std::endl;
		status<<"scoreHeightCorrelation "<<score.heightCorrelation<<std::endl;
		status<<"scoreCmPerUnit "<<1.0/state.presets[state.preset].scalePerCm<<std::endl;
		status<<"scoreRating "<<simpleRating(score,1.0/state.presets[state.preset].scalePerCm)<<std::endl;
		if(score.haveFeature)
			{
			status<<"scoreFeature "<<(score.featureIsTrough?"trough":"ridge")<<std::endl;
			status<<"scoreFeatureOffsetCm "<<score.featureOffset*0.001/mapWidth*boxSize[0]<<std::endl;
			if(score.haveAxis)
				status<<"scoreAxisAngleError "<<score.axisAngleError<<std::endl;
			}
		if(score.haveVorticity)
			{
			status<<"scoreVorticityRmse "<<score.vorticityRmse<<std::endl;
			status<<"scoreVorticityCorrelation "<<score.vorticityCorrelation<<std::endl;
			}
		}
	}
	rename(tempName.c_str(),statusFileName.c_str());
	}

MetMode::MetMode(const Misc::ConfigurationFileSection& cfg,const std::string& configDir,const DepthImageRenderer* sDepthImageRenderer,const MetMode::ONTransform& sBoxTransform,const Point basePlaneCorners[4])
	:depthImageRenderer(sDepthImageRenderer),
	 boxTransform(sBoxTransform),
	 stateVersion(1),writtenStateVersion(0),
	 fillMapVersion(1),lastColormapChange(-1000.0),
	 haveTarget(false),haveScore(false),overlayKind(0),
	 inputVersion(0),inputFrameVersion(0),keepRunning(false),
	 haveResult(false),fieldVersion(0),
	 overlayMapVersion(0),scaleRefused(false),
	 bannerUntil(-1000.0),haveNoBalance(false),
	 lastBarbUpdate(-1000.0),barbsDirty(true),
	 pendingAction(0),pendingPreset(0),
	 lastFrameTime(0.0),
	 font(0)
	{
	/* The box's inside dimensions come from the calibrated corners: */
	boxSize[0]=(Geometry::dist(basePlaneCorners[0],basePlaneCorners[1])+Geometry::dist(basePlaneCorners[2],basePlaneCorners[3]))*0.5;
	boxSize[1]=(Geometry::dist(basePlaneCorners[0],basePlaneCorners[2])+Geometry::dist(basePlaneCorners[1],basePlaneCorners[3]))*0.5;
	
	/* Read the configuration: */
	gridSize[0]=cfg.retrieveValue<int>("./gridWidth",160);
	if(gridSize[0]<16)
		gridSize[0]=16;
	gridSize[1]=int(floor(double(gridSize[0])*boxSize[1]/boxSize[0]+0.5));
	mapWidth=cfg.retrieveValue<double>("./mapWidth",3000.0);
	
	state.active=cfg.retrieveValue<bool>("./startInMetMode",false);
	{
	std::string presetName=cfg.retrieveValue<std::string>("./preset","upper");
	state.preset=is(presetName,"surface")?1:(is(presetName,"850")?2:0);
	}
	/* The upper level is 300 hPa, where both vorticity and divergence are at home; 500 hPa remains as a configuration choice: */
	upperLevel=cfg.retrieveValue<int>("./upperLevel",300)==500?500:300;
	state.presets[0]=upperLevel==500?Preset::upperAir():Preset::upperAir300();
	state.presets[0].refValue=cfg.retrieveValue<double>("./upperAirBaseValue",upperLevel==500?5520.0:9120.0);
	state.presets[0].scalePerCm=cfg.retrieveValue<double>("./upperAirScale",48.0);
	state.presets[0].contourInterval=cfg.retrieveValue<double>("./upperAirContourInterval",60.0);
	state.fillRange[0][0]=cfg.retrieveValue<double>("./upperAirFillMin",state.presets[0].refValue-480.0);
	state.fillRange[0][1]=cfg.retrieveValue<double>("./upperAirFillMax",state.presets[0].refValue+480.0);
	state.presets[2]=Preset::lowerAir();
	state.presets[2].refValue=cfg.retrieveValue<double>("./lowerAirBaseValue",1500.0);
	state.presets[2].scalePerCm=cfg.retrieveValue<double>("./lowerAirScale",15.0);
	state.presets[2].contourInterval=cfg.retrieveValue<double>("./lowerAirContourInterval",30.0);
	state.fillRange[2][0]=cfg.retrieveValue<double>("./lowerAirFillMin",1350.0);
	state.fillRange[2][1]=cfg.retrieveValue<double>("./lowerAirFillMax",1650.0);
	state.temperature=0;
	state.advection=false;
	state.vorticityAdvection=false;
	state.probe=false;
	state.probeX=state.probeY=0.5;
	state.simpleScore=is(cfg.retrieveValue<std::string>("./scoreStyle","full").c_str(),"simple");
	vorticityAdvectionMax=cfg.retrieveValue<double>("./vorticityAdvectionMax",10.0);
	lastProbeStatus=0.0;
	temperatureGradient=cfg.retrieveValue<double>("./temperatureGradient",8.0);
	frontContrast=cfg.retrieveValue<double>("./frontContrast",8.0);
	frontWidth=cfg.retrieveValue<double>("./frontWidth",300.0);
	isothermInterval=cfg.retrieveValue<double>("./isothermInterval",2.0);
	advectionMax=cfg.retrieveValue<double>("./advectionMax",20.0);
	state.presets[1]=Preset::surface();
	state.presets[1].refValue=cfg.retrieveValue<double>("./surfaceBaseValue",1000.0);
	state.presets[1].scalePerCm=cfg.retrieveValue<double>("./surfaceScale",3.2);
	state.presets[1].contourInterval=cfg.retrieveValue<double>("./surfaceContourInterval",4.0);
	state.fillRange[1][0]=cfg.retrieveValue<double>("./surfaceFillMin",968.0);
	state.fillRange[1][1]=cfg.retrieveValue<double>("./surfaceFillMax",1032.0);
	state.dynamics.latitude=cfg.retrieveValue<double>("./latitude",45.0);
	state.dynamics.coriolis=cfg.retrieveValue<bool>("./coriolis",true);
	state.dynamics.frictionAngle=cfg.retrieveValue<double>("./frictionAngle",30.0);
	state.dynamics.minRate=cfg.retrieveValue<double>("./minRate",state.dynamics.minRate);
	state.fill=cfg.retrieveValue<bool>("./fill",true);
	state.contours=cfg.retrieveValue<bool>("./contours",true);
	state.barbs=cfg.retrieveValue<bool>("./barbs",true);
	state.markers=cfg.retrieveValue<bool>("./markers",true);
	state.labels=cfg.retrieveValue<bool>("./labels",true);
	state.targetContours=false;
	state.difference=0;
	state.showScore=false;
	targetDir=cfg.retrieveValue<std::string>("./targetDir","");
	if(targetDir.empty())
		targetDir=configDir+"/Met/Targets";
	differenceIntervals=cfg.retrieveValue<double>("./differenceIntervals",4.0);
	state.legend=cfg.retrieveValue<bool>("./legend",true);
	state.vorticity=cfg.retrieveValue<bool>("./vorticity",false);
	state.convergence=cfg.retrieveValue<bool>("./convergence",false);
	state.showFrameTime=cfg.retrieveValue<bool>("./showFrameTime",false);
	state.sigma1=cfg.retrieveValue<double>("./smoothing",150.0);
	state.sigma2=cfg.retrieveValue<double>("./overlaySmoothing",300.0);
	state.barbSpacing=cfg.retrieveValue<double>("./barbSpacing",200.0);
	
	/* Friction is on by default for the surface preset only; this is re-applied on every preset change: */
	state.dynamics.friction=state.preset==1;
	
	overlayMax=cfg.retrieveValue<double>("./overlayMax",20.0);
	speedFillMax=cfg.retrieveValue<double>("./speedFillMax",150.0);
	arrowFullSpeed=cfg.retrieveValue<double>("./arrowFullSpeed",100.0);
	state.arrows=is(cfg.retrieveValue<std::string>("./windSymbols","barbs"),"arrows");
	state.shadeSpeed=cfg.retrieveValue<bool>("./shadeSpeed",false);
	state.dynamics.gradient=cfg.retrieveValue<bool>("./gradientWind",false);
	borderWidth=cfg.retrieveValue<double>("./borderWidth",150.0);
	contourWidth=cfg.retrieveValue<float>("./contourWidth",1.5f);
	baseContourWidth=cfg.retrieveValue<float>("./baseContourWidth",3.5f);
	barbLength=cfg.retrieveValue<float>("./barbLength",3.2f);
	barbLineWidth=cfg.retrieveValue<float>("./barbLineWidth",2.0f);
	markerHeight=cfg.retrieveValue<float>("./markerHeight",4.0f);
	textHeight=cfg.retrieveValue<float>("./textHeight",1.6f);
	labelHeights[0]=cfg.retrieveValue<float>("./labelHeightSmall",1.4f);
	labelHeights[1]=cfg.retrieveValue<float>("./labelHeightLarge",1.9f);
	state.labelsLarge=!is(cfg.retrieveValue<std::string>("./labelSize","large"),"small");
	labelSpacing=cfg.retrieveValue<float>("./labelSpacing",12.0f);
	extremaRadius=cfg.retrieveValue<int>("./markerSearchRadius",20);
	markerProminence=cfg.retrieveValue<double>("./markerProminence",0.5);
	fadeTime=cfg.retrieveValue<double>("./fadeTime",0.5);
	statusFileName=cfg.retrieveValue<std::string>("./statusFileName","");
	
	/* Load the color maps: */
	colormapDir=configDir+"/Met/Colormaps";
	std::vector<std::string> defaultNames;
	defaultNames.push_back("viridis");
	defaultNames.push_back("gray");
	colormapNames=cfg.retrieveValue<std::vector<std::string> >("./fillColormaps",defaultNames);
	if(colormapNames.empty())
		colormapNames=defaultNames;
	state.colormap=0;
	loadColorMap(colormapNames[0],fillMaps[0]);
	fillMaps[1]=fillMaps[0];
	/* Each overlay has its own diverging map, so that one cannot be taken for another: */
	loadColorMap(cfg.retrieveValue<std::string>("./vorticityColormap","balance"),overlayMaps[0]);
	std::vector<std::string> defaultOverlayNames;
	defaultOverlayNames.push_back("balance");
	defaultOverlayNames.push_back("delta");
	defaultOverlayNames.push_back("fusion");
	defaultOverlayNames.push_back("prinsenvlag");
	overlayMapNames=cfg.retrieveValue<std::vector<std::string> >("./overlayColormaps",defaultOverlayNames);
	std::string convergenceName=cfg.retrieveValue<std::string>("./convergenceColormap","delta");
	state.convergenceMap=-1;
	for(size_t i=0;i<overlayMapNames.size();++i)
		if(overlayMapNames[i]==convergenceName)
			state.convergenceMap=int(i);
	if(state.convergenceMap<0)
		{
		/* The configured map joins the ones the convergenceColors command steps through: */
		overlayMapNames.push_back(convergenceName);
		state.convergenceMap=int(overlayMapNames.size())-1;
		}
	loadColorMap(convergenceName,overlayMaps[1]);
	loadColorMap(cfg.retrieveValue<std::string>("./differenceColormap","prinsenvlag"),overlayMaps[2]);
	loadColorMap(cfg.retrieveValue<std::string>("./advectionColormap","fusion"),overlayMaps[3]);
	loadColorMap(cfg.retrieveValue<std::string>("./vorticityAdvectionColormap","prinsenvlag"),overlayMaps[4]);
	
	defaults=factoryDefaults=state;
	
	/* Calculate the transformations from depth image space to box space: */
	PTransform boxFromDepthTransform(boxTransform);
	boxFromDepthTransform*=depthImageRenderer->getDepthProjection();
	for(int i=0;i<4;++i)
		for(int j=0;j<4;++j)
			boxFromDepth[i*4+j]=boxFromDepthTransform.getMatrix()(i,j);
	PTransform::Matrix scale=PTransform::Matrix::one;
	scale(0,0)=1.0/boxSize[0];
	scale(0,3)=0.5;
	scale(1,1)=1.0/boxSize[1];
	scale(1,3)=0.5;
	boxDepthProjection=PTransform(scale);
	boxDepthProjection*=boxFromDepthTransform;
	
	/* The surface starts dark and fades in: */
	overlayKind=wantedOverlayKind();
	updateTargets();
	fillOpacity.current=fillOpacity.target;
	overlayOpacity.current=overlayOpacity.target;
	contourOpacity.current=contourOpacity.target;
	barbOpacity.current=barbOpacity.target;
	markerOpacity.current=markerOpacity.target;
	labelOpacity.current=labelOpacity.target;
	legendOpacity.current=legendOpacity.target;
	targetOpacity.current=targetOpacity.target;
	challengeOpacity.current=challengeOpacity.target;
	brightness=Fade(0.0f);
	brightness.target=1.0f;
	
	font=Vrui::loadFont("HelveticaMediumUpright");
	
	/* Start the background thread: */
	processPreset=state.presets[state.preset];
	processSigma1=state.sigma1;
	processSigma2=state.sigma2;
	keepRunning=true;
	processingThread.start(this,&MetMode::processingThreadMethod);
	}

MetMode::~MetMode(void)
	{
	{
	Threads::MutexCond::Lock inputLock(inputCond);
	keepRunning=false;
	inputCond.signal();
	}
	processingThread.join();
	delete font;
	}

void MetMode::initContext(GLContextData& contextData) const
	{
	GLARBFragmentShader::initExtension();
	GLARBTextureFloat::initExtension();
	GLARBVertexShader::initExtension();
	Shader::initExtensions();
	TextureTracker::initExtensions();
	
	DataItem* dataItem=new DataItem;
	contextData.addDataItem(this,dataItem);
	
	/* Create the surface shader: */
	dataItem->surfaceShader.addShader(compileVertexShader("MetSurfaceShader"));
	dataItem->surfaceShader.addShader(compileFragmentShader("MetSurfaceShader"));
	dataItem->surfaceShader.link();
	dataItem->surfaceShader.setUniformLocation("depthSampler");
	dataItem->surfaceShader.setUniformLocation("projectionModelviewDepthProjection");
	dataItem->surfaceShader.setUniformLocation("boxDepthProjection");
	dataItem->surfaceShader.setUniformLocation("fieldSampler");
	dataItem->surfaceShader.setUniformLocation("fillMapSampler");
	dataItem->surfaceShader.setUniformLocation("overlayMapSampler");
	dataItem->surfaceShader.setUniformLocation("fieldSize");
	dataItem->surfaceShader.setUniformLocation("fillParams");
	dataItem->surfaceShader.setUniformLocation("overlayParams");
	dataItem->surfaceShader.setUniformLocation("contourParams");
	dataItem->surfaceShader.setUniformLocation("baseColor");
	dataItem->surfaceShader.setUniformLocation("linearOutput");
	dataItem->surfaceShader.setUniformLocation("targetParams");
	dataItem->surfaceShader.setUniformLocation("fillSource");
	dataItem->surfaceShader.setUniformLocation("overlayMapRow");
	
	/* Create the field texture: */
	glBindTexture(GL_TEXTURE_2D,dataItem->fieldTexture);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F_ARB,gridSize[0],gridSize[1],0,GL_RGBA,GL_FLOAT,0);
	
	/* Create the color map textures: */
	glBindTexture(GL_TEXTURE_2D,dataItem->fillMapTexture);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,256,2,0,GL_RGB,GL_FLOAT,0);
	glBindTexture(GL_TEXTURE_2D,dataItem->overlayMapTexture);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,256,5,0,GL_RGB,GL_FLOAT,0);
	for(int i=0;i<5;++i)
		glTexSubImage2D(GL_TEXTURE_2D,0,0,i,256,1,GL_RGB,GL_FLOAT,&overlayMaps[i][0]);
	dataItem->overlayMapVersion=overlayMapVersion;
	glBindTexture(GL_TEXTURE_2D,0);
	}

void MetMode::receiveFilteredFrame(const Kinect::FrameBuffer& frame)
	{
	Threads::MutexCond::Lock inputLock(inputCond);
	inputFrame=frame;
	++inputFrameVersion;
	++inputVersion;
	inputCond.signal();
	}

void MetMode::frame(void)
	{
	double now=Vrui::getApplicationTime();
	lastFrameTime=Vrui::getCurrentFrameTime();
	
	/* Pick up the newest fields from the background thread: */
	if(results.lockNewValue())
		{
		haveResult=true;
		++fieldVersion;
		barbsDirty=true;
		}
	
	if(!state.active)
		{
		/* Topography mode: nothing to animate, but the control panel still reads the status file: */
		if(stateVersion!=writtenStateVersion)
			writeStatus();
		if(now<bannerUntil+0.1)
			Vrui::scheduleUpdate(now+1.0/30.0); // Keep drawing while a notice is up, and once more to clear it
		return;
		}
	
	/* Advance all cross-fades: */
	float step=fadeTime>0.0?float(Vrui::getFrameTime()/fadeTime):1.0f;
	if(step>1.0f)
		step=1.0f;
	bool fading=false;
	fading=brightness.update(step*2.0f)||fading; // A dip to dark and back takes one fade time in total
	fading=fillOpacity.update(step)||fading;
	fading=overlayOpacity.update(step)||fading;
	fading=contourOpacity.update(step)||fading;
	fading=barbOpacity.update(step)||fading;
	fading=markerOpacity.update(step)||fading;
	fading=labelOpacity.update(step)||fading;
	fading=legendOpacity.update(step)||fading;
	fading=targetOpacity.update(step)||fading;
	fading=challengeOpacity.update(step)||fading;
	
	/* Swap what the overlay shows once the old overlay has faded out: */
	if(overlayKind!=wantedOverlayKind()&&overlayOpacity.current==0.0f)
		{
		overlayKind=wantedOverlayKind();
		++fieldVersion;
		updateTargets();
		fading=true;
		}
	if(colormapFade.target>0.0f)
		{
		if(colormapFade.update(step))
			fading=true;
		else
			{
			/* The new color map has fully faded in and becomes the current one: */
			fillMaps[0]=fillMaps[1];
			++fillMapVersion;
			colormapFade=Fade(0.0f);
			}
		}
	
	/* Apply a change that was waiting for the surface to go dark: */
	if(pendingAction!=0&&brightness.current==0.0f)
		{
		if(pendingAction==1)
			{
			state.preset=pendingPreset;
			notify(state.preset==1?"Surface: sea-level pressure":(state.presets[state.preset].level>600.0?"Lower level: 850 hPa":(upperLevel==500?"Upper level: 500 hPa":"Upper level: 300 hPa")));
			state.dynamics.friction=state.preset==1;
			pushProcessSettings();
			updateTargetFields();
			brightness.target=1.0f;
			}
		else if(pendingAction==3)
			{
			applyTarget();
			updateTargets();
			brightness.target=1.0f;
			}
		else if(pendingAction==4)
			{
			clearTarget();
			updateTargets();
			brightness.target=1.0f;
			}
		else
			{
			state.active=false;
			notify("Topography mode");
			}
		pendingAction=0;
		changed();
		fading=true;
		}
	
	/* Update wind barbs about five times a second: */
	if(barbsDirty&&now-lastBarbUpdate>=0.2)
		{
		updateBarbs();
		updateLabels();
		barbsDirty=false;
		lastBarbUpdate=now;
		}
	
	if(stateVersion!=writtenStateVersion)
		writeStatus();
	else if(state.probe&&now-lastProbeStatus>=1.0)
		{
		/* The readout follows the sand, so the control panel gets a fresh one every second: */
		writeStatus();
		lastProbeStatus=now;
		}
	
	if(fading||barbsDirty||now<bannerUntil)
		Vrui::scheduleUpdate(now+1.0/60.0);
	}

void MetMode::setActive(bool newActive)
	{
	if(newActive&&!state.active)
		{
		/* Enter meteorology mode dark and fade in: */
		state.active=true;
		pendingAction=0;
		brightness=Fade(0.0f);
		brightness.target=1.0f;
		notify("Meteorology mode");
		changed();
		}
	else if(!newActive&&state.active&&pendingAction!=2)
		{
		/* Fade to dark before handing the surface back to topography mode: */
		pendingAction=2;
		brightness.target=0.0f;
		}
	Vrui::requestUpdate();
	}

bool MetMode::command(const std::vector<std::string>& tokens)
	{
	if(tokens.empty())
		return false;
	const std::string& c=tokens[0];
	bool ok=true;
	double now=Vrui::getApplicationTime();
	
	if(is(c,"mode"))
		{
		if(tokens.size()==1||is(tokens[1],"toggle"))
			setActive(!state.active||pendingAction==2);
		else if(is(tokens[1],"met"))
			setActive(true);
		else if(is(tokens[1],"topo"))
			setActive(false);
		else
			ok=false;
		}
	else if(is(c,"preset"))
		{
		int newPreset=state.preset;
		if(tokens.size()==1||is(tokens[1],"toggle"))
			newPreset=state.preset==0?1:0; // Between the upper level and the surface; the lower level is chosen by name
		else if(is(tokens[1],"next"))
			newPreset=state.preset==0?2:(state.preset==2?1:0); // Top down: upper level, lower level, surface
		else if(is(tokens[1],"upper")||is(tokens[1],"300")||is(tokens[1],"500"))
			newPreset=0;
		else if(is(tokens[1],"surface"))
			newPreset=1;
		else if(is(tokens[1],"850")||is(tokens[1],"lower"))
			newPreset=2;
		else
			ok=false;
		if(ok&&newPreset!=state.preset)
			{
			/* Dip to dark, switch, and come back: */
			pendingAction=1;
			pendingPreset=newPreset;
			brightness.target=0.0f;
			}
		}
	else if(is(c,"coriolis"))
		ok=setSwitch(state.dynamics.coriolis,tokens);
	else if(is(c,"hemisphere"))
		state.dynamics.latitude=-state.dynamics.latitude;
	else if(is(c,"latitude")&&tokens.size()==2)
		{
		/* Stepping a value switches it on; latitude is one signed value that steps straight through the equator: */
		if(is(tokens[1],"up"))
			state.dynamics.latitude+=5.0;
		else if(is(tokens[1],"down"))
			state.dynamics.latitude-=5.0;
		else
			state.dynamics.latitude=atof(tokens[1].c_str());
		state.dynamics.latitude=clampValue(state.dynamics.latitude,-90.0,90.0);
		state.dynamics.coriolis=true;
		}
	else if(is(c,"friction"))
		ok=setSwitch(state.dynamics.friction,tokens);
	else if(is(c,"frictionAngle")&&tokens.size()==2)
		{
		if(is(tokens[1],"up"))
			state.dynamics.frictionAngle+=5.0;
		else if(is(tokens[1],"down"))
			state.dynamics.frictionAngle-=5.0;
		else
			state.dynamics.frictionAngle=atof(tokens[1].c_str());
		state.dynamics.frictionAngle=clampValue(state.dynamics.frictionAngle,0.0,85.0);
		state.dynamics.friction=true;
		}
	else if(is(c,"fill"))
		ok=setSwitch(state.fill,tokens);
	else if(is(c,"contours"))
		ok=setSwitch(state.contours,tokens);
	else if(is(c,"barbs"))
		ok=setSwitch(state.barbs,tokens);
	else if(is(c,"markers"))
		ok=setSwitch(state.markers,tokens);
	else if(is(c,"labels"))
		{
		/* Contour labels: off, small, or large; next steps through the three: */
		if(tokens.size()==2&&(is(tokens[1],"small")||is(tokens[1],"large")))
			{
			state.labels=true;
			state.labelsLarge=is(tokens[1],"large");
			}
		else if(tokens.size()==2&&is(tokens[1],"next"))
			{
			if(!state.labels)
				{
				state.labels=true;
				state.labelsLarge=false;
				}
			else if(!state.labelsLarge)
				state.labelsLarge=true;
			else
				state.labels=false;
			}
		else
			ok=setSwitch(state.labels,tokens);
		}
	else if(is(c,"legend"))
		ok=setSwitch(state.legend,tokens);
	else if(is(c,"statusFile")&&tokens.size()==2)
		statusFileName=tokens[1];
	else if(is(c,"vorticity"))
		{
		/* Vorticity and convergence share one overlay, so switching one on switches the other off: */
		ok=setSwitch(state.vorticity,tokens);
		if(state.vorticity)
			state.convergence=state.advection=state.vorticityAdvection=false;
		}
	else if(is(c,"temperature")&&tokens.size()==2)
		{
		/* The fixed temperature field: */
		if(is(tokens[1],"off"))
			state.temperature=0;
		else if(is(tokens[1],"gradient"))
			state.temperature=1;
		else if(is(tokens[1],"front"))
			state.temperature=2;
		else if(is(tokens[1],"next"))
			state.temperature=(state.temperature+1)%3;
		else
			ok=false;
		buildTemperature();
		if(state.temperature==0)
			state.advection=false;
		}
	else if(is(c,"advection"))
		{
		/* Temperature advection uses the overlay, and needs a temperature field: */
		ok=setSwitch(state.advection,tokens);
		if(state.advection)
			{
			state.vorticity=state.convergence=state.vorticityAdvection=false;
			if(state.temperature==0)
				{
				state.temperature=1;
				buildTemperature();
				}
			}
		}
	else if(is(c,"vorticityAdvection"))
		{
		ok=setSwitch(state.vorticityAdvection,tokens);
		if(state.vorticityAdvection)
			state.vorticity=state.convergence=state.advection=false;
		}
	else if(is(c,"probe")&&tokens.size()>=2)
		{
		/* The point readout: on or off, moved a step at a time, or placed by percent of the box from the west and south walls: */
		const double step=0.04;
		if(tokens.size()==3&&atof(tokens[1].c_str())>=0.0&&atof(tokens[2].c_str())>=0.0&&isdigit(tokens[1][0])&&isdigit(tokens[2][0]))
			{
			state.probeX=atof(tokens[1].c_str())*0.01;
			state.probeY=atof(tokens[2].c_str())*0.01;
			state.probe=true;
			}
		else if(is(tokens[1],"left"))
			state.probeX-=step;
		else if(is(tokens[1],"right"))
			state.probeX+=step;
		else if(is(tokens[1],"up"))
			state.probeY+=step*boxSize[0]/boxSize[1];
		else if(is(tokens[1],"down"))
			state.probeY-=step*boxSize[0]/boxSize[1];
		else
			ok=setSwitch(state.probe,tokens);
		if(ok&&!is(tokens[1],"off")&&!is(tokens[1],"toggle"))
			state.probe=true; // Moving it shows it
		/* Keep it out of the masked band along the walls: */
		double bandX=borderWidth/mapWidth,bandY=bandX*boxSize[0]/boxSize[1];
		state.probeX=clampValue(state.probeX,bandX,1.0-bandX);
		state.probeY=clampValue(state.probeY,bandY,1.0-bandY);
		lastProbeStatus=0.0;
		}
	else if(is(c,"advectionExercise"))
		{
		/* Everything for the exercise at once: 850 hPa heights, the temperature gradient as dashed isotherms, advection shaded, no color fill: */
		state.temperature=1;
		buildTemperature();
		state.advection=true;
		state.vorticity=state.convergence=state.vorticityAdvection=false;
		state.fill=false;
		state.shadeSpeed=false;
		state.contours=state.barbs=true;
		if(state.preset!=2)
			{
			pendingAction=1;
			pendingPreset=2;
			brightness.target=0.0f;
			}
		}
	else if(is(c,"convergence"))
		{
		ok=setSwitch(state.convergence,tokens);
		if(state.convergence)
			state.vorticity=state.advection=state.vorticityAdvection=false;
		}
	else if(is(c,"frameTime"))
		ok=setSwitch(state.showFrameTime,tokens);
	else if(is(c,"metContourInterval")&&tokens.size()==2)
		{
		Preset& preset=state.presets[state.preset];
		if(is(tokens[1],"next"))
			{
			/* Step through half, one, and two times the preset's default interval: */
			double base=defaults.presets[state.preset].contourInterval;
			double ratio=preset.contourInterval/base;
			preset.contourInterval=base*(ratio<0.75?1.0:(ratio<1.5?2.0:0.5));
			}
		else if(atof(tokens[1].c_str())>0.0)
			preset.contourInterval=atof(tokens[1].c_str());
		else
			ok=false;
		if(ok)
			pushProcessSettings();
		}
	else if(is(c,"scalePerCm")&&tokens.size()==2)
		{
		/* How many meters or hPa one cm of sand stands for; less makes every wind gentler: */
		Preset& preset=state.presets[state.preset];
		double factory=factoryDefaults.presets[state.preset].scalePerCm;
		double step=factory/12.0; // 4 m at the upper level's 48 m per cm
		double value=preset.scalePerCm;
		if(is(tokens[1],"up"))
			value=(floor(value/step+0.5)+1.0)*step;
		else if(is(tokens[1],"down"))
			value=(floor(value/step+0.5)-1.0)*step;
		else if(atof(tokens[1].c_str())>0.0)
			value=atof(tokens[1].c_str());
		else
			ok=false;
		if(ok&&haveTarget)
			scaleRefused=true; // A challenge target carries its own scale, and its handout states it
		else if(ok)
			{
			/* Stay within a quarter of and three times the configured scale: */
			preset.scalePerCm=value<factory*0.25?factory*0.25:(value>factory*3.0?factory*3.0:value);
			barbSteps.clear();
			pushProcessSettings();
			}
		}
	else if(is(c,"convergenceColors")&&tokens.size()==2)
		{
		/* Switch the convergence overlay among the diverging color maps: */
		int newIndex=-1;
		if(is(tokens[1],"next"))
			newIndex=(state.convergenceMap+1)%int(overlayMapNames.size());
		else
			for(size_t i=0;i<overlayMapNames.size();++i)
				if(is(tokens[1],overlayMapNames[i].c_str()))
					newIndex=int(i);
		if(newIndex>=0)
			{
			state.convergenceMap=newIndex;
			loadColorMap(overlayMapNames[size_t(newIndex)],overlayMaps[1]);
			++overlayMapVersion;
			}
		else
			ok=false;
		}
	else if(is(c,"metColormap")&&tokens.size()==2)
		{
		/* Color map changes are limited to one a second and never interrupt a running cross-fade: */
		if(now-lastColormapChange>=1.0&&colormapFade.target==0.0f)
			{
			int newIndex=-1;
			if(is(tokens[1],"next"))
				newIndex=(state.colormap+1)%int(colormapNames.size());
			else
				for(size_t i=0;i<colormapNames.size();++i)
					if(is(tokens[1],colormapNames[i].c_str()))
						newIndex=int(i);
			if(newIndex>=0&&newIndex!=state.colormap)
				{
				state.colormap=newIndex;
				loadColorMap(colormapNames[size_t(newIndex)],fillMaps[1]);
				++fillMapVersion;
				colormapFade=Fade(0.0f);
				colormapFade.target=1.0f;
				lastColormapChange=now;
				}
			else if(newIndex<0)
				ok=false;
			}
		}
	else if(is(c,"smoothing")&&tokens.size()==3)
		{
		double s1=atof(tokens[1].c_str()),s2=atof(tokens[2].c_str());
		if(s1>=0.0&&s2>=0.0)
			{
			state.sigma1=s1;
			state.sigma2=s2<s1?s1:s2; // The overlay width is never smaller than the contour width
			pushProcessSettings();
			updateTargetFields();
			}
		else
			ok=false;
		}
	else if(is(c,"barbSpacing")&&tokens.size()==2&&atof(tokens[1].c_str())>0.0)
		{
		state.barbSpacing=atof(tokens[1].c_str());
		barbSteps.clear();
		}
	else if(is(c,"fillRange")&&tokens.size()==3&&atof(tokens[2].c_str())>atof(tokens[1].c_str()))
		{
		state.fillRange[state.preset][0]=atof(tokens[1].c_str());
		state.fillRange[state.preset][1]=atof(tokens[2].c_str());
		}
	else if(is(c,"reset"))
		{
		/* Return every value to the loaded defaults, keeping the current mode and preset: */
		bool active=state.active;
		int preset=state.preset;
		int oldColormap=state.colormap;
		int oldConvergenceMap=state.convergenceMap;
		state=defaults;
		if(state.convergenceMap!=oldConvergenceMap)
			{
			loadColorMap(overlayMapNames[size_t(state.convergenceMap)],overlayMaps[1]);
			++overlayMapVersion;
			}
		state.active=active;
		state.preset=preset;
		if(preset!=defaults.preset)
			state.dynamics.friction=preset==1; // On another preset than the saved one, friction follows the level
		if(state.colormap!=oldColormap)
			{
			loadColorMap(colormapNames[size_t(state.colormap)],fillMaps[1]);
			++fillMapVersion;
			colormapFade=Fade(0.0f);
			colormapFade.target=1.0f;
			lastColormapChange=now;
			}
		if(haveTarget)
			{
			/* A loaded target keeps its own vertical mapping: */
			int targetPreset=target.preset.kind==Preset::UpperAir?0:1;
			state.presets[targetPreset]=target.preset;
			if(target.haveFillRange)
				{
				state.fillRange[targetPreset][0]=target.fillRange[0];
				state.fillRange[targetPreset][1]=target.fillRange[1];
				}
			}
		barbSteps.clear();
		pushProcessSettings();
		updateTargetFields();
		}
	else if(is(c,"screenshot")&&tokens.size()==2)
		{
		Vrui::getWindow(0)->requestScreenshot(tokens[1].c_str());
		}
	else if(is(c,"balance"))
		{
		/* The wind balance: geostrophic, or gradient wind, which adds the centrifugal force of curved flow: */
		if(tokens.size()==1||is(tokens[1],"toggle"))
			state.dynamics.gradient=!state.dynamics.gradient;
		else if(is(tokens[1],"gradient"))
			state.dynamics.gradient=true;
		else if(is(tokens[1],"geostrophic"))
			state.dynamics.gradient=false;
		else
			ok=false;
		barbSteps.clear();
		}
	else if(is(c,"windSymbols"))
		{
		/* Barbs, or arrows for people who have not learned barbs yet: */
		if(tokens.size()==1||is(tokens[1],"toggle"))
			state.arrows=!state.arrows;
		else if(is(tokens[1],"arrows"))
			state.arrows=true;
		else if(is(tokens[1],"barbs"))
			state.arrows=false;
		else
			ok=false;
		state.barbs=true;
		}
	else if(is(c,"shading"))
		{
		/* What the color fill shows: the field itself, or wind speed: */
		if(tokens.size()==1||is(tokens[1],"toggle"))
			state.shadeSpeed=!state.shadeSpeed;
		else if(is(tokens[1],"speed"))
			state.shadeSpeed=true;
		else if(is(tokens[1],"height")||is(tokens[1],"field"))
			state.shadeSpeed=false;
		else
			ok=false;
		state.fill=true;
		}
	else if(is(c,"dumpFields")&&tokens.size()==2)
		{
		/* Write the current CPU fields as text, for analysis outside the sandbox: */
		if(haveResult)
			{
			const Result& result=results.getLockedValue();
			std::ofstream dump(tokens[1].c_str());
			dump<<gridSize[0]<<' '<<gridSize[1]<<' '<<result.fields.cellSize<<' '<<result.preset.refValue<<' '<<result.preset.scalePerCm<<' '<<state.sigma1<<' '<<state.sigma2<<std::endl;
			for(int pass=0;pass<2;++pass)
				for(int y=0;y<gridSize[1];++y)
					{
					for(int x=0;x<gridSize[0];++x)
						dump<<(pass==0?result.fields.value(x,y):result.fields.laplacian(x,y))<<' ';
					dump<<std::endl;
					}
			}
		}
	else if(is(c,"challenge"))
		ok=challengeCommand(tokens);
	else if(is(c,"status"))
		{
		/* Force the status file to be rewritten: */
		}
	else
		return false;
	
	if(!ok)
		std::cerr<<"MetMode: Malformed "<<c<<" command"<<std::endl;
	if(state.temperature!=0)
		buildTemperature(); // It follows the hemisphere
	if(ok)
		{
		std::string notice=describeChange(tokens);
		if(!notice.empty())
			notify(notice);
		}
	scaleRefused=false;
	updateTargets();
	changed();
	Vrui::requestUpdate();
	return true;
	}

void MetMode::drawBarb(const MetMode::BarbInstance& barb,bool feathersLeft) const
	{
	if(barb.step<=0)
		{
		/* Calm: a circle around the station point: */
		glBegin(GL_LINE_LOOP);
		float radius=barbLength*0.12f;
		for(int i=0;i<16;++i)
			{
			float angle=float(i)*float(2.0*pi/16.0);
			glVertex3f(barb.x+cosf(angle)*radius,barb.y+sinf(angle)*radius,barb.z);
			}
		glEnd();
		return;
		}
	
	/* The shaft runs from the station point into the wind: */
	float ux=-barb.dx,uy=-barb.dy; // Unit vector pointing upwind
	float sx=feathersLeft?-barb.dy:barb.dy; // Unit vector toward the side the feathers are on
	float sy=feathersLeft?barb.dx:-barb.dx;
	float endX=barb.x+ux*barbLength,endY=barb.y+uy*barbLength;
	float full=barbLength*0.4f; // Length of a full feather
	float gap=barbLength*0.13f; // Distance between feathers along the shaft
	float fx=sx*0.94f+ux*0.34f,fy=sy*0.94f+uy*0.34f; // Feathers lean back toward the end of the shaft
	
	int flags=barb.step/10;
	int rest=barb.step-flags*10;
	int fulls=rest/2;
	int half=rest-fulls*2;
	
	glBegin(GL_LINES);
	glVertex3f(barb.x,barb.y,barb.z);
	glVertex3f(endX,endY,barb.z);
	float pos=0.0f; // Distance of the next feather from the end of the shaft
	if(flags==0&&fulls==0)
		pos=gap; // A lone half feather sits in from the end, so it cannot be read as a full one
	glEnd();
	
	/* Flags: */
	if(flags>0)
		{
		/* A pennant is an isosceles triangle standing on the shaft: one side leans like a feather, the other is its mirror image, so pennants cannot be mistaken for thick feathers: */
		float base=full*0.34f*2.0f;
		glBegin(GL_TRIANGLES);
		for(int i=0;i<flags;++i)
			{
			float ax=endX-ux*pos,ay=endY-uy*pos;
			float bx=endX-ux*(pos+base),by=endY-uy*(pos+base);
			glVertex3f(ax,ay,barb.z);
			glVertex3f(bx+fx*full,by+fy*full,barb.z);
			glVertex3f(bx,by,barb.z);
			pos+=base+gap*0.15f;
			}
		glEnd();
		
		/* Outline each pennant at the current line width, so the wide light pass leaves the same border around it as around the feathers: */
		float outlinePos=0.0f;
		for(int i=0;i<flags;++i)
			{
			float ax=endX-ux*outlinePos,ay=endY-uy*outlinePos;
			float bx=endX-ux*(outlinePos+base),by=endY-uy*(outlinePos+base);
			glBegin(GL_LINE_LOOP);
			glVertex3f(ax,ay,barb.z);
			glVertex3f(bx+fx*full,by+fy*full,barb.z);
			glVertex3f(bx,by,barb.z);
			glEnd();
			outlinePos+=base+gap*0.15f;
			}
		pos+=gap*0.5f;
		}
	
	glBegin(GL_LINES);
	for(int i=0;i<fulls;++i)
		{
		float ax=endX-ux*pos,ay=endY-uy*pos;
		glVertex3f(ax,ay,barb.z);
		glVertex3f(ax+fx*full,ay+fy*full,barb.z);
		pos+=gap;
		}
	if(half>0)
		{
		float ax=endX-ux*pos,ay=endY-uy*pos;
		glVertex3f(ax,ay,barb.z);
		glVertex3f(ax+fx*full*0.5f,ay+fy*full*0.5f,barb.z);
		}
	glEnd();
	}

void MetMode::beginBoxSpace(const PTransform& projectionModelview) const
	{
	glPushAttrib(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_ENABLE_BIT|GL_LINE_BIT|GL_POLYGON_BIT|GL_TEXTURE_BIT);
	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_LINE_SMOOTH);
	
	/* Draw in box space: */
	PTransform boxToClip=projectionModelview;
	boxToClip*=Geometry::invert(boxTransform);
	GLdouble matrix[16];
	for(int j=0;j<4;++j)
		for(int i=0;i<4;++i)
			matrix[j*4+i]=boxToClip.getMatrix()(i,j);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixd(matrix);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	}

void MetMode::endBoxSpace(void) const
	{
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glPopAttrib();
	}

void MetMode::renderBanner(const PTransform& projectionModelview) const
	{
	/* Topography mode: only the notice of the last change is drawn over the stock picture: */
	if(Vrui::getApplicationTime()>=bannerUntil||bannerText.empty())
		return;
	glUseProgramObjectARB(0);
	beginBoxSpace(projectionModelview);
	glActiveTextureARB(GL_TEXTURE0_ARB);
	drawBanner();
	endBoxSpace();
	}

void MetMode::render(const PTransform& projectionModelview,GLContextData& contextData,TextureTracker& textureTracker) const
	{
	DataItem* dataItem=contextData.retrieveDataItem<DataItem>(this);
	const Preset& preset=haveResult?results.getLockedValue().preset:state.presets[state.preset];
	
	/*********************************************************************
	First pass: the sand surface, colored by the surface shader
	*********************************************************************/
	
	dataItem->surfaceShader.use();
	textureTracker.reset();
	
	/* Bind the current depth image and upload the transformations: */
	dataItem->surfaceShader.uploadUniform(depthImageRenderer->bindDepthTexture(contextData,textureTracker));
	PTransform pmvdp=projectionModelview;
	pmvdp*=depthImageRenderer->getDepthProjection();
	dataItem->surfaceShader.uploadUniform(pmvdp);
	dataItem->surfaceShader.uploadUniform(boxDepthProjection);
	
	/* Bind the field texture, uploading new fields if there are any: */
	dataItem->surfaceShader.uploadUniform(textureTracker.bindTexture(GL_TEXTURE_2D,dataItem->fieldTexture));
	if(haveResult&&dataItem->fieldVersion!=fieldVersion)
		{
		const Fields& fields=results.getLockedValue().fields;
		size_t numTexels=fields.value.values.size();
		bool useTarget=haveTarget&&targetFields.value.values.size()==numTexels;
		std::vector<GLfloat> texels(numTexels*4);
		
		/* Convergence is the negative divergence of the wind as it is plotted, which depends on the balance and on friction: */
		Grid divergence;
		if(overlayKind==2)
			calcDivergence(fields,preset,state.dynamics,divergence);
		bool useTemperature=state.temperature!=0&&temperatureGrid.values.size()==numTexels;
		bool noBalance=false;
		Grid advection;
		if(overlayKind==5&&useTemperature)
			calcTemperatureAdvection(fields,preset,state.dynamics,temperatureGrid,advection);
		if(overlayKind==6)
			calcVorticityAdvection(fields,preset,state.dynamics,advection);
		float cyclonicSign=state.dynamics.latitude<0.0?-1.0f:1.0f; // So that cyclonic vorticity arriving has the same color in both hemispheres
		for(size_t i=0;i<numTexels;++i)
			{
			/* Red: the field; green: what the overlay shades; blue: the target's field; alpha: wind speed in kt: */
			texels[i*4]=GLfloat(double(fields.value.values[i])-preset.refValue);
			if(overlayKind==6)
				texels[i*4+1]=cyclonicSign*advection.values[i]*1.0e9f; // 1e-9/s^2
			else if(overlayKind==5)
				texels[i*4+1]=useTemperature?advection.values[i]*86400.0f:0.0f; // Degrees C per day
			else if(overlayKind==2)
				texels[i*4+1]=-divergence.values[i];
			else if(overlayKind==3)
				texels[i*4+1]=useTarget?fields.value.values[i]-targetFields.value.values[i]:0.0f;
			else if(overlayKind==4)
				texels[i*4+1]=useTarget?fields.laplacian.values[i]-targetFields.laplacian.values[i]:0.0f;
			else
				texels[i*4+1]=fields.laplacian.values[i];
			if(useTemperature)
				texels[i*4+2]=GLfloat(double(temperatureGrid.values[i])*preset.contourInterval/isothermInterval); // Scaled so the dashed layer's contour spacing becomes the isotherm interval
			else
				texels[i*4+2]=useTarget?GLfloat(double(targetFields.value.values[i])-preset.refValue):0.0f;
			if(gradientBalanceExists(fields.curvature.values[i],preset,state.dynamics))
				texels[i*4+3]=GLfloat(calcWind(fields.gradX.values[i],fields.gradY.values[i],fields.curvature.values[i],preset,state.dynamics).speed()*msToKnots);
			else
				{
				texels[i*4+3]=-40.0f; // Marks cells with no balanced wind; the shader hatches them
				noBalance=true;
				}
			}
		haveNoBalance=noBalance;
		glTexSubImage2D(GL_TEXTURE_2D,0,0,0,gridSize[0],gridSize[1],GL_RGBA,GL_FLOAT,&texels[0]);
		dataItem->fieldVersion=fieldVersion;
		}
	
	/* Bind the color maps: */
	dataItem->surfaceShader.uploadUniform(textureTracker.bindTexture(GL_TEXTURE_2D,dataItem->fillMapTexture));
	if(dataItem->fillMapVersion!=fillMapVersion)
		{
		glTexSubImage2D(GL_TEXTURE_2D,0,0,0,256,1,GL_RGB,GL_FLOAT,&fillMaps[0][0]);
		glTexSubImage2D(GL_TEXTURE_2D,0,0,1,256,1,GL_RGB,GL_FLOAT,&fillMaps[1][0]);
		dataItem->fillMapVersion=fillMapVersion;
		}
	dataItem->surfaceShader.uploadUniform(textureTracker.bindTexture(GL_TEXTURE_2D,dataItem->overlayMapTexture));
	if(dataItem->overlayMapVersion!=overlayMapVersion)
		{
		for(int i=0;i<5;++i)
			glTexSubImage2D(GL_TEXTURE_2D,0,0,i,256,1,GL_RGB,GL_FLOAT,&overlayMaps[i][0]);
		dataItem->overlayMapVersion=overlayMapVersion;
		}
	
	/* Upload the display settings: */
	dataItem->surfaceShader.uploadUniform(GLfloat(gridSize[0]),GLfloat(gridSize[1]));
	const double* range=state.fillRange[state.preset];
	if(state.shadeSpeed)
		dataItem->surfaceShader.uploadUniform(0.0f,GLfloat(1.0/speedFillMax),haveResult?fillOpacity.current:0.0f,colormapFade.current);
	else
		dataItem->surfaceShader.uploadUniform(GLfloat(range[0]-preset.refValue),GLfloat(1.0/(range[1]-range[0])),haveResult?fillOpacity.current:0.0f,colormapFade.current);
	/* Vorticity is shaded as cyclonic or anticyclonic, so lows have the same color in both hemispheres: */
	double cyclonic=state.dynamics.latitude<0.0?-1.0:1.0;
	double overlayFactor=overlayKind==3||overlayKind==5||overlayKind==6?1.0:(overlayKind==2?1.0:cyclonic*calcVorticity(1.0,preset,state.dynamics))*1.0e5;
	double overlayEnd=overlayKind==3?differenceIntervals*preset.contourInterval:(overlayKind==5?advectionMax:(overlayKind==6?vorticityAdvectionMax:overlayMax));
	dataItem->surfaceShader.uploadUniform(GLfloat(overlayFactor),GLfloat(1.0/overlayEnd),haveResult?overlayOpacity.current:0.0f,GLfloat(borderWidth/mapWidth));
	dataItem->surfaceShader.uploadUniform(GLfloat(1.0/preset.contourInterval),haveResult?contourOpacity.current:0.0f,contourWidth*0.5f,baseContourWidth*0.5f);
	dataItem->surfaceShader.uploadUniform(1.0f,1.0f,1.0f,brightness.current);
	dataItem->surfaceShader.uploadUniform(glIsEnabled(GL_FRAMEBUFFER_SRGB)?1.0f:0.0f);
	dataItem->surfaceShader.uploadUniform(haveResult&&(haveTarget||state.temperature!=0)?targetOpacity.current:0.0f,contourWidth*0.5f+0.5f,14.0f,overlayKind==2||overlayKind==5||overlayKind==6?0.0f:1.0f); // Convergence and advection are shaded only, with no zero line
	dataItem->surfaceShader.uploadUniform(state.shadeSpeed?1.0f:0.0f);
	dataItem->surfaceShader.uploadUniform(GLfloat(overlayMapRow(overlayKind)));
	
	depthImageRenderer->renderSurfaceTemplate(contextData);
	Shader::unuse();
	
	/*********************************************************************
	Second pass: wind barbs, highs and lows, and text, drawn as plain
	lines and letters in box space at the height of the sand
	*********************************************************************/
	
	beginBoxSpace(projectionModelview);
	
	if(haveResult&&barbOpacity.current>0.0f)
		{
		/* Feathers point toward lower values: to the left of the wind in the northern hemisphere, to the right in the southern: */
		bool feathersLeft=state.dynamics.latitude>=0.0;
		
		/* Draw every barb twice, a wide light line under a narrow dark one, so it reads on any color: */
		for(int pass=0;pass<2;++pass)
			{
			glLineWidth(pass==0?barbLineWidth+2.5f:barbLineWidth);
			GLfloat shade=pass==0?1.0f:0.0f;
			glColor4f(shade,shade,shade,barbOpacity.current*brightness.current*(pass==0?0.7f:1.0f));
			float full=float(state.barbSpacing/mapWidth*boxSize[0])*0.9f;
			for(std::vector<BarbInstance>::const_iterator bIt=barbInstances.begin();bIt!=barbInstances.end();++bIt)
				{
				if(state.arrows)
					drawArrow(*bIt,full);
				else
					drawBarb(*bIt,feathersLeft);
				}
			}
		}
	
	/* Text is drawn light on a dark patch, since sand is a poor background: */
	glActiveTextureARB(GL_TEXTURE0_ARB);
	font->setHAlignment(GLFont::Center);
	font->setVAlignment(GLFont::VCenter);
	if(haveResult&&markerOpacity.current>0.0f)
		{
		const Result& result=results.getLockedValue();
		font->setTextHeight(markerHeight);
		for(std::vector<Extremum>::const_iterator eIt=result.extrema.begin();eIt!=result.extrema.end();++eIt)
			{
			GLfloat alpha=markerOpacity.current*brightness.current;
			font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
			font->setForegroundColor(eIt->high?GLFont::Color(0.55f,0.75f,1.0f,alpha):GLFont::Color(1.0f,0.6f,0.5f,alpha));
			GLFont::Vector position;
			position[0]=GLfloat((double(eIt->x)+0.5)/double(gridSize[0])*boxSize[0]-boxSize[0]*0.5);
			position[1]=GLfloat((double(eIt->y)+0.5)/double(gridSize[1])*boxSize[1]-boxSize[1]*0.5);
			position[2]=GLfloat((double(eIt->value)-result.preset.refValue)/result.preset.scalePerCm);
			font->drawString(position,eIt->high?"H":"L");
			}
		}
	
	if(haveResult&&labelOpacity.current>0.0f)
		{
		/* Contour labels, so students matching a printed map know which line is which: */
		font->setTextHeight(labelHeights[state.labelsLarge?1:0]);
		font->setHAlignment(GLFont::Center);
		font->setVAlignment(GLFont::VCenter);
		GLfloat alpha=labelOpacity.current*brightness.current;
		font->setBackgroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
		font->setForegroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
		for(std::vector<LabelInstance>::const_iterator lIt=labelInstances.begin();lIt!=labelInstances.end();++lIt)
			{
			char text[32];
			snprintf(text,sizeof(text),"%g",double(lIt->value));
			font->drawString(GLFont::Vector(lIt->x,lIt->y,lIt->z),text);
			}
		}
	
	if(legendOpacity.current>0.0f)
		drawLegend(glIsEnabled(GL_FRAMEBUFFER_SRGB));
	if(targetOpacity.current>0.0f&&!targetLabelInstances.empty())
		{
		/* The target's labels are dark on light, the reverse of the sand's own, and sit just below their line: */
		font->setTextHeight(labelHeights[state.labelsLarge?1:0]);
		font->setHAlignment(GLFont::Center);
		font->setVAlignment(GLFont::Top);
		GLfloat alpha=targetOpacity.current*brightness.current;
		font->setBackgroundColor(GLFont::Color(1.0f,1.0f,1.0f,alpha));
		font->setForegroundColor(GLFont::Color(0.0f,0.0f,0.0f,alpha));
		for(std::vector<LabelInstance>::const_iterator lIt=targetLabelInstances.begin();lIt!=targetLabelInstances.end();++lIt)
			{
			char text[32];
			snprintf(text,sizeof(text),"%g",double(lIt->value));
			font->drawString(GLFont::Vector(lIt->x,lIt->y,lIt->z),text);
			}
		}
	drawNorthArrow();
	if(state.probe)
		drawProbe();
	if(state.temperature!=0)
		drawTemperatureLabels();
	drawBanner();
	if(challengeOpacity.current>0.0f&&haveTarget)
		drawChallengeStrip();
	
	endBoxSpace();
	}

}
