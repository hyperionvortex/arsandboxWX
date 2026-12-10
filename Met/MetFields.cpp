/***********************************************************************
MetFields - Meteorological fields computed on the CPU from a grid of
sand surface heights.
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

#include "MetFields.h"

#include <algorithm>

namespace Met {

float Grid::sample(double x,double y) const
	{
	x=x<0.0?0.0:(x>double(width-1)?double(width-1):x);
	y=y<0.0?0.0:(y>double(height-1)?double(height-1):y);
	int x0=int(x),y0=int(y);
	int x1=x0+1<width?x0+1:x0;
	int y1=y0+1<height?y0+1:y0;
	float fx=float(x-double(x0)),fy=float(y-double(y0));
	float bottom=(*this)(x0,y0)*(1.0f-fx)+(*this)(x1,y0)*fx;
	float top=(*this)(x0,y1)*(1.0f-fx)+(*this)(x1,y1)*fx;
	return bottom*(1.0f-fy)+top*fy;
	}

double Dynamics::r(bool frictionApplies) const
	{
	if(!coriolis)
		{
		/*******************************************************************
		With Coriolis off nothing turns the wind, so it blows straight toward
		lower values. Coriolis changes the wind's direction, not its speed,
		so the speed is kept at what it is with Coriolis on at this latitude:
		the coefficient that does that is the Coriolis parameter itself. (In
		reality the air would keep accelerating; the sandbox shows the
		direction, not that.)
		*******************************************************************/
		double fLatitude=std::fabs(2.0*earthOmega*std::sin(latitude*pi/180.0));
		return fLatitude>minRate?fLatitude:minRate;
		}
	
	double fAbs=std::fabs(f());
	double result=0.0;
	if(friction&&frictionApplies)
		{
		double angle=frictionAngle<0.0?0.0:(frictionAngle>89.0?89.0:frictionAngle);
		result=fAbs*std::tan(angle*pi/180.0);
		}
	
	/* Keep f^2+r^2 above the lower bound, so there is always a balance: */
	if(fAbs*fAbs+result*result<minRate*minRate)
		result=std::sqrt(minRate*minRate-fAbs*fAbs);
	return result;
	}

namespace {

inline int mirror(int i,int n) // Reflects an index into [0,n) about the grid edges
	{
	if(n==1)
		return 0;
	int period=2*n;
	i%=period;
	if(i<0)
		i+=period;
	return i<n?i:period-1-i;
	}

}

void gaussianSmooth(const Grid& source,double sigmaCells,Grid& result)
	{
	if(sigmaCells<=0.01)
		{
		result=source;
		return;
		}
	
	/* Build the kernel out to three standard deviations: */
	int radius=int(std::ceil(sigmaCells*3.0));
	std::vector<float> kernel(size_t(2*radius+1));
	double sum=0.0;
	for(int i=-radius;i<=radius;++i)
		{
		double w=std::exp(-0.5*double(i)*double(i)/(sigmaCells*sigmaCells));
		kernel[size_t(i+radius)]=float(w);
		sum+=w;
		}
	for(size_t i=0;i<kernel.size();++i)
		kernel[i]=float(double(kernel[i])/sum);
	
	int w=source.width,h=source.height;
	Grid temp(w,h);
	
	/* Smooth along x: */
	std::vector<float> line(size_t(std::max(w,h)+2*radius));
	for(int y=0;y<h;++y)
		{
		for(int x=-radius;x<w+radius;++x)
			line[size_t(x+radius)]=source(mirror(x,w),y);
		for(int x=0;x<w;++x)
			{
			float acc=0.0f;
			const float* lPtr=&line[size_t(x)];
			for(int k=0;k<=2*radius;++k)
				acc+=lPtr[k]*kernel[size_t(k)];
			temp(x,y)=acc;
			}
		}
	
	/* Smooth along y: */
	result.resize(w,h);
	for(int x=0;x<w;++x)
		{
		for(int y=-radius;y<h+radius;++y)
			line[size_t(y+radius)]=temp(x,mirror(y,h));
		for(int y=0;y<h;++y)
			{
			float acc=0.0f;
			const float* lPtr=&line[size_t(y)];
			for(int k=0;k<=2*radius;++k)
				acc+=lPtr[k]*kernel[size_t(k)];
			result(x,y)=acc;
			}
		}
	}

namespace {

void calcCurvature(const Grid& smooth,float scale,Grid& curvature)
	{
	/*********************************************************************
	The second derivative of the field along its own contour:
	(Fxx Fy^2 - 2 Fxy Fx Fy + Fyy Fx^2)/(Fx^2+Fy^2). It equals the
	contour's curvature times the gradient's magnitude, is positive around
	a low and negative around a high, and stays finite where the gradient
	vanishes. Differences are taken in grid cells on sand heights; the
	scale converts to field units per m^2.
	*********************************************************************/
	
	int w=smooth.width,h=smooth.height;
	curvature.resize(w,h);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			int xm=mirror(x-1,w),xp=mirror(x+1,w),ym=mirror(y-1,h),yp=mirror(y+1,h);
			float c=smooth(x,y);
			float fx=(smooth(xp,y)-smooth(xm,y))*0.5f;
			float fy=(smooth(x,yp)-smooth(x,ym))*0.5f;
			float fxx=smooth(xp,y)-2.0f*c+smooth(xm,y);
			float fyy=smooth(x,yp)-2.0f*c+smooth(x,ym);
			float fxy=(smooth(xp,yp)-smooth(xm,yp)-smooth(xp,ym)+smooth(xm,ym))*0.25f;
			float g2=fx*fx+fy*fy;
			
			/* Where the field is flat there is no contour direction; half the Laplacian is the value a round low or high approaches at its center: */
			curvature(x,y)=(g2>1.0e-12f?(fxx*fy*fy-2.0f*fxy*fx*fy+fyy*fx*fx)/g2:(fxx+fyy)*0.5f)*scale;
			}
	}

}

void calcFields(const Grid& heightCm,const Preset& preset,double cellSize,double sigma1,double sigma2,Fields& fields)
	{
	int w=heightCm.width,h=heightCm.height;
	fields.cellSize=cellSize;
	
	/* The second smoothing width is never smaller than the first: */
	if(sigma2<sigma1)
		sigma2=sigma1;
	
	/* Smooth the sand heights at the first width and convert to field units: */
	Grid smooth1;
	gaussianSmooth(heightCm,sigma1/cellSize,smooth1);
	fields.value.resize(w,h);
	for(size_t i=0;i<smooth1.values.size();++i)
		fields.value.values[i]=float(preset.value(double(smooth1.values[i])));
	
	/* Calculate the gradient by centered differences, one-sided at the edges. Differences are taken on sand heights to keep float precision: */
	fields.gradX.resize(w,h);
	fields.gradY.resize(w,h);
	float gradScale=float(preset.scalePerCm/cellSize);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			int xm=x>0?x-1:x,xp=x<w-1?x+1:x;
			int ym=y>0?y-1:y,yp=y<h-1?y+1:y;
			fields.gradX(x,y)=(smooth1(xp,y)-smooth1(xm,y))*gradScale/float(xp-xm>0?xp-xm:1);
			fields.gradY(x,y)=(smooth1(x,yp)-smooth1(x,ym))*gradScale/float(yp-ym>0?yp-ym:1);
			}
	
	/* Smooth at the second width by smoothing the first result further (variances add), then take the five-point Laplacian with mirrored edges: */
	Grid smooth2;
	gaussianSmooth(smooth1,std::sqrt(sigma2*sigma2-sigma1*sigma1)/cellSize,smooth2);
	
	/* The curvature term at both widths, and the gradient at the second: */
	calcCurvature(smooth1,float(preset.scalePerCm/(cellSize*cellSize)),fields.curvature);
	calcCurvature(smooth2,float(preset.scalePerCm/(cellSize*cellSize)),fields.curvature2);
	fields.gradX2.resize(w,h);
	fields.gradY2.resize(w,h);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			int xm=x>0?x-1:x,xp=x<w-1?x+1:x;
			int ym=y>0?y-1:y,yp=y<h-1?y+1:y;
			fields.gradX2(x,y)=(smooth2(xp,y)-smooth2(xm,y))*gradScale/float(xp-xm>0?xp-xm:1);
			fields.gradY2(x,y)=(smooth2(x,yp)-smooth2(x,ym))*gradScale/float(yp-ym>0?yp-ym:1);
			}
	fields.laplacian.resize(w,h);
	float lapScale=float(preset.scalePerCm/(cellSize*cellSize));
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			float c=smooth2(x,y);
			float sum=smooth2(mirror(x-1,w),y)+smooth2(mirror(x+1,w),y)+smooth2(x,mirror(y-1,h))+smooth2(x,mirror(y+1,h));
			fields.laplacian(x,y)=(sum-4.0f*c)*lapScale;
			}
	}

Wind calcWind(double gradX,double gradY,const Preset& preset,const Dynamics& dynamics)
	{
	/* Pressure gradient force per unit mass: */
	double c=preset.forceFactor();
	double gx=-c*gradX;
	double gy=-c*gradY;
	
	/* Steady balance 0 = G - f k x V - r V, solved for V = (r G - f k x G)/(f^2+r^2), where k x G = (-Gy, Gx): */
	double f=dynamics.f();
	double r=dynamics.r(preset.frictionApplies());
	double denominator=f*f+r*r;
	Wind result;
	result.u=(r*gx+f*gy)/denominator;
	result.v=(r*gy-f*gx)/denominator;
	return result;
	}

bool gradientBalanceExists(double curvature,const Preset& preset,const Dynamics& dynamics)
	{
	/* Around a high, gradient balance needs 4 c T/f^2 >= -1: a high cannot be curved more tightly than that for its pressure gradient. Geostrophic balance always exists: */
	if(!dynamics.gradient)
		return true;
	double f=dynamics.f();
	if(f==0.0)
		return true;
	return 4.0*preset.forceFactor()*curvature/(f*f)>=-1.0;
	}

double gradientWindFactor(double curvature,const Preset& preset,const Dynamics& dynamics)
	{
	/*********************************************************************
	Gradient wind balance along a contour of curvature K, cyclonic
	positive: K V^2 + |f| V = |f| Vg. With Vg = c |grad F|/|f| and the
	curvature term T = K |grad F|, the solution that tends to Vg for
	straight flow is V/Vg = 2/(1 + sqrt(1 + x)), with x = 4 c T/f^2.
	Around a low x is positive and the wind is subgeostrophic. Around a
	high x is negative and the wind is supergeostrophic, up to twice
	geostrophic at x = -1. Past that there is no balanced wind at all:
	the factor is 0 there, and the display marks the area instead of
	drawing a wind.
	*********************************************************************/
	
	if(!dynamics.gradient)
		return 1.0;
	double f=dynamics.f();
	if(f==0.0)
		return 1.0; // Without Coriolis there is no geostrophic wind to adjust
	double argument=1.0+4.0*preset.forceFactor()*curvature/(f*f);
	if(argument<0.0)
		return 0.0;
	return 2.0/(1.0+std::sqrt(argument));
	}

Wind calcWind(double gradX,double gradY,double curvature,const Preset& preset,const Dynamics& dynamics)
	{
	Wind result=calcWind(gradX,gradY,preset,dynamics);
	double factor=gradientWindFactor(curvature,preset,dynamics);
	result.u*=factor;
	result.v*=factor;
	return result;
	}

void calcTemperatureAdvection(const Fields& fields,const Preset& preset,const Dynamics& dynamics,const Grid& temperature,Grid& advection)
	{
	calcAdvection(fields,preset,dynamics,temperature,advection);
	}

void calcVorticityAdvection(const Fields& fields,const Preset& preset,const Dynamics& dynamics,Grid& advection)
	{
	/* Relative vorticity on the grid, from the more strongly smoothed field: */
	Grid vorticity(fields.laplacian.width,fields.laplacian.height);
	for(size_t i=0;i<vorticity.values.size();++i)
		vorticity.values[i]=float(calcVorticity(fields.laplacian.values[i],preset,dynamics));
	calcAdvection(fields,preset,dynamics,vorticity,advection);
	}

void calcAdvection(const Fields& fields,const Preset& preset,const Dynamics& dynamics,const Grid& temperature,Grid& advection)
	{
	int w=fields.gradX.width,h=fields.gradX.height;
	advection.resize(w,h);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			/* The quantity's gradient by centered differences, one-sided at the edges: */
			int xm=x>0?x-1:x,xp=x<w-1?x+1:x;
			int ym=y>0?y-1:y,yp=y<h-1?y+1:y;
			double tx=(double(temperature(xp,y))-double(temperature(xm,y)))/(double(xp-xm>0?xp-xm:1)*fields.cellSize);
			double ty=(double(temperature(x,yp))-double(temperature(x,ym)))/(double(yp-ym>0?yp-ym:1)*fields.cellSize);
			
			/* The wind the barbs show, from the field smoothed at the first width: */
			Wind wind=calcWind(fields.gradX(x,y),fields.gradY(x,y),fields.curvature(x,y),preset,dynamics);
			advection(x,y)=float(-(wind.u*tx+wind.v*ty));
			}
	}

void calcDivergence(const Fields& fields,const Preset& preset,const Dynamics& dynamics,Grid& divergence)
	{
	/* The wind on the grid, from the more strongly smoothed field: */
	int w=fields.gradX2.width,h=fields.gradX2.height;
	Grid u(w,h),v(w,h);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			Wind wind=calcWind(fields.gradX2(x,y),fields.gradY2(x,y),fields.curvature2(x,y),preset,dynamics);
			u(x,y)=float(wind.u);
			v(x,y)=float(wind.v);
			}
	
	/* Its divergence by centered differences, one-sided at the edges: */
	divergence.resize(w,h);
	for(int y=0;y<h;++y)
		for(int x=0;x<w;++x)
			{
			int xm=x>0?x-1:x,xp=x<w-1?x+1:x;
			int ym=y>0?y-1:y,yp=y<h-1?y+1:y;
			divergence(x,y)=float((double(u(xp,y))-double(u(xm,y)))/(double(xp-xm>0?xp-xm:1)*fields.cellSize)+(double(v(x,yp))-double(v(x,ym)))/(double(yp-ym>0?yp-ym:1)*fields.cellSize));
			}
	
	/* Where there is no balanced wind there is no divergence to show, and next to such an area the wind's rise toward its limit makes the differences meaningless: */
	if(dynamics.gradient)
		{
		const int margin=3;
		Grid mask(w,h,0.0f);
		for(int y=0;y<h;++y)
			for(int x=0;x<w;++x)
				if(!gradientBalanceExists(fields.curvature2(x,y),preset,dynamics))
					for(int dy=-margin;dy<=margin;++dy)
						for(int dx=-margin;dx<=margin;++dx)
							if(x+dx>=0&&x+dx<w&&y+dy>=0&&y+dy<h)
								mask(x+dx,y+dy)=1.0f;
		for(size_t i=0;i<mask.values.size();++i)
			if(mask.values[i]!=0.0f)
				divergence.values[i]=0.0f;
		}
	}

double calcVorticity(double laplacian,const Preset& preset,const Dynamics& dynamics)
	{
	double f=dynamics.f();
	double r=dynamics.r(preset.frictionApplies());
	return f*preset.forceFactor()*laplacian/(f*f+r*r);
	}

double calcConvergence(double laplacian,const Preset& preset,const Dynamics& dynamics)
	{
	/* Divergence is -r*c*laplacian/(f^2+r^2); convergence is its negative: */
	double f=dynamics.f();
	double r=dynamics.r(preset.frictionApplies());
	return r*preset.forceFactor()*laplacian/(f*f+r*r);
	}

Barb calcBarb(double speedKnots,double maxKnots)
	{
	if(speedKnots>maxKnots)
		speedKnots=maxKnots;
	int steps=int(std::floor(speedKnots/5.0+0.5)); // Number of 5 kt steps, rounded to nearest
	Barb result;
	result.calm=steps==0;
	result.flags=steps/10;
	steps-=result.flags*10;
	result.full=steps/2;
	result.half=steps-result.full*2;
	return result;
	}

int barbStep(double speedKnots,int previousStep)
	{
	/* Stay on the previous step until the speed is more than 3.5 kt away from it, 1 kt past the rounding boundary: */
	if(previousStep>=0&&std::fabs(speedKnots-double(previousStep)*5.0)<=3.5)
		return previousStep;
	int step=int(std::floor(speedKnots/5.0+0.5));
	return step<0?0:step;
	}

void findExtrema(const Grid& value,int radius,int border,float minProminence,std::vector<Extremum>& extrema)
	{
	extrema.clear();
	int w=value.width,h=value.height;
	for(int y=border;y<h-border;++y)
		for(int x=border;x<w-border;++x)
			{
			float c=value(x,y);
			bool isMax=true,isMin=true;
			for(int dy=-radius;dy<=radius&&(isMax||isMin);++dy)
				for(int dx=-radius;dx<=radius;++dx)
					{
					if(dx==0&&dy==0)
						continue;
					float n=value.clamped(x+dx,y+dy);
					
					/* Break ties toward the first cell in scan order, so a flat-topped feature gets one marker: */
					bool earlier=dy<0||(dy==0&&dx<0);
					if(n>c||(n==c&&earlier))
						isMax=false;
					if(n<c||(n==c&&earlier))
						isMin=false;
					if(!isMax&&!isMin)
						break;
					}
			if(!isMax&&!isMin)
				continue;
			
			/* Compare against the mean on the perimeter of the search window: */
			double sum=0.0;
			int count=0;
			for(int d=-radius;d<=radius;++d)
				{
				sum+=double(value.clamped(x+d,y-radius))+double(value.clamped(x+d,y+radius));
				count+=2;
				}
			for(int d=-radius+1;d<radius;++d)
				{
				sum+=double(value.clamped(x-radius,y+d))+double(value.clamped(x+radius,y+d));
				count+=2;
				}
			float prominence=c-float(sum/double(count));
			if((isMax&&prominence>=minProminence)||(isMin&&-prominence>=minProminence))
				{
				Extremum e;
				e.high=isMax;
				e.x=x;
				e.y=y;
				e.value=c;
				extrema.push_back(e);
				}
			}
	}

}
