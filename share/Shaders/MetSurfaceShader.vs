/***********************************************************************
MetSurfaceShader - Shader to render the sand surface in meteorology
mode. The vertex shader lifts the template mesh to the sand surface, as
the stock surface shaders do, and passes on each vertex's position in
the box.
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

#extension GL_ARB_texture_rectangle : enable

uniform sampler2DRect depthSampler; // Sampler for the depth image-space elevation texture
uniform mat4 projectionModelviewDepthProjection; // Transformation from depth image space to clip space
uniform mat4 boxDepthProjection; // Transformation from depth image space to box space, scaled so the box covers [0,1]^2

varying vec2 boxCoord; // Position in the box: (0,0) is the south-west corner, (1,1) the north-east corner

void main()
	{
	/* Get the vertex' depth image-space z coordinate from the texture: */
	vec4 vertexDic=gl_Vertex;
	vertexDic.z=texture2DRect(depthSampler,vertexDic.xy).r;
	
	/* Find the vertex' position in the box: */
	vec4 box=boxDepthProjection*vertexDic;
	boxCoord=box.xy/box.w;
	
	/* Transform the vertex directly from depth image space to clip space: */
	gl_Position=projectionModelviewDepthProjection*vertexDic;
	}
