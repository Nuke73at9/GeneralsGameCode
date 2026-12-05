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

// FILE: W3DLaserDraw.h ///////////////////////////////////////////////////////////////////////////
// Author:
// Desc:
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "Common/DrawModule.h"
//#include "WW3D2/Line3D.h"
#include "GameClient/Color.h"

class SegmentedLineClass;
class TextureClass;

class W3DLaserDrawModuleData : public ModuleData
{
public:

  Color m_innerColor;
  Color m_outerColor;
	Real m_innerBeamWidth;
	Real m_outerBeamWidth;
	Real m_scrollRate;
	Bool m_tile;
  UnsignedInt m_numBeams;
  UnsignedInt m_maxIntensityFrames;
  UnsignedInt m_fadeFrames;
	AsciiString m_textureName;
	UnsignedInt m_segments;
	Real m_arcHeight;
	Real m_arcHeightFactor;		///< Tiberium Project: the arc's height grows with the beam, this share of its length (ArcHeightFactor)
	Real m_segmentOverlapRatio;
	Real m_tilingScalar;
	Real m_tileLength;				///< Tiberium Project: the texture once every this far along the beam (TileLength), 0 for TilingScalar's way
	RGBColor m_lightColor;		///< Tiberium Project: the beam lights where it hits in this colour (C&C4's LaserDraw LightColor); black: none
	Real m_lightRadius;				///< Tiberium Project: ... this far round (C&C4's LightMax); 0: none
	Real m_lightRadiusMin;		///< Tiberium Project: under LightRadius, each light at random between the two (C&C4's LightMin: a flicker)
	// Tiberium Project: C&C4's LaserDraw texturing (its Laser.fx: Texture1 * Texture2, each tiled and scrolled)
	Real m_tilesPerBeam;			///< the texture this many times over the whole beam, whatever its length (Texture1_VTile); 0: by Tile
	Real m_uTile;							///< ... and this many times across it (Texture1_UTile)
	Real m_uScrollRate;				///< ... scrolling across it this much a second (Texture1_UScrollRate)
	AsciiString m_texture2Name;	///< a second texture multiplying the first (Texture2)
	Real m_texture2TilesPerBeam;	///< ... this many times over the whole beam (Texture2_VTile)
	Real m_texture2UTile;			///< ... and across it (Texture2_UTile)
	Real m_texture2ScrollRate;	///< ... scrolling along it this much a second (Texture2_VScrollRate)
	Real m_texture2UScrollRate;	///< ... and across it (Texture2_UScrollRate)
	Bool m_distortion;				///< Tiberium Project: drawn into C&C4's distortion pass only, its two textures normal maps (C&C3's UseDistortionShader)

	W3DLaserDrawModuleData();
	virtual ~W3DLaserDrawModuleData() override;
	static void buildFieldParse(MultiIniFieldParse& p);
};

//-------------------------------------------------------------------------------------------------
/** W3D laser draw */
//-------------------------------------------------------------------------------------------------
class W3DLaserDraw : public DrawModule, public LaserDrawInterface
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( W3DLaserDraw, "W3DLaserDraw" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( W3DLaserDraw, W3DLaserDrawModuleData )

public:

	W3DLaserDraw( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual void doDrawModule(const Matrix3D* transformMtx) override;
	virtual void releaseShadows() override {};	///< we don't care about preserving temporary shadows.
	virtual void allocateShadows() override {};	///< we don't care about preserving temporary shadows.
	virtual void setShadowsEnabled(Bool enable) override { }
	virtual void setFullyObscuredByShroud(Bool fullyObscured) override { };
	virtual void reactToTransformChange(const Matrix3D* oldMtx, const Coord3D* oldPos, Real oldAngle) override { }
	virtual void reactToGeometryChange() override { }
	virtual Bool isLaser() const override { return true; }
	virtual Real getLaserTemplateWidth() const override;
#if RTS_ZEROHOUR
	virtual Real getLaserArcHeight( Real length ) const override;	///< Tiberium Project
#endif

	virtual LaserDrawInterface* getLaserDrawInterface() override { return this; }
	virtual const LaserDrawInterface* getLaserDrawInterface() const override { return this; }

	/// Tiberium Project @feature the distortion lasers (Distortion), for C&C4's distortion pass (the Direct3D 9
	/// renderer; between Sage2DistortionClass::Begin and End)
	static Bool hasDistortionToDraw();
	static void renderDistortion();

protected:

	SegmentedLineClass **m_line3D;  ///< line 3D for effect
	TextureClass *m_texture;
	TextureClass *m_texture2;				///< Tiberium Project: the second texture (Texture2)
	Coord3D m_drawnStart;						///< Tiberium Project: the beam as last drawn: from, to, width scale, reach (not saved)
	Coord3D m_drawnEnd;
	Real m_drawnWidthScale;
	Real m_drawnReach;
	Real m_textureAspectRatio;			///< aspect ratio of texture
	Bool m_selfDirty;								// not saved
	UnsignedInt m_nextLightFrame;		///< Tiberium Project: the next client frame its light may pulse again (not saved)
	// Tiberium Project: a distortion laser as last drawn (Distortion; not saved)
	UnsignedInt m_startTime;				///< when it was made (WW3D's logic time, ms): its textures scroll from then
	Bool m_distortionDrawn;					///< drawn at least once: placed
	Coord3D m_distortionFrom;				///< where it runs from and to, as far as it has run out
	Coord3D m_distortionTo;
	Real m_distortionWidth;
	Real m_distortionReach;					///< the share of the beam drawn (its textures' v: see renderDistortion)

};
