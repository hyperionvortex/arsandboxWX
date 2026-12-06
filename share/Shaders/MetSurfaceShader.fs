/***********************************************************************
MetSurfaceShader - Shader to render the sand surface in meteorology
mode: color fill, a vorticity or convergence overlay, and contour lines,
all read from small textures computed on the CPU.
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

uniform sampler2D fieldSampler; // Red: field value minus the base-plane value, in field units; green: the quantity the overlay shades; blue: the challenge target's field, like red; alpha: wind speed in kt
uniform sampler2D fillMapSampler; // Color map for the fill, as a 2-row texture: row 0 is the current map, row 1 the map being faded in
uniform sampler2D overlayMapSampler; // Diverging color maps for the overlay, one per row of a 4-row texture
uniform vec2 fieldSize; // Size of the field texture in texels
uniform vec4 fillParams; // Fill value at color map start, 1/(value range), fill opacity, cross-fade between the two color maps
uniform vec4 overlayParams; // Factor from the green channel to overlay value, 1/(overlay value at the ends of the color map), overlay opacity, width of the masked border band in box coordinates
uniform vec4 contourParams; // 1/(contour interval), contour opacity, line half-width in pixels, base contour half-width in pixels
uniform vec4 baseColor; // Surface color where there is no fill; alpha is the overall brightness, used to fade in from black
uniform vec4 targetParams; // Opacity of the challenge target's contours, line half-width in pixels, dash period in pixels, 1 if the overlay gets a dashed zero line
uniform float fillSource; // What the color fill shows: 0 the field, 1 wind speed
uniform float overlayMapRow; // Which row of the overlay color map texture the current overlay uses
uniform float linearOutput; // 1 if the frame buffer converts linear colors to sRGB on output, as Vrui's non-linear windows do; 0 otherwise

varying vec2 boxCoord;

/* Cubic B-spline weights; the field is small, so bicubic filtering keeps contour lines smooth when it is stretched to projector resolution: */

vec4 cubicWeights(float t)
	{
	float t2=t*t;
	float t3=t2*t;
	return vec4(1.0-3.0*t+3.0*t2-t3,4.0-6.0*t2+3.0*t3,1.0+3.0*t+3.0*t2-3.0*t3,t3)/6.0;
	}

vec4 sampleField(vec2 coord)
	{
	vec2 texel=coord*fieldSize-vec2(0.5);
	vec2 base=floor(texel);
	vec2 frac=texel-base;
	vec4 wx=cubicWeights(frac.x);
	vec4 wy=cubicWeights(frac.y);
	
	/* Fold the 16 taps into 4 bilinear lookups: */
	vec2 w0=vec2(wx.x+wx.y,wy.x+wy.y);
	vec2 w1=vec2(wx.z+wx.w,wy.z+wy.w);
	vec2 o0=(base-vec2(0.5)+vec2(wx.y,wy.y)/w0)/fieldSize;
	vec2 o1=(base+vec2(1.5)+vec2(wx.w,wy.w)/w1)/fieldSize;
	return (texture2D(fieldSampler,vec2(o0.x,o0.y))*w0.x+texture2D(fieldSampler,vec2(o1.x,o0.y))*w1.x)*w0.y
	      +(texture2D(fieldSampler,vec2(o0.x,o1.y))*w0.x+texture2D(fieldSampler,vec2(o1.x,o1.y))*w1.x)*w1.y;
	}

float lineCoverage(float level,float halfWidth) // Coverage of an antialiased iso-line at integer values of level
	{
	/* Where the field is exactly flat there is no line to draw; without this, level sand sitting on a contour value would be painted solid: */
	float slope=fwidth(level);
	if(slope<1.0e-5)
		return 0.0;
	float dist=abs(level-floor(level+0.5))/slope;
	return 1.0-smoothstep(halfWidth-0.5,halfWidth+0.5,dist);
	}

void main()
	{
	/* Anything outside the box stays dark: */
	if(boxCoord.x<0.0||boxCoord.x>1.0||boxCoord.y<0.0||boxCoord.y>1.0)
		{
		gl_FragColor=vec4(0.0,0.0,0.0,1.0);
		return;
		}
	
	vec4 field=sampleField(boxCoord);
	vec3 color=baseColor.rgb;
	
	/* Color fill, tied to fixed physical values: */
	if(fillParams.z>0.0)
		{
		float t=clamp(((fillSource>0.5?max(field.w,0.0):field.x)-fillParams.x)*fillParams.y,0.0,1.0);
		vec3 fill=mix(texture2D(fillMapSampler,vec2(t,0.25)).rgb,texture2D(fillMapSampler,vec2(t,0.75)).rgb,fillParams.w);
		color=mix(color,fill,fillParams.z);
		}
	
	/* Vorticity or convergence overlay, masked along the box walls: */
	if(overlayParams.z>0.0)
		{
		float edge=min(min(boxCoord.x,1.0-boxCoord.x),min(boxCoord.y,1.0-boxCoord.y));
		if(edge>=overlayParams.w)
			{
			float value=field.y*overlayParams.x*overlayParams.y; // -1 to 1 across the color map
			vec3 overlay=texture2D(overlayMapSampler,vec2(clamp(0.5+0.5*value,0.0,1.0),(overlayMapRow+0.5)*0.25)).rgb;
			color=mix(color,overlay,overlayParams.z);
			
			/* Never color alone: draw the zero line, dashed so it cannot be mistaken for a contour: */
			float valueSlope=fwidth(value);
			float zero=valueSlope<1.0e-5?0.0:1.0-smoothstep(0.5,1.5,abs(value)/valueSlope);
			float dash=step(0.5,fract((gl_FragCoord.x+gl_FragCoord.y)/12.0));
			color=mix(color,vec3(0.0),zero*dash*overlayParams.z*targetParams.w);
			}
		else
			color=mix(color,vec3(0.25),overlayParams.z);
		}
	
	/* Where gradient wind has no balance (a high curved too tightly), hatch the sand instead of showing a wind: */
	if(field.w<-1.0)
		{
		float stripe=step(0.5,fract((gl_FragCoord.x-gl_FragCoord.y)/14.0));
		color=mix(color,vec3(0.35),0.2+0.35*stripe);
		}
	
	/* Contour lines; the contour at the base-plane value is drawn thicker: */
	if(contourParams.y>0.0)
		{
		float level=field.x*contourParams.x;
		float halfWidth=abs(level)<0.5?contourParams.w:contourParams.z;
		color=mix(color,vec3(0.0),lineCoverage(level,halfWidth)*contourParams.y);
		}
	
	/* The challenge target's contours: dashed, with a light casing so they stand apart from the sand's own solid lines on any fill: */
	if(targetParams.x>0.0)
		{
		float level=field.z*contourParams.x;
		
		/* Dash along whichever screen axis the line runs closer to, so lines of every direction are dashed: */
		vec2 across=vec2(dFdx(level),dFdy(level));
		float along=abs(across.x)>abs(across.y)?gl_FragCoord.y:gl_FragCoord.x;
		float dash=step(0.45,fract(along/targetParams.z));
		float targetHalfWidth=abs(level)<0.5?targetParams.y*2.0:targetParams.y; // The line at the level-sand value is thicker, as on the printed map
		color=mix(color,vec3(1.0),lineCoverage(level,targetHalfWidth+1.5)*dash*targetParams.x);
		color=mix(color,vec3(0.0),lineCoverage(level,targetHalfWidth)*dash*targetParams.x);
		}
	
	/* Color maps are stored as sRGB values; convert if the frame buffer expects linear ones, so colors match the printed maps: */
	if(linearOutput>0.5)
		color=mix(color/12.92,pow((color+vec3(0.055))/1.055,vec3(2.4)),step(vec3(0.04045),color));
	
	gl_FragColor=vec4(color*baseColor.a,1.0);
	}
