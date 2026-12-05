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

// FILE: W3DLaserDraw.cpp /////////////////////////////////////////////////////////////////////////
// Author: Colin Day, May 2001
// Desc:   W3DLaserDraw
// Updated: Kris Morness July 2002 -- made it data driven and added new features to make it flexible.
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include <stdlib.h>

#include "Common/Thing.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "GameClient/ClientRandomValue.h"	// Tiberium Project (the light's flicker)
#include "GameClient/Color.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameClient/RayEffect.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Module/LaserUpdate.h"
#include "W3DDevice/GameClient/Module/W3DLaserDraw.h"
#include "W3DDevice/GameClient/W3DDisplay.h"
#include "W3DDevice/GameClient/W3DScene.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/camera.h"
#include "WW3D2/segline.h"
#include "WWMath/vector3.h"
#include "WW3D2/assetmgr.h"
#include "WW3D2/ww3d.h"
#include <vector>
#ifdef RTS_RENDERER_D3D9
#include "WW3D2/sage2/sage2distortion.h"	// Tiberium Project @feature distortion lasers
#include "WWMath/wwmath.h"
#endif

namespace
{
	// Tiberium Project @feature the distortion lasers there are (Distortion), for C&C4's distortion pass
	std::vector<W3DLaserDraw*> s_distortionLasers;

#ifdef RTS_RENDERER_D3D9
	// a texture's offset after so long at a scroll rate a second, its whole repeats left out
	Real scrolled( Real rate, Real seconds )
	{
		const Real offset = rate * seconds;
		return offset - WWMath::Floor( offset );
	}
#endif
}

// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DLaserDrawModuleData::W3DLaserDrawModuleData()
{
	m_innerBeamWidth = 0.0f;         //The total width of beam
	m_outerBeamWidth = 1.0f;         //The total width of beam
  m_numBeams = 1;                 //Number of overlapping cylinders that make the beam. 1 beam will just use inner data.
  m_maxIntensityFrames = 0;				//Laser stays at max intensity for specified time in ms.
  m_fadeFrames = 0;               //Laser will fade and delete.
	m_scrollRate = 0.0f;
	m_tile = false;
	m_segments = 1;
	m_arcHeight = 0.0f;
	m_arcHeightFactor = 0.0f;	// Tiberium Project
	m_tileLength = 0.0f;			// Tiberium Project
	m_lightColor.red = m_lightColor.green = m_lightColor.blue = 0.0f;	// Tiberium Project: no light
	m_lightRadius = 0.0f;
	m_lightRadiusMin = 0.0f;
	m_segmentOverlapRatio = 0.0f;
	m_tilingScalar = 1.0f;
	// Tiberium Project: C&C4's texturing, off
	m_tilesPerBeam = 0.0f;
	m_uTile = 1.0f;
	m_uScrollRate = 0.0f;
	m_texture2TilesPerBeam = 1.0f;
	m_texture2UTile = 1.0f;
	m_texture2ScrollRate = 0.0f;
	m_texture2UScrollRate = 0.0f;
	m_distortion = FALSE;	// Tiberium Project
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DLaserDrawModuleData::~W3DLaserDrawModuleData()
{
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void W3DLaserDrawModuleData::buildFieldParse(MultiIniFieldParse& p)
{
  ModuleData::buildFieldParse(p);

	static const FieldParse dataFieldParse[] =
	{
		{ "NumBeams",							INI::parseUnsignedInt,					nullptr, offsetof( W3DLaserDrawModuleData, m_numBeams ) },
		{ "InnerBeamWidth",				INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_innerBeamWidth ) },
		{ "OuterBeamWidth",				INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_outerBeamWidth ) },
		{ "InnerColor",						INI::parseColorInt,							nullptr, offsetof( W3DLaserDrawModuleData, m_innerColor ) },
		{ "OuterColor",						INI::parseColorInt,							nullptr, offsetof( W3DLaserDrawModuleData, m_outerColor ) },
		{ "MaxIntensityLifetime",	INI::parseDurationUnsignedInt,	nullptr, offsetof( W3DLaserDrawModuleData, m_maxIntensityFrames ) },
		{ "FadeLifetime",					INI::parseDurationUnsignedInt,	nullptr, offsetof( W3DLaserDrawModuleData, m_fadeFrames ) },
		{ "Texture",							INI::parseAsciiString,					nullptr, offsetof( W3DLaserDrawModuleData, m_textureName ) },
		{ "ScrollRate",						INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_scrollRate ) },
		{ "Tile",									INI::parseBool,									nullptr, offsetof( W3DLaserDrawModuleData, m_tile ) },
		{ "Segments",							INI::parseUnsignedInt,					nullptr, offsetof( W3DLaserDrawModuleData, m_segments ) },
    { "ArcHeight",						INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_arcHeight ) },
		{ "ArcHeightFactor",			INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_arcHeightFactor ) },	// Tiberium Project
		{ "SegmentOverlapRatio",	INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_segmentOverlapRatio ) },
		{ "TilingScalar",					INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_tilingScalar ) },
		{ "TileLength",						INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_tileLength ) },	// Tiberium Project
		{ "LightColor",						INI::parseRGBColor,							nullptr, offsetof( W3DLaserDrawModuleData, m_lightColor ) },	// Tiberium Project
		{ "LightRadius",					INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_lightRadius ) },	// Tiberium Project
		{ "LightRadiusMin",				INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_lightRadiusMin ) },	// Tiberium Project
		// Tiberium Project: C&C4's LaserDraw texturing
		{ "TilesPerBeam",					INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_tilesPerBeam ) },
		{ "UTile",								INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_uTile ) },
		{ "UScrollRate",					INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_uScrollRate ) },
		{ "Texture2",							INI::parseAsciiString,					nullptr, offsetof( W3DLaserDrawModuleData, m_texture2Name ) },
		{ "Texture2TilesPerBeam",	INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_texture2TilesPerBeam ) },
		{ "Texture2UTile",				INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_texture2UTile ) },
		{ "Texture2ScrollRate",		INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_texture2ScrollRate ) },
		{ "Texture2UScrollRate",	INI::parseReal,									nullptr, offsetof( W3DLaserDrawModuleData, m_texture2UScrollRate ) },
		{ "Distortion",						INI::parseBool,									nullptr, offsetof( W3DLaserDrawModuleData, m_distortion ) },	// Tiberium Project
		{ nullptr, nullptr, nullptr, 0 }
	};
  p.add(dataFieldParse);
}


//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DLaserDraw::W3DLaserDraw( Thing *thing, const ModuleData* moduleData ) :
	DrawModule( thing, moduleData ),
	m_line3D(nullptr),
	m_texture(nullptr),
	m_texture2(nullptr),
	m_textureAspectRatio(1.0f),
	m_selfDirty(TRUE),
	m_nextLightFrame(0),
	m_drawnWidthScale(0.0f),
	m_drawnReach(0.0f),
	m_startTime(WW3D::Get_Logic_Time_Milliseconds()),
	m_distortionDrawn(FALSE),
	m_distortionWidth(0.0f),
	m_distortionReach(0.0f)
{
	m_drawnStart.zero();
	m_drawnEnd.zero();
	m_distortionFrom.zero();
	m_distortionTo.zero();
	Vector3 dummyPos1( 0.0f, 0.0f, 0.0f );
	Vector3 dummyPos2( 1.0f, 1.0f, 1.0f );
	Int i;

	const W3DLaserDrawModuleData *data = getW3DLaserDrawModuleData();

	// Tiberium Project @feature a distortion laser draws no lines of its own: C&C4's distortion pass draws it
	// (renderDistortion), reading its two textures as normal maps
	if( data->m_distortion )
	{
		s_distortionLasers.push_back( this );
		return;
	}

	m_texture = WW3DAssetManager::Get_Instance()->Get_Texture( data->m_textureName.str() );
	if (m_texture)
	{
		if (!m_texture->Is_Initialized())
			m_texture->Init();	//make sure texture is actually loaded before accessing surface.

		SurfaceClass::SurfaceDescription surfaceDesc;
		m_texture->Get_Level_Description(surfaceDesc);
		m_textureAspectRatio = (Real)surfaceDesc.Width/(Real)surfaceDesc.Height;
	}
	// Tiberium Project @feature a second texture multiplying the first (C&C4's Laser.fx), with a first one only
	if( m_texture && data->m_texture2Name.isNotEmpty() )
		m_texture2 = WW3DAssetManager::Get_Instance()->Get_Texture( data->m_texture2Name.str() );

	//Get the color components for calculation purposes.
	Real innerRed, innerGreen, innerBlue, innerAlpha, outerRed, outerGreen, outerBlue, outerAlpha;
	GameGetColorComponentsReal( data->m_innerColor, &innerRed, &innerGreen, &innerBlue, &innerAlpha );
	GameGetColorComponentsReal( data->m_outerColor, &outerRed, &outerGreen, &outerBlue, &outerAlpha );

	//Make sure our beams range between 1 and the maximum cap.
#ifdef I_WANT_TO_BE_FIRED
// srj sez: this data is const for a reason. casting away the constness because we don't like the values
// isn't an acceptable solution. if you need to constrain the values, do so at parsing time, when
// it's still legal to modify these values. (In point of fact, there's not even really any reason to limit
// the numBeams or segments anymore.)
	data->m_numBeams =		 __min( __max( 1, data->m_numBeams ), MAX_LASER_LINES );
	data->m_segments =		 __min( __max( 1, data->m_segments ), MAX_SEGMENTS );
	data->m_tilingScalar = __max( 0.01f, data->m_tilingScalar );
#endif

	//Allocate an array of lines equal to the number of beams * segments
	m_line3D = NEW SegmentedLineClass *[ data->m_numBeams * data->m_segments ];

	for( UnsignedInt segment = 0; segment < data->m_segments; segment++ )
	{
		//We don't care about segment positioning yet until we actually set the position

		// create all the lines we need at the right transparency level
		for( i = data->m_numBeams - 1; i >= 0; i-- )
		{
			int index = segment * data->m_numBeams + i;

			Real red, green, blue, alpha, width;

			if( data->m_numBeams == 1 )
			{
				width = data->m_innerBeamWidth;
				alpha = innerAlpha;
				red = innerRed * innerAlpha;
				green = innerGreen * innerAlpha;
				blue = innerBlue * innerAlpha;
			}
			else
			{
				//Calculate the scale between min and max values
				//0 means use min value, 1 means use max value
				//0.2 means min value + 20% of the diff between min and max
				Real scale = i / ( data->m_numBeams - 1.0f);

				width		= data->m_innerBeamWidth	+ scale * (data->m_outerBeamWidth - data->m_innerBeamWidth);
				alpha		= innerAlpha							+ scale * (outerAlpha - innerAlpha);
				red			= innerRed								+ scale * (outerRed - innerRed) * innerAlpha;
				green		= innerGreen							+ scale * (outerGreen - innerGreen) * innerAlpha;
				blue		= innerBlue								+ scale * (outerBlue - innerBlue) * innerAlpha;
			}

			m_line3D[ index ] = NEW SegmentedLineClass;

			SegmentedLineClass *line = m_line3D[ index ];
			if( line )
			{
				line->Set_Texture( m_texture );
				line->Set_Shader( ShaderClass::_PresetAdditiveShader );	//pick the alpha blending mode you want - see shader.h for others.
				line->Set_Width( width );
				line->Set_Color( Vector3( red, green, blue ) );
				line->Set_UV_Offset_Rate( Vector2(data->m_uScrollRate, data->m_scrollRate) );	//amount to scroll texture on each draw
				if( m_texture )
				{
					line->Set_Texture_Mapping_Mode(SegLineRendererClass::TILED_TEXTURE_MAP);	//this tiles the texture across the line
				}
				// Tiberium Project @feature C&C4's texturing: the first texture so many times across the beam, the
				// second multiplying it on its own tiling and scrolling (each segment's share of the beam: as drawn)
				line->Set_Texture_U_Scale( data->m_uTile );
				if( m_texture2 )
				{
					line->Set_Texture2( m_texture2 );
					line->Set_UV2_Offset_Rate( Vector2(data->m_texture2UScrollRate, data->m_texture2ScrollRate) );
				}

				// add to scene
				if (W3DDisplay::m_3DScene != nullptr)
					W3DDisplay::m_3DScene->Add_Render_Object( line );	//add it to our scene so it gets rendered with other objects.

				// hide the render object until the first time we come to draw it and
				// set the correct position
				line->Set_Visible( 0 );
			}


		}

	}

}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DLaserDraw::~W3DLaserDraw()
{
	const W3DLaserDrawModuleData *data = getW3DLaserDrawModuleData();

	// Tiberium Project @feature a distortion laser has no lines (see the constructor)
	if( data->m_distortion )
	{
		for( size_t i = 0; i < s_distortionLasers.size(); ++i )
			if( s_distortionLasers[ i ] == this )
			{
				s_distortionLasers[ i ] = s_distortionLasers.back();
				s_distortionLasers.pop_back();
				break;
			}
	}

	for( UnsignedInt i = 0; m_line3D != nullptr && i < data->m_numBeams * data->m_segments; i++ )
	{

		// remove line from scene
		if (W3DDisplay::m_3DScene != nullptr)
			W3DDisplay::m_3DScene->Remove_Render_Object( m_line3D[ i ] );

		// delete line
		REF_PTR_RELEASE( m_line3D[ i ] );

	}

	delete [] m_line3D;
	// TheSuperHackers @fix Mauller 11/03/2025 Free reference counted material
	REF_PTR_RELEASE(m_texture);
	REF_PTR_RELEASE(m_texture2);	// Tiberium Project
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
Real W3DLaserDraw::getLaserTemplateWidth() const
{
	const W3DLaserDrawModuleData *data = getW3DLaserDrawModuleData();
	return data->m_outerBeamWidth * 0.5f;
}

#if RTS_ZEROHOUR
//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature how high the beam arcs at its middle for a length: ArcHeight, and ArcHeightFactor's
// share of the length (C&C3's StreamDraw ArcHeightFactor); none unless drawn in segments
//-------------------------------------------------------------------------------------------------
Real W3DLaserDraw::getLaserArcHeight( Real length ) const
{
	const W3DLaserDrawModuleData *data = getW3DLaserDrawModuleData();
	if( data->m_segments <= 1 )
		return 0.0f;
	return data->m_arcHeight + data->m_arcHeightFactor * length;
}
#endif

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void W3DLaserDraw::doDrawModule(const Matrix3D* transformMtx)
{
	//UnsignedInt currentFrame = TheGameClient->getFrame();
	const W3DLaserDrawModuleData *data = getW3DLaserDrawModuleData();

	//Get the updatemodule that drives it...
	Drawable *draw = getDrawable();
	static NameKeyType key_LaserUpdate = NAMEKEY( "LaserUpdate" );
	LaserUpdate *update = (LaserUpdate*)draw->findClientUpdateModule( key_LaserUpdate );
	if( !update )
	{
		DEBUG_CRASH( ("W3DLaserDraw::doDrawModule() expects its owner drawable %s to have a ClientUpdate = LaserUpdate module.", draw->getTemplate()->getName().str() ));
		return;
	}

#if RTS_ZEROHOUR
	const Real drawnReach = update->getStreamReach();
#else
	const Real drawnReach = 1.0f;
#endif
	// Tiberium Project @feature a distortion laser: noted for C&C4's distortion pass (renderDistortion), straight from
	// where the beam starts as far as it has run out, as wide as its InnerBeamWidth
	if( data->m_distortion )
	{
		const Coord3D *from = update->getStartPos();
		const Coord3D *to = update->getEndPos();
		m_distortionFrom = *from;
		m_distortionTo.set( from->x + ( to->x - from->x ) * drawnReach, from->y + ( to->y - from->y ) * drawnReach,
			from->z + ( to->z - from->z ) * drawnReach );
		m_distortionWidth = data->m_innerBeamWidth * update->getWidthScale();
		m_distortionReach = drawnReach;
		m_distortionDrawn = TRUE;
		return;
	}
	// Tiberium Project @bugfix a second laser draw on the object (C&C4 lasers drawing two beams of their own looks)
	// redraws as well: the update's mark is taken by the first draw, so each also redraws when the beam has changed
	// since it last drew it (where it runs, its width, how far it has run out)
	const Bool changed = !( m_drawnStart == *update->getStartPos() ) || !( m_drawnEnd == *update->getEndPos() )
		|| m_drawnWidthScale != update->getWidthScale() || m_drawnReach != drawnReach;

	//If the update has moved the laser, it requires a reset of the laser.
	if (update->isDirty() || m_selfDirty || changed)
	{
		update->setDirty(false);
		m_selfDirty = false;
		m_drawnStart = *update->getStartPos();
		m_drawnEnd = *update->getEndPos();
		m_drawnWidthScale = update->getWidthScale();
		m_drawnReach = drawnReach;

		// Tiberium Project @feature the beam lights where it hits in its colour (C&C4's LaserDraw LightColor and LightMax):
		// a pulse of light there as it is drawn anew, at most every LIGHT_REPEAT frames (a beam renewed shot to shot),
		// lasting as long as the beam; the look only
		const UnsignedInt LIGHT_REPEAT = 6;
		const UnsignedInt clientFrame = TheGameClient != nullptr ? TheGameClient->getFrame() : 0;
		if( data->m_lightRadius > 0.0f && TheDisplay != nullptr && clientFrame >= m_nextLightFrame
			&& data->m_lightColor.red + data->m_lightColor.green + data->m_lightColor.blue > 0.0f )
		{
			m_nextLightFrame = clientFrame + LIGHT_REPEAT;
#if RTS_ZEROHOUR
			const Real lit = update->getStreamReach();
#else
			const Real lit = 1.0f;
#endif
			Coord3D at = *update->getStartPos();
			at.x += ( update->getEndPos()->x - at.x ) * lit;
			at.y += ( update->getEndPos()->y - at.y ) * lit;
			at.z += ( update->getEndPos()->z - at.z ) * lit;
			const UnsignedInt lasts = data->m_maxIntensityFrames + data->m_fadeFrames;
			// Tiberium Project @feature the light flickers between LightRadiusMin and LightRadius, light to light (C&C4's
			// LightMin and LightMax; the client's random numbers only for a draw that has the range)
			Real radius = data->m_lightRadius;
			if( data->m_lightRadiusMin > 0.0f && data->m_lightRadiusMin < data->m_lightRadius )
				radius = GameClientRandomValueReal( data->m_lightRadiusMin, data->m_lightRadius );
			TheDisplay->createLightPulse( &at, &data->m_lightColor, radius * 0.4f, radius * 0.6f,
				1, lasts > LIGHT_REPEAT ? lasts : LIGHT_REPEAT );
		}

		Vector3 laserPoints[ 2 ];

		// Tiberium Project @feature how far a stream has run out (LaserUpdate StreamSpeed): the beam is drawn
		// that share of the way, along its whole course
#if RTS_ZEROHOUR
		const Real reach = update->getStreamReach();
#else
		const Real reach = 1.0f;
#endif

		for( UnsignedInt segment = 0; segment < data->m_segments; segment++ )
		{
			// Tiberium Project @feature the arc may also grow with the beam's length (ArcHeightFactor)
			Coord3D fullLine;
			fullLine.set( *update->getEndPos() );
			fullLine.sub( *update->getStartPos() );
			const Real arcHeight = data->m_arcHeight + data->m_arcHeightFactor * fullLine.length();
			// Tiberium Project: the share of the whole beam this segment draws (for TilesPerBeam)
			Real shareFrom = 0.0f;
			Real shareTo = reach;
			if( arcHeight > 0.0f && data->m_segments > 1 )
			{
				//CALCULATE A CURVED LINE BASED ON TOTAL LENGTH AND DESIRED HEIGHT INCREASE
				//To do this we will use a portion of the cos wave ranging between -0.25PI
				//and +0.25PI. 0PI is 1.0 and 0.25PI is 0.70 -- resulting in a somewhat
				//gentle curve depending on the line height and length. We also have to make
				//the line *level* for this phase of the calculations.

				//Get the desired direct line
				Coord3D lineStart, lineEnd, lineVector;
				lineStart.set( *update->getStartPos() );
				lineEnd.set( *update->getEndPos() );
				//This is critical -- in the case we have sloped lines (at the end, we'll fix it)
//				lineEnd.z = lineStart.z;

				//Get the length of the line
				lineVector.set( lineEnd );
				lineVector.sub( lineStart );
				Real lineLength = lineVector.length();

				//Get the middle point (we'll use this to determine how far we are from
				//that to calculate our height -- middle point is the highest).
				Coord3D lineMiddle;
				lineMiddle.set( lineStart );
				lineMiddle.add( lineEnd );
				lineMiddle.scale( 0.5 );

				//The half length is used to scale with the distance from middle to
				//get our cos( 0 to 0.25 PI) cos value
				Real halfLength = lineLength * 0.5f;

				//Now calculate which segment we will use.
				Real startSegmentRatio = segment / ((Real)data->m_segments);
				Real endSegmentRatio = (segment + 1.0f) / ((Real)data->m_segments);

				//Offset the segment ever-so-slightly to minimize overlap -- only apply
				//to segments that are not the start/end point
				if( segment > 0 )
				{
					startSegmentRatio -= data->m_segmentOverlapRatio;
				}
				if( segment < data->m_segments - 1 )
				{
					endSegmentRatio += data->m_segmentOverlapRatio;
				}
				startSegmentRatio *= reach;
				endSegmentRatio *= reach;
				shareFrom = startSegmentRatio;
				shareTo = endSegmentRatio;

				//Calculate our start segment position on the *ground*.
				Coord3D segmentStart, segmentEnd, vector;
				vector.set( lineVector );
				vector.scale( startSegmentRatio );
				segmentStart.set( lineStart );
				segmentStart.add( vector );

				//Calculate our end segment position on the *ground*.
				vector.set( lineVector );
				vector.scale( endSegmentRatio );
				segmentEnd.set( lineStart );
				segmentEnd.add( vector );

				//--------------------------------------------------------------------------------
				//Now at this point, we have our segment line in the level positions that we want.
				//Calculate the raised height for the start/end segment positions using cosine.
				//--------------------------------------------------------------------------------

				//Calculate the distance from midpoint for the start positions.
				vector.set( lineMiddle );
				vector.sub( segmentStart );
				Real dist = vector.length();
				Real scaledRadians = dist / halfLength * PI * 0.5f;
				Real height = cos( scaledRadians );
				height *= arcHeight;
				segmentStart.z += height;

				//Now do the same thing for the end position.
				vector.set( lineMiddle );
				vector.sub( segmentEnd );
				dist = vector.length();
				scaledRadians = dist / halfLength * PI * 0.5f;
				height = cos( scaledRadians );
				height *= arcHeight;
				segmentEnd.z += height;

				//This makes the laser skim the ground rather than penetrate it!
				laserPoints[ 0 ].Set( segmentStart.x, segmentStart.y,
					MAX( segmentStart.z, 2.0f + TheTerrainLogic->getGroundHeight(segmentStart.x, segmentStart.y) ) );
				laserPoints[ 1 ].Set( segmentEnd.x, segmentEnd.y,
					MAX( segmentEnd.z, 2.0f + TheTerrainLogic->getGroundHeight(segmentEnd.x, segmentEnd.y) ) );

			}
			else
			{
				//No arc -- way simpler!
				laserPoints[ 0 ].Set( update->getStartPos()->x, update->getStartPos()->y, update->getStartPos()->z );
				laserPoints[ 1 ].Set( update->getStartPos()->x + fullLine.x * reach, update->getStartPos()->y + fullLine.y * reach,
					update->getStartPos()->z + fullLine.z * reach );
			}

			//Get the color components for calculation purposes.
			Real innerRed, innerGreen, innerBlue, innerAlpha, outerRed, outerGreen, outerBlue, outerAlpha;
			GameGetColorComponentsReal( data->m_innerColor, &innerRed, &innerGreen, &innerBlue, &innerAlpha );
			GameGetColorComponentsReal( data->m_outerColor, &outerRed, &outerGreen, &outerBlue, &outerAlpha );

			for( Int i = data->m_numBeams - 1; i >= 0; i-- )
			{

				Real alpha, width;
				int index = segment * data->m_numBeams + i;

				if( data->m_numBeams == 1 )
				{
					width = data->m_innerBeamWidth * update->getWidthScale();
					alpha = innerAlpha;
				}
				else
				{
					//Calculate the scale between min and max values
					//0 means use min value, 1 means use max value
					//0.2 means min value + 20% of the diff between min and max
					Real scale = i / ( data->m_numBeams - 1.0f);
					Real ultimateScale = update->getWidthScale();
					width		= (data->m_innerBeamWidth	+ scale * (data->m_outerBeamWidth - data->m_innerBeamWidth));
					width *= ultimateScale;
					alpha		= innerAlpha							+ scale * (outerAlpha - innerAlpha);
				}


				// Tiberium Project @feature C&C4's texturing: the texture's V from TilesPerBeam where the beam starts to none
				// where it ends, whatever its length (C&C4's laser texture coordinates), this segment its share; the second
				// texture's likewise
				if( data->m_tilesPerBeam > 0.0f )
					m_line3D[ index ]->Set_Texture_V_Range( data->m_tilesPerBeam * ( 1.0f - shareFrom ), data->m_tilesPerBeam * ( 1.0f - shareTo ) );
				if( m_texture2 )
					m_line3D[ index ]->Set_Texture2_Mapping( data->m_texture2UTile, data->m_texture2TilesPerBeam * ( 1.0f - shareFrom ),
						data->m_texture2TilesPerBeam * ( 1.0f - shareTo ) );

				//Calculate the number of times to tile the line based on the height of the texture used.
				if( m_texture && data->m_tile && data->m_tilesPerBeam <= 0.0f )
				{
					//Calculate the length of the line.
					Vector3 lineVector;
					Vector3::Subtract( laserPoints[1], laserPoints[0], &lineVector );
					Real length = lineVector.Length();

					//Adjust tile factor so texture is NOT stretched but tiled equally in both width and length.
					Real tileFactor = length/width*m_textureAspectRatio*data->m_tilingScalar;
					// Tiberium Project @feature or once every TileLength along the beam, whatever its width and the
					// texture's shape (C&C3's StreamDraw UVWorldSize)
					if( data->m_tileLength > 0.0f )
						tileFactor = length / data->m_tileLength;

					//Set the tile factor
					m_line3D[ index ]->Set_Texture_Tile_Factor( tileFactor );	//number of times to tile texture across each segment
				}

				m_line3D[ index ]->Set_Width( width );
				m_line3D[ index ]->Set_Points( 2, &laserPoints[0] );
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature whether there is a distortion laser to draw (see renderDistortion)
//-------------------------------------------------------------------------------------------------
Bool W3DLaserDraw::hasDistortionToDraw()
{
	for( size_t i = 0; i < s_distortionLasers.size(); ++i )
		if( s_distortionLasers[ i ]->m_distortionDrawn )
			return TRUE;
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the distortion lasers into C&C4's distortion pass, as C&C3's LaserDistortion.fx draws a
// LaserDraw with UseDistortionShader, each as its draw last placed it (as the visible beams' lines stay in the scene
// once drawn): each texture's u across the beam from none to its UTile, its v from its TilesPerBeam where the beam
// starts to none where it ends (less while it runs out), both moving at their scroll rates a second from when the
// laser was made, as the visible beams' (SegLineRendererClass) and C&C4's laser texture coordinates; drawing only
//-------------------------------------------------------------------------------------------------
void W3DLaserDraw::renderDistortion()
{
#ifdef RTS_RENDERER_D3D9
	static std::vector<Sage2DistortionBeam> s_beams;
	s_beams.clear();
	const UnsignedInt now = WW3D::Get_Logic_Time_Milliseconds();
	for( size_t i = 0; i < s_distortionLasers.size(); ++i )
	{
		const W3DLaserDraw *laser = s_distortionLasers[ i ];
		if( !laser->m_distortionDrawn || laser->m_distortionWidth <= 0.0f )
			continue;
		const W3DLaserDrawModuleData *data = laser->getW3DLaserDrawModuleData();
		const Real seconds = (Real)( now - laser->m_startTime ) * 0.001f;
		Sage2DistortionBeam beam;
		beam.from[ 0 ] = laser->m_distortionFrom.x;
		beam.from[ 1 ] = laser->m_distortionFrom.y;
		beam.from[ 2 ] = laser->m_distortionFrom.z;
		beam.to[ 0 ] = laser->m_distortionTo.x;
		beam.to[ 1 ] = laser->m_distortionTo.y;
		beam.to[ 2 ] = laser->m_distortionTo.z;
		beam.width = laser->m_distortionWidth;
		const Real left = 1.0f - laser->m_distortionReach;
		const Real u1 = scrolled( data->m_uScrollRate, seconds ), v1 = scrolled( data->m_scrollRate, seconds );
		beam.u1[ 0 ] = u1;
		beam.u1[ 1 ] = u1 + data->m_uTile;
		beam.v1[ 0 ] = v1 + data->m_tilesPerBeam;
		beam.v1[ 1 ] = v1 + data->m_tilesPerBeam * left;
		const Real u2 = scrolled( data->m_texture2UScrollRate, seconds ), v2 = scrolled( data->m_texture2ScrollRate, seconds );
		beam.u2[ 0 ] = u2;
		beam.u2[ 1 ] = u2 + data->m_texture2UTile;
		beam.v2[ 0 ] = v2 + data->m_texture2TilesPerBeam;
		beam.v2[ 1 ] = v2 + data->m_texture2TilesPerBeam * left;
		beam.texture1 = data->m_textureName.str();
		beam.texture2 = data->m_texture2Name.str();
		s_beams.push_back( beam );
	}
	if( !s_beams.empty() )
		Sage2DistortionClass::Draw_Beams( &s_beams[ 0 ], (Int)s_beams.size() );
#endif
}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void W3DLaserDraw::crc( Xfer *xfer )
{

	// extend base class
	DrawModule::crc( xfer );

}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version */
// ------------------------------------------------------------------------------------------------
void W3DLaserDraw::xfer( Xfer *xfer )
{

	// version
	const XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// extend base class
	DrawModule::xfer( xfer );

	// Kris says there is no data to save for these, go ask him.
	// m_selfDirty is not saved, is runtime only

}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void W3DLaserDraw::loadPostProcess()
{

	// extend base class
	DrawModule::loadPostProcess();

	m_selfDirty = true;	// so we update the first time after reload

}
