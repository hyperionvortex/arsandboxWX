/***********************************************************************
TestMetFields - Unit tests checking the CPU physics in MetFields against
analytic answers. Needs only a C++ compiler; no GPU, camera, or Vrui.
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
#include <vector>

#include "../MetFields.h"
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
	}

void checkClose(double actual,double expected,double relTolerance,const char* what)
	{
	++numChecked;
	double error=std::fabs(actual-expected);
	double scale=std::fabs(expected)>1.0e-30?std::fabs(expected):1.0;
	if(error/scale>relTolerance)
		{
		++numFailed;
		std::printf("FAILED: %s: got %g, expected %g (off by %.3f%%)\n",what,actual,expected,100.0*error/scale);
		}
	else
		std::printf("ok      %s: %g (expected %g)\n",what,actual,expected);
	}

/* The default box: 160x120 cells over a 100 cm x 75 cm box standing for 3000 km x 2250 km: */
const int gridW=160,gridH=120;
const double boxWidthCm=100.0,boxHeightCm=75.0;
const double mapWidth=3.0e6;
const double cellSize=mapWidth/double(gridW);
const double cmPerCell=boxWidthCm/double(gridW);

Met::Grid makeGrid(const char* spec)
	{
	Met::SyntheticField field(spec);
	Met::Grid grid(gridW,gridH);
	for(int y=0;y<gridH;++y)
		for(int x=0;x<gridW;++x)
			grid(x,y)=float(field((double(x)+0.5)*cmPerCell-boxWidthCm*0.5,(double(y)+0.5)*cmPerCell-boxHeightCm*0.5));
	return grid;
	}

}

int main(void)
	{
	using namespace Met;
	const double sigma1=150.0e3,sigma2=300.0e3;
	
	/* Vertical mapping (spec: with a 7 cm dig depth, 5520 m reaches 5100 m and 1000 hPa reaches 972 hPa): */
	checkClose(Preset::upperAir().value(-7.0),5100.0,1.0e-9,"upper-air value 7 cm below the base plane");
	checkClose(Preset::surface().value(-7.0),972.0,1.0e-9,"surface value 7 cm below the base plane");
	checkClose(Preset::upperAir().value(0.0),5520.0,1.0e-9,"upper-air value at the base plane");
	
	/* Smoothing leaves a constant field and a plane unchanged away from the edges: */
	{
	Grid flat(gridW,gridH,3.0f),smooth;
	gaussianSmooth(flat,sigma1/cellSize,smooth);
	checkClose(smooth(0,0),3.0,1.0e-5,"smoothing preserves a constant at the corner");
	checkClose(smooth(80,60),3.0,1.0e-5,"smoothing preserves a constant in the middle");
	}
	
	/********************************************************************
	Geostrophic wind over a uniform slope. The sand rises 1 cm per 10 cm
	toward the south (-y), so height falls toward the north.
	********************************************************************/
	
	{
	Grid tilt=makeGrid("tilt:0,-0.1");
	Preset preset=Preset::upperAir();
	Fields fields;
	calcFields(tilt,preset,cellSize,sigma1,sigma2,fields);
	
	/* 0.1 cm/cm is 1 cm, or 60 m of height, per 10 cm of box, and 10 cm of box is 300 km: */
	double slope=60.0/3.0e5; // m per m
	checkClose(fields.gradY(80,60),-slope,1.0e-3,"height gradient of the tilted plane");
	checkClose(fields.gradX(80,60),0.0,1.0e-3,"cross gradient of the tilted plane");
	
	Dynamics dyn;
	dyn.latitude=45.0;
	double f=2.0*earthOmega*std::sin(pi/4.0);
	Wind wind=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	double geostrophic=gravity*slope/f;
	checkClose(wind.speed(),geostrophic,0.01,"geostrophic speed at 45N (m/s)");
	checkClose(wind.speed()*msToKnots,37.0,0.02,"geostrophic speed at 45N is about 37 kt (spec: about 40 kt)");
	checkClose(wind.u,geostrophic,0.01,"geostrophic wind is westerly with low heights to the north");
	check(std::fabs(wind.v)<1.0e-3*geostrophic,"geostrophic wind runs parallel to the contours");
	
	/* The other hemisphere reverses the flow: */
	dyn.latitude=-45.0;
	Wind south=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	checkClose(south.u,-geostrophic,0.01,"southern hemisphere reverses the geostrophic wind");
	
	/* Friction turns the wind toward lower values by arctan(r/f) and slows it: */
	dyn.latitude=45.0;
	/* Coriolis changes the wind's direction, not its speed: switched off, the wind blows straight toward lower heights at the speed it had: */
	{
	Dynamics off=dyn;
	off.latitude=45.0;
	off.coriolis=false;
	Wind straight=calcWind(0.0,slope,preset,off);
	checkClose(straight.speed(),geostrophic,1.0e-6,"Coriolis off leaves the wind speed as it was");
	check(straight.v<0.0&&std::fabs(straight.u)<1.0e-9*geostrophic,"and turns the wind straight toward lower heights, here to the south");
	off.latitude=60.0;
	checkClose(calcWind(0.0,slope,preset,off).speed(),gravity*slope/(2.0*earthOmega*std::sin(60.0*pi/180.0)),1.0e-6,"at 60 degrees likewise");
	off.latitude=5.0;
	checkClose(calcWind(0.0,slope,preset,off).speed(),gravity*slope/off.minRate,1.0e-6,"near the Equator the speed is held at the low-latitude bound");
	}
	
	/* Friction is felt only near the ground. The same slope at an upper level is unchanged by the friction switch: */
	dyn.friction=true;
	dyn.frictionAngle=30.0;
	{
	Wind aloft=calcWind(0.0,slope,preset,dyn);
	Dynamics off=dyn;
	off.friction=false;
	Wind aloftOff=calcWind(0.0,slope,preset,off);
	check(aloft.u==aloftOff.u&&aloft.v==aloftOff.v,"aloft, switching friction on changes nothing");
	checkClose(dyn.crossAngle(preset.frictionApplies()),0.0,1.0e-9,"aloft, the wind follows the contours with friction switched on");
	check(calcConvergence(1.0e-9,preset,dyn)==0.0,"aloft, friction gives no convergence");
	}
	
	/* The rest of this block checks the friction formulas themselves, on a level where friction is felt: */
	preset.frictionFelt=true;
	Wind fr=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	double angle=std::atan2(fr.v,fr.u)*180.0/pi; // Low values are to the north, +v
	checkClose(angle,30.0,0.01,"cross-contour angle with friction (degrees toward low)");
	checkClose(std::atan(dyn.r()/dyn.f())*180.0/pi,30.0,1.0e-6,"friction angle equals arctan(r/f)");
	checkClose(fr.speed(),gravity*slope/std::sqrt(f*f+dyn.r()*dyn.r()),0.01,"speed with friction is |G|/sqrt(f^2+r^2)");
	checkClose(fr.speed(),geostrophic*std::cos(30.0*pi/180.0),0.01,"friction slows the wind to geostrophic times cos(angle)");
	
	/* In the southern hemisphere the wind still crosses toward low values: */
	dyn.latitude=-45.0;
	Wind frSouth=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	check(frSouth.v>0.0&&frSouth.u<0.0,"southern hemisphere wind with friction still crosses toward low values");
	
	/* Coriolis off: the flow runs straight down the slope, toward low values: */
	dyn.latitude=45.0;
	dyn.coriolis=false;
	Wind noCor=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	check(std::fabs(noCor.u)<1.0e-6*noCor.speed()&&noCor.v>0.0,"with Coriolis off the wind blows straight toward low values");
	check(dyn.r()>0.0,"friction never drops to zero when f is zero");
	checkClose(dyn.crossAngle(),90.0,1.0e-9,"cross-contour angle is 90 degrees with Coriolis off");
	
	/* At the equator with Coriolis on, the same floor applies: */
	dyn.coriolis=true;
	dyn.latitude=0.0;
	dyn.friction=false;
	Wind equator=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	Dynamics equatorOff=dyn;
	equatorOff.coriolis=false;
	Wind equatorNoCor=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,equatorOff);
	checkClose(equator.speed(),equatorNoCor.speed(),1.0e-6,"at the Equator, Coriolis on or off gives the same speed");
	check(std::fabs(equator.u-equatorNoCor.u)<1.0e-9&&std::fabs(equator.v-equatorNoCor.v)<1.0e-9,"and the same direction: the switch does nothing there");
	}
	
	/* The same slope read as surface pressure: 1 cm is 4 hPa: */
	{
	Grid tilt=makeGrid("tilt:0,-0.1");
	Preset preset=Preset::surface();
	Fields fields;
	calcFields(tilt,preset,cellSize,sigma1,sigma2,fields);
	Dynamics dyn;
	double f=2.0*earthOmega*std::sin(pi/4.0);
	Wind wind=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	double gradP=400.0/3.0e5; // 4 hPa = 400 Pa per 300 km
	checkClose(wind.speed(),gradP/(airDensity*f),0.01,"surface geostrophic speed (1/rho f) grad p (m/s)");
	}
	
	/********************************************************************
	Vorticity at the center of a bowl-shaped low of depth A and radius L:
	the Laplacian is 4A/L^2, so vorticity is (g/f) 4A/L^2.
	********************************************************************/
	
	{
	const double depthCm=6.0,radiusCm=30.0;
	Grid bowl=makeGrid("low:0,0,6,30");
	Preset preset=Preset::upperAir();
	Fields fields;
	
	/* The Laplacian is constant only inside the bowl, so this check uses smoothing widths small enough that the kernel stays inside it: */
	const double tight1=75.0e3,tight2=150.0e3;
	calcFields(bowl,preset,cellSize,tight1,tight2,fields);
	
	double A=depthCm*preset.scalePerCm; // m
	double L=radiusCm/boxWidthCm*mapWidth; // m
	double expectedLaplacian=4.0*A/(L*L);
	checkClose(fields.laplacian(80,60),expectedLaplacian,0.01,"Laplacian at the center of the bowl (m/m^2)");
	
	Dynamics dyn;
	double f=dyn.f();
	double zeta=calcVorticity(fields.laplacian(80,60),preset,dyn);
	checkClose(zeta,gravity/f*expectedLaplacian,0.01,"center vorticity of the low is (g/f) 4A/L^2 (1/s)");
	check(zeta>0.0,"a northern hemisphere low has positive vorticity");
	checkClose(calcConvergence(fields.laplacian(80,60),preset,dyn),0.0,1.0e-9,"no convergence without friction");
	
	dyn.friction=true;
	dyn.frictionAngle=30.0;
	check(calcVorticity(fields.laplacian(80,60),preset,dyn)==zeta,"aloft, friction leaves vorticity unchanged");
	preset.frictionFelt=true; // The formulas below, on a level where friction is felt
	double zetaF=calcVorticity(fields.laplacian(80,60),preset,dyn);
	double conv=calcConvergence(fields.laplacian(80,60),preset,dyn);
	check(conv>0.0,"air converges into a low when friction is on");
	checkClose(conv,dyn.r()/dyn.f()*zetaF,1.0e-6,"convergence is +(r/f) times vorticity");
	checkClose(zetaF,f*gravity*expectedLaplacian/(f*f+dyn.r()*dyn.r()),0.01,"vorticity with friction is f g lap/(f^2+r^2)");
	
	dyn.latitude=-45.0;
	check(calcVorticity(fields.laplacian(80,60),preset,dyn)<0.0,"a southern hemisphere low has negative vorticity");
	check(calcConvergence(fields.laplacian(80,60),preset,dyn)>0.0,"air still converges into a southern hemisphere low");
	
	/* The smoothed center value: smoothing a paraboloid raises its minimum by A*2*sigma^2/L^2: */
	double expectedCenter=preset.refValue-A+A*2.0*tight1*tight1/(L*L);
	checkClose(fields.value(80,60),expectedCenter,2.0e-4,"smoothed height at the center of the low (m)");
	
	/* Highs and lows: one L at the center and nothing else: */
	std::vector<Extremum> extrema;
	findExtrema(fields.value,20,8,float(preset.contourInterval*0.5),extrema);
	for(size_t i=0;i<extrema.size();++i)
		std::printf("        marker %c at (%d, %d), value %g\n",extrema[i].high?'H':'L',extrema[i].x,extrema[i].y,double(extrema[i].value));
	check(extrema.size()==1,"the bowl gives exactly one marker");
	if(!extrema.empty())
		{
		check(!extrema[0].high,"the marker is a low");
		check(std::abs(extrema[0].x-80)<=1&&std::abs(extrema[0].y-60)<=1,"the low marker is at the center");
		}
	
	/* With the default smoothing widths the kernel's tails reach the rim of this 900 km low, and the center vorticity reads about 5% low: */
	calcFields(bowl,preset,cellSize,sigma1,sigma2,fields);
	double defaultRatio=double(fields.laplacian(80,60))/expectedLaplacian;
	std::printf("        default smoothing gives %.1f%% of the analytic center vorticity\n",100.0*defaultRatio);
	check(defaultRatio>0.90&&defaultRatio<1.0,"default smoothing lowers the center vorticity of a 900 km low by less than 10%");
	
	/*
	The overlay smoothing width decides whether vorticity matches the drawn
	contours. A Gaussian low of amplitude A and radius s, smoothed at
	width sigma, has the center Laplacian 2A/s^2 * (s^2/(s^2+sigma^2))^2.
	*/
	{
	Grid gaussLow=makeGrid("gauss:0,0,-6,10"); // 360 m deep, radius 300 km
	const double s=300.0e3;
	const double rawLaplacian=2.0*360.0/(s*s);

	/* With equal widths the overlay is the Laplacian of the contoured field itself: */
	calcFields(gaussLow,preset,cellSize,sigma1,sigma1,fields);
	double contourLaplacian=(double(fields.value(79,60))+double(fields.value(81,60))+double(fields.value(80,59))+double(fields.value(80,61))-4.0*double(fields.value(80,60)))/(cellSize*cellSize);
	checkClose(fields.laplacian(80,60),contourLaplacian,0.01,"equal smoothing widths: overlay Laplacian equals the Laplacian of the contoured field");
	double f1=s*s/(s*s+sigma1*sigma1);
	checkClose(double(fields.laplacian(80,60))/rawLaplacian,f1*f1,0.02,"equal smoothing widths: share of the unsmoothed center vorticity of a 300 km low");
	double equalLaplacian=fields.laplacian(80,60);

	/* With the default widths the overlay is weaker than the contours imply: */
	calcFields(gaussLow,preset,cellSize,sigma1,sigma2,fields);
	double f2=s*s/(s*s+sigma2*sigma2);
	checkClose(double(fields.laplacian(80,60))/rawLaplacian,f2*f2,0.02,"default smoothing widths: share of the unsmoothed center vorticity of a 300 km low");
	std::printf("        default widths show %.0f%% of the vorticity the drawn contours carry for a 300 km low\n",100.0*double(fields.laplacian(80,60))/equalLaplacian);
	}

	/* Flat sand gets no markers: */
	Grid flat(gridW,gridH,0.0f);
	calcFields(flat,preset,cellSize,sigma1,sigma2,fields);
	findExtrema(fields.value,20,8,float(preset.contourInterval*0.5),extrema);
	check(extrema.empty(),"flat sand gets no markers");
	}
	
	/* Gradient wind: the centrifugal force of curved flow slows the wind around lows and speeds it up around highs: */
	{
	Preset preset=Preset::upperAir();
	Dynamics dyn;
	double f=dyn.f();
	Fields fields;
	const double tight1=75.0e3,tight2=150.0e3; // Small enough that the kernel stays inside the bowl
	
	/* A bowl-shaped low of depth A and radius L has the curvature term 2A/L^2 everywhere inside, half its Laplacian: */
	calcFields(makeGrid("low:0,0,6,30"),preset,cellSize,tight1,tight2,fields);
	double term=2.0*6.0*preset.scalePerCm/(900.0e3*900.0e3);
	int px=96,py=60; // 10 cm, or 300 km, east of the center
	checkClose(fields.curvature(px,py),term,0.02,"curvature term inside a bowl-shaped low is 2A/L^2");
	check(gradientWindFactor(fields.curvature(px,py),preset,dyn)==1.0,"with geostrophic balance selected, the wind is not adjusted");
	Wind geo=calcWind(fields.gradX(px,py),fields.gradY(px,py),fields.curvature(px,py),preset,dyn);
	dyn.gradient=true;
	Wind grad=calcWind(fields.gradX(px,py),fields.gradY(px,py),fields.curvature(px,py),preset,dyn);
	double radius=(double(px)+0.5-80.0)*cellSize;
	check(grad.speed()<geo.speed(),"gradient wind around a low is slower than geostrophic");
	checkClose(grad.speed()*grad.speed()/radius+f*grad.speed(),f*geo.speed(),0.02,"it satisfies V^2/R + f V = f Vg");
	checkClose(grad.u*geo.v,grad.v*geo.u,1.0e-6*geo.speed()*geo.speed()+1.0e-12,"and blows in the same direction");
	std::printf("        300 km from the low's center: geostrophic %.1f kt, gradient %.1f kt\n",geo.speed()*msToKnots,grad.speed()*msToKnots);
	
	/* Around a high it is faster, by at most a factor of 2: */
	calcFields(makeGrid("high:0,0,0.5,30"),preset,cellSize,tight1,tight2,fields);
	double factor=gradientWindFactor(fields.curvature(px,py),preset,dyn);
	check(fields.curvature(px,py)<0.0&&factor>1.0&&factor<2.0,"gradient wind around a weak high is faster than geostrophic");
	geo=calcWind(fields.gradX(px,py),fields.gradY(px,py),preset,dyn);
	grad=calcWind(fields.gradX(px,py),fields.gradY(px,py),fields.curvature(px,py),preset,dyn);
	checkClose(f*grad.speed()-grad.speed()*grad.speed()/radius,f*geo.speed(),0.02,"it satisfies f V - V^2/R = f Vg");
	calcFields(makeGrid("high:0,0,12,30"),preset,cellSize,tight1,tight2,fields);
	factor=gradientWindFactor(fields.curvature(px,py),preset,dyn);
	check(factor==0.0&&!gradientBalanceExists(fields.curvature(px,py),preset,dyn),"around a high too sharp for any balance, no wind is given");
	{
	/* Up to the limit the factor is the exact gradient wind, rising to 2: */
	double limitTerm=-dyn.f()*dyn.f()/(4.0*preset.forceFactor()); // Curvature term at which gradient balance ends
	checkClose(gradientWindFactor(limitTerm*0.5,preset,dyn),2.0/(1.0+std::sqrt(0.5)),1.0e-9,"at half the limiting curvature the factor is the exact gradient wind");
	checkClose(gradientWindFactor(limitTerm*0.999999,preset,dyn),2.0,0.01,"at the limit the wind is twice geostrophic");
	check(gradientBalanceExists(limitTerm*0.99,preset,dyn)&&!gradientBalanceExists(limitTerm*1.01,preset,dyn),"balance ends where 4cT/f^2 passes -1");
	Dynamics geostrophic=dyn;
	geostrophic.gradient=false;
	check(gradientBalanceExists(limitTerm*5.0,preset,geostrophic),"geostrophic balance exists however sharp the high");
	}
	
	/* Straight flow is not changed, and without Coriolis there is nothing to adjust: */
	calcFields(makeGrid("tilt:0,-0.1"),preset,cellSize,sigma1,sigma2,fields);
	checkClose(gradientWindFactor(fields.curvature(80,60),preset,dyn),1.0,1.0e-4,"straight flow keeps its geostrophic speed");
	dyn.coriolis=false;
	check(gradientWindFactor(1.0e-9,preset,dyn)==1.0,"with Coriolis off there is no adjustment");
	}
	
	/* Divergence of the wind as plotted: */
	{
	Preset preset=Preset::upperAir();
	Dynamics dyn;
	Fields fields;
	Grid divergence;
	const double tight1=75.0e3,tight2=150.0e3;
	calcFields(makeGrid("low:0,0,6,30"),preset,cellSize,tight1,tight2,fields);
	double zeta=calcVorticity(fields.laplacian(80,60),preset,dyn);
	
	/* Geostrophic wind on an f-plane does not diverge: */
	calcDivergence(fields,preset,dyn,divergence);
	check(std::fabs(divergence(90,60))<1.0e-3*zeta&&std::fabs(divergence(80,66))<1.0e-3*zeta,"geostrophic wind has no divergence");
	
	/* Nor does gradient wind circling a round low at constant speed: */
	dyn.gradient=true;
	calcDivergence(fields,preset,dyn,divergence);
	check(std::fabs(divergence(90,60))<0.02*zeta,"gradient wind circling a round low has no divergence");
	dyn.gradient=false;
	
	/* Friction aloft changes nothing; where it is felt, air converges into the low at the rate the formula gives: */
	dyn.friction=true;
	calcDivergence(fields,preset,dyn,divergence);
	check(std::fabs(divergence(90,60))<1.0e-3*zeta,"friction switched on aloft still gives no divergence");
	preset.frictionFelt=true;
	calcDivergence(fields,preset,dyn,divergence);
	checkClose(-divergence(90,60),calcConvergence(fields.laplacian(90,60),preset,dyn),0.02,"with friction felt, convergence into the low matches r c lap/(f^2+r^2)");
	
	/* A trough in a westerly current: gradient wind is slowest on the trough axis, so air piles up west of it and spreads out east of it: */
	preset=Preset::upperAir();
	dyn=Dynamics();
	dyn.gradient=true;
	calcFields(makeGrid("tilt:0,-0.08;gauss:0,12,-4,10"),preset,cellSize,sigma1,sigma2,fields);
	calcDivergence(fields,preset,dyn,divergence);
	int row=60; // South of the low's center, where the current bends around it
	Wind axis=calcWind(fields.gradX(80,row),fields.gradY(80,row),fields.curvature(80,row),preset,dyn);
	check(axis.u>0.0,"the current is westerly on the trough axis");
	std::printf("        trough: divergence 300 km west %.2f, east %.2f (1e-5/s)\n",double(divergence(64,row))*1.0e5,double(divergence(96,row))*1.0e5);
	check(divergence(64,row)<0.0,"gradient wind converges upstream of a trough");
	check(divergence(96,row)>0.0,"and diverges downstream of it");
	dyn.gradient=false;
	calcDivergence(fields,preset,dyn,divergence);
	check(std::fabs(divergence(96,row))<1.0e-7,"the same trough has no divergence in geostrophic balance");
	}
	
	/* Temperature advection on a fixed temperature field that falls toward the north: */
	{
	Preset preset=Preset::lowerAir();
	check(!preset.frictionApplies()&&preset.level==850.0&&preset.value(0.0)==1500.0,"the 850 hPa preset has no friction and puts level sand at 1500 m");
	Dynamics dyn;
	Fields fields;
	Grid temperature(gridW,gridH),advection;
	const double gradient=8.0e-6; // 8 degrees per 1000 km
	for(int y=0;y<gridH;++y)
		for(int x=0;x<gridW;++x)
			temperature(x,y)=float(-gradient*(double(y)+0.5-double(gridH)*0.5)*cellSize);
	
	/* Straight westerly flow runs along the isotherms and advects nothing: */
	calcFields(makeGrid("tilt:0,-0.08"),preset,cellSize,sigma1,sigma2,fields);
	calcTemperatureAdvection(fields,preset,dyn,temperature,advection);
	Wind west=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	check(west.u>0.0&&std::fabs(advection(80,60))<1.0e-3*west.u*gradient,"westerly flow along the isotherms gives no advection");
	
	/* A southerly wind brings warmer air at the rate speed times gradient: */
	calcFields(makeGrid("tilt:0.08,0"),preset,cellSize,sigma1,sigma2,fields);
	calcTemperatureAdvection(fields,preset,dyn,temperature,advection);
	Wind south=calcWind(fields.gradX(80,60),fields.gradY(80,60),preset,dyn);
	check(south.v>0.0,"higher heights to the east give a southerly wind");
	checkClose(advection(80,60),south.v*gradient,0.01,"a southerly wind warms at speed times the temperature gradient");
	std::printf("        %.0f kt from the south across 8 degrees per 1000 km: %.1f degrees per day\n",south.speed()*msToKnots,double(advection(80,60))*86400.0);
	
	/* A trough: cold advection behind it, warm advection ahead of it: */
	calcFields(makeGrid("tilt:0,-0.08;gauss:0,12,-4,10"),preset,cellSize,sigma1,sigma2,fields);
	calcTemperatureAdvection(fields,preset,dyn,temperature,advection);
	check(advection(64,60)<0.0,"air behind a trough comes from the north and cools");
	check(advection(96,60)>0.0,"air ahead of a trough comes from the south and warms");
	
	/* Friction switched on changes nothing at 850 hPa: */
	Grid withFriction;
	dyn.friction=true;
	calcTemperatureAdvection(fields,preset,dyn,temperature,withFriction);
	check(withFriction(96,60)==advection(96,60),"the friction switch has no effect at 850 hPa");
	
	/* Vorticity advection: the trough's cyclonic vorticity is carried downstream, so it is arriving east of the axis and leaving to the west: */
	dyn.friction=false;
	Grid vorticityAdvection;
	calcVorticityAdvection(fields,preset,dyn,vorticityAdvection);
	check(vorticityAdvection(100,68)>0.0,"cyclonic vorticity is arriving downstream of a trough");
	check(vorticityAdvection(60,68)<0.0,"and leaving upstream of it");
	std::printf("        strongest vorticity advection near the trough: %.1f x1e-9/s^2\n",double(vorticityAdvection(100,68))*1.0e9);
	calcFields(makeGrid("tilt:0,-0.08"),preset,cellSize,sigma1,sigma2,fields);
	calcVorticityAdvection(fields,preset,dyn,vorticityAdvection);
	check(std::fabs(vorticityAdvection(80,60))<1.0e-12,"straight flow has no vorticity to advect");
	dyn.coriolis=false;
	calcFields(makeGrid("tilt:0,-0.08;gauss:0,12,-4,10"),preset,cellSize,sigma1,sigma2,fields);
	calcVorticityAdvection(fields,preset,dyn,vorticityAdvection);
	check(vorticityAdvection(100,68)==0.0f,"with Coriolis off there is no vorticity advection");
	}
	
	/* Wind barbs: */
	{
	Barb b=calcBarb(65.0);
	check(!b.calm&&b.flags==1&&b.full==1&&b.half==1,"65 kt is one flag, one full barb, one half barb");
	b=calcBarb(2.0);
	check(b.calm,"2 kt is calm");
	b=calcBarb(3.0);
	check(!b.calm&&b.flags==0&&b.full==0&&b.half==1,"3 kt rounds to a half barb");
	b=calcBarb(47.4);
	check(b.flags==0&&b.full==4&&b.half==1,"47.4 kt rounds to 45 kt");
	b=calcBarb(350.0);
	check(b.flags==4&&b.full==0&&b.half==0,"speeds are capped at 200 kt");
	check(barbStep(22.4,-1)==4,"22.4 kt starts at the 20 kt step");
	check(barbStep(23.0,4)==4,"hysteresis holds 20 kt at 23 kt");
	check(barbStep(24.0,4)==5,"24 kt moves on to 25 kt");
	check(barbStep(22.0,5)==5,"hysteresis holds 25 kt at 22 kt");
	}
	
	std::printf("%d checks, %d failed\n",numChecked,numFailed);
	return numFailed==0?0:1;
	}
