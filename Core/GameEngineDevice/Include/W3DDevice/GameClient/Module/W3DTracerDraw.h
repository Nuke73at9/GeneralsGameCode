/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: W3DTracerDraw.h //////////////////////////////////////////////////////////////////////////
// Author:
// Desc:
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "Common/DrawModule.h"
#include "WW3D2/line3d.h"

class SegmentedLineClass;
class TextureClass;
class RenderObjClass;

//-------------------------------------------------------------------------------------------------
/** W3D tracer draw */
//-------------------------------------------------------------------------------------------------
class W3DTracerDraw : public DrawModule, public TracerDrawInterface
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( W3DTracerDraw, "W3DTracerDraw" )
	MAKE_STANDARD_MODULE_MACRO( W3DTracerDraw )

public:

	W3DTracerDraw( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual void doDrawModule(const Matrix3D* transformMtx) override;
	virtual void setShadowsEnabled(Bool enable) override { }
	virtual void releaseShadows() override {};	///< we don't care about preserving temporary shadows.
	virtual void allocateShadows() override {};	///< we don't care about preserving temporary shadows.
	virtual void setFullyObscuredByShroud(Bool fullyObscured) override { }
	virtual void reactToTransformChange(const Matrix3D* oldMtx, const Coord3D* oldPos, Real oldAngle) override;
	virtual void reactToGeometryChange() override { }

	virtual void setTracerParms(Real speed, Real length, Real width, const RGBColor& color, Real initialOpacity) override;
	virtual void setTracerHit(const FXList* hitFX, Real distance) override;	///< Tiberium Project
	virtual void setTracerLook(const AsciiString& texture, const RGBColor& headColor, Real headOpacity,
		const RGBColor& tailColor, Real tailOpacity, Bool fade) override;	///< Tiberium Project

	virtual TracerDrawInterface* getTracerDrawInterface() override { return this; }
	virtual const TracerDrawInterface* getTracerDrawInterface() const override { return this; }

protected:

	Line3DClass *m_theTracer;			///< the tracer render object in the W3D scene
	Real m_length;								///< length of tracer
	Real m_width;									///< width of tracer
	RGBColor m_color;							///< color of tracer
	Real m_speedInDistPerFrame;		///< speed of tracer (in dist/frame)
	Real m_opacity;								///< opacity of the tracer
	// Tiberium Project @feature the effect where the tracer lands (not saved: a tracer lives a moment)
	const FXList *m_hitFX;				///< played once its head has flown m_hitDistance
	Real m_hitDistance;
	Real m_flown;									///< how far it has flown
	// Tiberium Project @feature a textured tracer (C&C4's), drawn in place of the line
	SegmentedLineClass *m_texturedTracer;	///< its render object in the W3D scene
	TextureClass *m_texture;			///< its texture, the head at the right
	RGBColor m_tailColor;					///< the tail's colour (the head's is m_color)
	Real m_headOpacity;						///< the head's and the tail's opacity
	Real m_tailOpacity;
	Bool m_fade;									///< it fades out over its flight

	RenderObjClass *getTracerObject() const;	///< the render object drawn: the textured one, else the line
	void setTexturedColors();			///< the textured tracer's colours, head and tail, at its opacity now

};
