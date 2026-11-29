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

// FILE: W3DTracerDraw.cpp ////////////////////////////////////////////////////////////////////////
// Author: Colin Day, December 2001
// Desc:   Tracer drawing
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include <stdlib.h>

#include "Common/FramePacer.h"
#include "Common/Thing.h"
#include "Common/ThingTemplate.h"
#include "Common/TiberiumTest.h"	// Tiberium Project (the test)
#include "Common/Xfer.h"
#include "GameClient/Drawable.h"
#include "GameClient/FXList.h"
#include "GameClient/GameClient.h"
#include "GameLogic/GameLogic.h"
#include "W3DDevice/GameClient/W3DDisplay.h"
#include "W3DDevice/GameClient/Module/W3DTracerDraw.h"
#include "WW3D2/line3d.h"
#include "WW3D2/segline.h"	// Tiberium Project (the textured tracer)
#include "WW3D2/assetmgr.h"
#include "WW3D2/texture.h"
#include "W3DDevice/GameClient/W3DScene.h"


///////////////////////////////////////////////////////////////////////////////////////////////////
// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DTracerDraw::W3DTracerDraw( Thing *thing, const ModuleData* moduleData ) : DrawModule( thing, moduleData )
{

	// set opacity
	m_opacity = 1.0f;
	m_length = 20.0f;
	m_width = 0.5f;
	m_color.red = 0.9f;
	m_color.green = 0.8f;
	m_color.blue = 0.7f;
	m_speedInDistPerFrame = 1.0f;
	m_theTracer = nullptr;
	m_hitFX = nullptr;	// Tiberium Project
	m_hitDistance = 0.0f;
	m_flown = 0.0f;
	m_texturedTracer = nullptr;	// Tiberium Project
	m_texture = nullptr;
	m_tailColor = m_color;
	m_headOpacity = 1.0f;
	m_tailOpacity = 1.0f;
	m_fade = TRUE;

}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void W3DTracerDraw::setTracerParms(Real speed, Real length, Real width, const RGBColor& color, Real initialOpacity)
{
	m_speedInDistPerFrame = speed;
	m_length = length;
	m_width = width;
	m_color = color;
	m_opacity = initialOpacity;
	if (m_theTracer)
	{
		Vector3 start( 0.0f, 0.0f, 0.0f );
		Vector3 stop( m_length, 0.0f, 0.0f );
		m_theTracer->Reset(start, stop, m_width);
		m_theTracer->Re_Color(m_color.red, m_color.green, m_color.blue);
		m_theTracer->Set_Opacity( m_opacity );
		// these calls nuke the internal transform, so re-set it here
		m_theTracer->Set_Transform( *getDrawable()->getTransformMatrix() );
	}
	// Tiberium Project: the textured tracer's
	if (m_texturedTracer)
	{
		Vector3 points[2] = { Vector3( 0.0f, 0.0f, 0.0f ), Vector3( m_length, 0.0f, 0.0f ) };
		m_texturedTracer->Set_Points( 2, points );
		m_texturedTracer->Set_Width( m_width );
		setTexturedColors();
		m_texturedTracer->Set_Transform( *getDrawable()->getTransformMatrix() );
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature a textured tracer (C&C4's TracerModelDraw): its texture drawn lengthwise, the head at the
// texture's right, added to what is behind it, its colour going from the head's to the tail's
void W3DTracerDraw::setTracerLook(const AsciiString& texture, const RGBColor& headColor, Real headOpacity,
	const RGBColor& tailColor, Real tailOpacity, Bool fade)
{
	REF_PTR_RELEASE( m_texture );
	if (texture.isNotEmpty())
		m_texture = WW3DAssetManager::Get_Instance()->Get_Texture( texture.str() );
	m_color = headColor;
	m_tailColor = tailColor;
	m_headOpacity = headOpacity;
	m_tailOpacity = tailOpacity;
	m_fade = fade;
	if (m_texturedTracer)
	{
		m_texturedTracer->Set_Texture( m_texture );
		setTexturedColors();
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project: the render object drawn, the textured tracer, else the line
RenderObjClass *W3DTracerDraw::getTracerObject() const
{
	if (m_texturedTracer)
		return m_texturedTracer;
	return m_theTracer;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project: the textured tracer's colours at its opacity now; drawn added to what is behind it, the colour
// itself carries the opacity
void W3DTracerDraw::setTexturedColors()
{
	if (m_texturedTracer == nullptr)
		return;
	const Real opacity = m_opacity < 0.0f ? 0.0f : m_opacity;
	const Real tail = m_tailOpacity * opacity;
	const Real head = m_headOpacity * opacity;
	Vector4 colors[2] =
	{
		Vector4( m_tailColor.red * tail, m_tailColor.green * tail, m_tailColor.blue * tail, tail ),
		Vector4( m_color.red * head, m_color.green * head, m_color.blue * head, head )
	};
	m_texturedTracer->Set_Point_Colors( 2, colors );
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the effect where the tracer lands
void W3DTracerDraw::setTracerHit(const FXList* hitFX, Real distance)
{
	m_hitFX = hitFX;
	m_hitDistance = distance;
	m_flown = 0.0f;
}

W3DTracerDraw::~W3DTracerDraw()
{
	// remove tracer from the scene and delete
	if( m_theTracer )
	{
		W3DDisplay::m_3DScene->Remove_Render_Object( m_theTracer );
		REF_PTR_RELEASE( m_theTracer );
	}
	// Tiberium Project: the textured tracer, and its texture
	if( m_texturedTracer )
	{
		W3DDisplay::m_3DScene->Remove_Render_Object( m_texturedTracer );
		REF_PTR_RELEASE( m_texturedTracer );
	}
	REF_PTR_RELEASE( m_texture );
}

//-------------------------------------------------------------------------------------------------
void W3DTracerDraw::reactToTransformChange( const Matrix3D *oldMtx,
																							 const Coord3D *oldPos,
																							 Real oldAngle )
{
	if( getTracerObject() )
		getTracerObject()->Set_Transform( *getDrawable()->getTransformMatrix() );
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void W3DTracerDraw::doDrawModule(const Matrix3D* transformMtx)
{

	// Tiberium Project @feature a textured tracer (C&C4's): a line facing the camera, its texture drawn lengthwise
	if( m_texture != nullptr && m_texturedTracer == nullptr )
	{
		m_texturedTracer = NEW SegmentedLineClass;
		m_texturedTracer->Set_Texture( m_texture );
		m_texturedTracer->Set_Shader( ShaderClass::_PresetAdditiveShader );
		m_texturedTracer->Set_Width( m_width );
		m_texturedTracer->Set_Texture_V_Range( 0.0f, 1.0f );
		m_texturedTracer->Set_Swap_UV( true );
		Vector3 points[2] = { Vector3( 0.0f, 0.0f, 0.0f ), Vector3( m_length, 0.0f, 0.0f ) };
		m_texturedTracer->Set_Points( 2, points );
		setTexturedColors();
		W3DDisplay::m_3DScene->Add_Render_Object( m_texturedTracer );
		m_texturedTracer->Set_Transform( *transformMtx );
	}

	// create tracer
	if( m_theTracer == nullptr && m_texturedTracer == nullptr )
	{

		Vector3 start( 0.0f, 0.0f, 0.0f );
		Vector3 stop( m_length, 0.0f, 0.0f );

		// create tracer render object for us to manipulate
		// poolify
		m_theTracer = NEW Line3DClass( start,
																	 stop,
																	 m_width,  // width
																	 m_color.red,  // red
																	 m_color.green,  // green
																	 m_color.blue,  // blue
																	 m_opacity );  // transparency
		W3DDisplay::m_3DScene->Add_Render_Object( m_theTracer );

		// set the transform for the tracer to that of the drawable
		m_theTracer->Set_Transform( *transformMtx );

	}

	// Tiberium Project @bugfix a tracer flew its speed, and faded its step, once every drawn frame: at four drawn frames
	// to a logic frame it flew four times as fast and was gone early. Both go by the share of a logic frame this drawn
	// frame covers now (1 when a frame is drawn for every logic frame, as the game was made).
	const Real frameShare = TheFramePacer->getActualLogicTimeScaleOverFpsRatio();

	RenderObjClass *tracer = getTracerObject();	// Tiberium Project: the textured tracer, else the line

	UnsignedInt expDate = getDrawable()->getExpirationDate();
	if (expDate != 0 && m_fade)	// Tiberium Project: a textured tracer may keep its look all the way
	{
		Real decay = m_opacity / (expDate - TheGameLogic->getFrame());
		m_opacity -= decay * frameShare;
		if (m_texturedTracer)
			setTexturedColors();
		else
			m_theTracer->Set_Opacity( m_opacity );
	}

	// set the position for the tracer
	if (m_speedInDistPerFrame != 0.0f)
	{
		Matrix3D pos = tracer->Get_Transform();
		pos.Translate( Vector3( m_speedInDistPerFrame * frameShare, 0.0f, 0.0 ) );
		tracer->Set_Transform( pos );
		m_flown += m_speedInDistPerFrame * frameShare;
	}

	// Tiberium Project @feature its head has come to where it lands: the effect there, once
	if (m_hitFX != nullptr && m_flown + m_length >= m_hitDistance)
	{
		const Matrix3D at = tracer->Get_Transform();
		Vector3 head;
		Matrix3D::Transform_Vector( at, Vector3( m_length, 0.0f, 0.0f ), &head );
		const Coord3D where = { head.X, head.Y, head.Z };
		const FXList *fx = m_hitFX;
		m_hitFX = nullptr;
		FXList::doFXPos( fx, &where );
		if (TiberiumTest::isActive())
			TiberiumTest::log( "frame %u: tracer hit effect at %.0f %.0f %.0f", TheGameLogic->getFrame(), where.x, where.y, where.z );
	}

}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void W3DTracerDraw::crc( Xfer *xfer )
{

	// extend base class
	DrawModule::crc( xfer );

}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version */
// ------------------------------------------------------------------------------------------------
void W3DTracerDraw::xfer( Xfer *xfer )
{

	// version
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// extend base class
	DrawModule::xfer( xfer );

	// no data to save here, nobody will ever notice

}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void W3DTracerDraw::loadPostProcess()
{

	// extend base class
	DrawModule::loadPostProcess();

}
