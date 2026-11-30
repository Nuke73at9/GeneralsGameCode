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

// FILE: W3DWaypointBuffer.cpp ////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Electronic Arts Pacific.
//
//                       Confidential Information
//                Copyright (C) 2002 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:   Command & Conquers: Generals
//
// File name: W3DWaypointBuffer.cpp
//
// Created:   Kris Morness, October 2002
//
// Desc:      Draw buffer to handle all the waypoints in the scene. Waypoints
//            are rendered after terrain, after roads & bridges, and after
//            global fog, but before structures, objects, units, trees, etc.
//            This way if we have two waypoints at the bottom of a hill but
//            going through the hill, the line won't get cut off. However,
//            structures and units on top of paths will render above it. Waypoints
//            are only shown for selected units while in waypoint plotting mode.
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
//         Includes
//-----------------------------------------------------------------------------

#include "W3DDevice/GameClient/W3DWaypointBuffer.h"

#include <WW3D2/assetmgr.h>
#include <WW3D2/texture.h>

#include "Common/GameUtility.h"
#include "Common/GlobalData.h"
#include "Common/RandomValue.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"

#include "GameClient/ControlBar.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameClient/InGameUI.h"

#include "GameLogic/Object.h"

#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Weapon.h"	// Tiberium Project
#include "GameLogic/AIPathfind.h"	// Tiberium Project: the placement grid's cells

#include "W3DDevice/GameClient/TerrainTex.h"
#include "W3DDevice/GameClient/HeightMap.h"

#include "WW3D2/camera.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/dx8renderer.h"
#include "WW3D2/mesh.h"
#include "WW3D2/meshmdl.h"
#include "WW3D2/segline.h"
#include "WW3D2/dx8fvf.h"


#define MAX_DISPLAY_NODES 512





//=============================================================================
// W3DWaypointBuffer::W3DWaypointBuffer
//=============================================================================
/** Constructor. Sets m_initialized to true if it finds the w3d models it needs
for the bibs. */
//=============================================================================
W3DWaypointBuffer::W3DWaypointBuffer()
{
	m_waypointNodeRobj = WW3DAssetManager::Get_Instance()->Create_Render_Obj( "SCMNode" );
	m_line = new SegmentedLineClass;

	m_texture = WW3DAssetManager::Get_Instance()->Get_Texture( "EXLaser.tga" );
	m_orderLine = nullptr;	// Tiberium Project: made when first drawn (the mod's settings are read by then)
	for( Int i = 0; i < 3; ++i )
		m_orderTexture[ i ] = nullptr;
	m_orderLinesMade = FALSE;
	m_gridTexture = nullptr;	// Tiberium Project: made when first drawn
	m_gridMaterial = nullptr;
	m_gridMade = FALSE;


  setDefaultLineStyle();
}

//=============================================================================
// W3DWaypointBuffer::~W3DWaypointBuffer
//=============================================================================
/** Destructor. Releases w3d assets. */
//=============================================================================
W3DWaypointBuffer::~W3DWaypointBuffer()
{
	REF_PTR_RELEASE( m_waypointNodeRobj );
	REF_PTR_RELEASE( m_texture );
	REF_PTR_RELEASE( m_line );
	REF_PTR_RELEASE( m_orderLine );	// Tiberium Project
	for( Int i = 0; i < 3; ++i )
		REF_PTR_RELEASE( m_orderTexture[ i ] );
	REF_PTR_RELEASE( m_gridTexture );	// Tiberium Project
	REF_PTR_RELEASE( m_gridMaterial );
}

//=============================================================================
// W3DWaypointBuffer::freeBibBuffers
//=============================================================================
/** Frees the index and vertex buffers. */
//=============================================================================
void W3DWaypointBuffer::freeWaypointBuffers()
{
}


void W3DWaypointBuffer::setDefaultLineStyle()
{
	if( m_texture )
	{
		m_line->Set_Texture( m_texture );
	}
	ShaderClass lineShader=ShaderClass::_PresetAdditiveShader;
	lineShader.Set_Depth_Compare(ShaderClass::PASS_ALWAYS);
	m_line->Set_Shader( lineShader );	//pick the alpha blending mode you want - see shader.h for others.
	m_line->Set_Width( 1.5f );
	m_line->Set_Color( Vector3( 0.25f, 0.5f, 1.0f ) );
	m_line->Set_Texture_Mapping_Mode( SegLineRendererClass::TILED_TEXTURE_MAP );	//this tiles the texture across the line
}


//=============================================================================
// W3DWaypointBuffer::drawOrderLines
//=============================================================================
/** Tiberium Project @feature C&C4's order lines (TiberiumGameData OrderLineMove, OrderLineAttack, OrderLineAttackStrong:
	* its OrdersManagerSettings' EXECUTING and TARGETATTACK lines): from each selected unit of one's own carrying out the
	* player's order a straight line to where it is going, or to what it attacks (a thicker one when its weapon counters
	* it), drawn over everything; its
	* texture (C&C4's, pips along a line) tiled along it once every tile, as C&C4's TextureTileSize. The 21 Nov GDI recording
	* (12:00 to 12:08) shows them while the units carry out the move, gone once they are there. Drawn only */
//=============================================================================
void W3DWaypointBuffer::drawOrderLines( RenderInfoClass &rinfo )
{
	if( TheGlobalData == nullptr || TheInGameUI == nullptr || TheGlobalData->m_orderLines[ GlobalData::ORDER_LINE_MOVE ].m_texture.isEmpty() )
		return;
	if( !m_orderLinesMade )
	{
		m_orderLinesMade = TRUE;
		m_orderLine = new SegmentedLineClass;
		ShaderClass shader = ShaderClass::_PresetAlphaShader;
		shader.Set_Depth_Compare( ShaderClass::PASS_ALWAYS );
		m_orderLine->Set_Shader( shader );
		m_orderLine->Set_Color( Vector3( 1.0f, 1.0f, 1.0f ) );
		m_orderLine->Set_Texture_Mapping_Mode( SegLineRendererClass::TILED_TEXTURE_MAP );
		for( Int i = 0; i < GlobalData::ORDER_LINE_COUNT; ++i )
		{
			const AsciiString &name = TheGlobalData->m_orderLines[ i ].m_texture;
			if( name.isEmpty() )
				continue;
			AsciiString file = name;
			file.concat( ".tga" );
			m_orderTexture[ i ] = WW3DAssetManager::Get_Instance()->Get_Texture( file.str() );
		}
	}
	if( m_orderLine == nullptr )
		return;

	LightEnvironmentClass lightEnv;
	lightEnv.Reset( Vector3( 0, 0, 0 ), Vector3( 1.0f, 1.0f, 1.0f ) );
	lightEnv.Pre_Render_Update( rinfo.Camera.Get_Transform() );
	RenderInfoClass localRinfo( rinfo.Camera );
	localRinfo.light_environment = &lightEnv;

	const Real scale = TheGlobalData->m_orderLineScale;
	const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
	for( DrawableListCIt it = selected->begin(); it != selected->end(); ++it )
	{
		Object *obj = (*it)->getObject();
		if( obj == nullptr || obj->isEffectivelyDead() || obj->getControllingPlayer() != rts::getObservedOrLocalPlayer() )
			continue;
		const AIUpdateInterface *ai = obj->getAI();
		if( ai == nullptr || ai->getLastCommandSource() != CMD_FROM_PLAYER )
			continue;	// an order of the player's (C&C4's orders' lines), not a target it took up itself
		// where it goes or what it attacks (the drawn place, so the line keeps to the unit between logic frames)
		Int kind = -1;
		Coord3D to;
		if( ai->isAttacking() && ai->getCurrentVictim() != nullptr )
		{
			const Object *victim = ai->getCurrentVictim();
			to = victim->getDrawable() != nullptr ? *victim->getDrawable()->getPosition() : *victim->getPosition();
			const Weapon *weapon = obj->getCurrentWeapon();
			const Bool strong = weapon != nullptr && weapon->getTemplate() != nullptr && weapon->getTemplate()->isStrongCounterAgainst( victim );
			kind = strong && m_orderTexture[ GlobalData::ORDER_LINE_ATTACK_STRONG ] != nullptr ? GlobalData::ORDER_LINE_ATTACK_STRONG : GlobalData::ORDER_LINE_ATTACK;
		}
		else if( ai->isMoving() && ai->getGoalPosition() != nullptr )
		{
			to = *ai->getGoalPosition();
			if( to.x == 0.0f && to.y == 0.0f )
				continue;
			kind = GlobalData::ORDER_LINE_MOVE;
		}
		if( kind < 0 || m_orderTexture[ kind ] == nullptr )
			continue;
		const Coord3D *from = (*it)->getPosition();
		Vector3 points[ 2 ];
		points[ 0 ].Set( from->x, from->y, from->z + 1.0f );
		points[ 1 ].Set( to.x, to.y, to.z + 1.0f );
		const Real dx = to.x - from->x, dy = to.y - from->y, dz = to.z - from->z;
		const Real length = WWMath::Sqrt( dx * dx + dy * dy + dz * dz );
		const GlobalData::OrderLineInfo &info = TheGlobalData->m_orderLines[ kind ];
		const Real tile = info.m_tile * scale;
		if( length < 1.0f || tile <= 0.0f )
			continue;
		m_orderLine->Set_Texture( m_orderTexture[ kind ] );
		m_orderLine->Set_Width( info.m_width * scale );
		m_orderLine->Set_Texture_Tile_Factor( length / tile );
		m_orderLine->Set_Points( 2, points );
		m_orderLine->Render( localRinfo );
	}
}

//=============================================================================
// W3DWaypointBuffer::drawPlacementGrid
//=============================================================================
/** Tiberium Project @feature C&C4's placement grid (TiberiumGameData PlacementGrid; its UIDecalGrid): while a structure
	* is placed, each of the map's cells under it and round it (InGameUI::getPlacementGrid) drawn on the ground with the
	* grid's texture in its kind's colour, at the grid's opacity, over the terrain and under the objects. Drawn only */
//=============================================================================
void W3DWaypointBuffer::drawPlacementGrid( RenderInfoClass &rinfo )
{
	if( TheGlobalData == nullptr || TheInGameUI == nullptr || TheTerrainRenderObject == nullptr || TheGlobalData->m_placementGrid.isEmpty() )
		return;
	const std::vector<InGameUI::PlacementGridCell> &grid = TheInGameUI->getPlacementGrid();
	if( grid.empty() || TheInGameUI->getPendingPlaceType() == nullptr )
		return;
	if( !m_gridMade )
	{
		m_gridMade = TRUE;
		AsciiString file = TheGlobalData->m_placementGrid;
		file.concat( ".tga" );
		m_gridTexture = WW3DAssetManager::Get_Instance()->Get_Texture( file.str() );
		m_gridMaterial = VertexMaterialClass::Get_Preset( VertexMaterialClass::PRELIT_DIFFUSE );
	}
	if( m_gridTexture == nullptr || m_gridMaterial == nullptr )
		return;

	// each kind's colour, its alpha the grid's opacity (b, g << 8, r << 16, a << 24)
	UnsignedInt colors[ GlobalData::PLACEMENT_CELL_KINDS ];
	Int alpha = REAL_TO_INT( TheGlobalData->m_placementGridOpacity * 255.0f );
	alpha = alpha < 0 ? 0 : ( alpha > 255 ? 255 : alpha );
	for( Int k = 0; k < GlobalData::PLACEMENT_CELL_KINDS; ++k )
		colors[ k ] = ( (UnsignedInt)TheGlobalData->m_placementGridColors[ k ] & 0x00FFFFFF ) | ( (UnsignedInt)alpha << 24 );

	// a cell is a fan of four triangles round its middle, each corner and the middle at the ground's height (so it
	// keeps to the ground whichever way the terrain splits the cell), a little above it
	const Real cell = PATHFIND_CELL_SIZE_F;
	const Real LIFT = 0.75f;
	const Int MAX_CELLS = 2000;
	const Int count = min( (Int)grid.size(), MAX_CELLS );
	DynamicVBAccessClass vbAccess( BUFFER_TYPE_DYNAMIC_DX8, DX8_FVF_XYZNDUV2, count * 5 );
	DynamicIBAccessClass ibAccess( BUFFER_TYPE_DYNAMIC_DX8, count * 12 );
	{
		DynamicVBAccessClass::WriteLockClass lock( &vbAccess );
		DynamicIBAccessClass::WriteLockClass lockIb( &ibAccess );
		VertexFormatXYZNDUV2 *vb = lock.Get_Formatted_Vertex_Array();
		UnsignedShort *ib = lockIb.Get_Index_Array();
		if( vb == nullptr || ib == nullptr )
			return;
		static const Real CX[5] = { 0.0f, 1.0f, 1.0f, 0.0f, 0.5f };
		static const Real CY[5] = { 0.0f, 0.0f, 1.0f, 1.0f, 0.5f };
		for( Int i = 0; i < count; ++i )
		{
			const InGameUI::PlacementGridCell &one = grid[ i ];
			const UnsignedInt diffuse = colors[ ( one.kind >= 0 && one.kind < GlobalData::PLACEMENT_CELL_KINDS ) ? one.kind : 0 ];
			for( Int k = 0; k < 5; ++k )
			{
				const Real x = ( one.x + CX[ k ] ) * cell, y = ( one.y + CY[ k ] ) * cell;
				vb->x = x;
				vb->y = y;
				vb->z = TheTerrainRenderObject->getHeightMapHeight( x, y, nullptr ) + LIFT;
				vb->nx = 0.0f;
				vb->ny = 0.0f;
				vb->nz = 1.0f;
				vb->diffuse = diffuse;
				vb->u1 = CX[ k ];
				vb->v1 = 1.0f - CY[ k ];
				vb->u2 = 0.0f;
				vb->v2 = 0.0f;
				++vb;
			}
			const UnsignedShort base = (UnsignedShort)( i * 5 );
			for( Int k = 0; k < 4; ++k )
			{
				*ib++ = base + 4;
				*ib++ = base + k;
				*ib++ = base + ( k + 1 ) % 4;
			}
		}
	}
	ShaderClass shader = ShaderClass::_PresetAlphaShader;
	shader.Set_Depth_Compare( ShaderClass::PASS_LEQUAL );
	shader.Set_Depth_Mask( ShaderClass::DEPTH_WRITE_DISABLE );
	shader.Set_Cull_Mode( ShaderClass::CULL_MODE_DISABLE );
	DX8Wrapper::Set_Material( m_gridMaterial );
	DX8Wrapper::Set_Shader( shader );
	DX8Wrapper::Set_Texture( 0, m_gridTexture );
	DX8Wrapper::Set_Texture( 1, nullptr );
	Matrix3D identity( true );
	DX8Wrapper::Set_Transform( D3DTS_WORLD, identity );
	DX8Wrapper::Set_Index_Buffer( ibAccess, 0 );
	DX8Wrapper::Set_Vertex_Buffer( vbAccess );
	DX8Wrapper::Draw_Triangles( 0, count * 4, 0, count * 5 );
	DX8Wrapper::Set_Material( nullptr );
}

//=============================================================================
// W3DWaypointBuffer::drawWaypoints
//=============================================================================
/** Draws the waypoints. Uses camera to cull */
//=============================================================================
void W3DWaypointBuffer::drawWaypoints(RenderInfoClass &rinfo)
{
	drawPlacementGrid( rinfo );	// Tiberium Project
	drawOrderLines( rinfo );	// Tiberium Project

  if ( ! TheInGameUI )
    return;


  setDefaultLineStyle();



	if( TheInGameUI->isInWaypointMode() )
	{
		//Create a default light environment with no lights and only full ambient.
		//@todo: Fix later by copying default scene light environment from W3DScene.cpp.
		LightEnvironmentClass lightEnv;
		lightEnv.Reset(Vector3(0,0,0), Vector3(1.0f,1.0f,1.0f));
		lightEnv.Pre_Render_Update(rinfo.Camera.Get_Transform());
		RenderInfoClass localRinfo(rinfo.Camera);
		localRinfo.light_environment=&lightEnv;
		Vector3 points[ MAX_DISPLAY_NODES + 1 ]; //Lines have nodes + 1 points.

		const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
		Drawable *draw;
		for( DrawableListCIt it = selected->begin(); it != selected->end(); ++it )
		{
			draw = *it;
			Object *obj = draw->getObject();
			Int numPoints = 1;
			if( obj && ! obj->isKindOf( KINDOF_IGNORED_IN_GUI ))//so mobs and stuff sont make a gazillion lines
			{
				AIUpdateInterface *ai = obj->getAI();
				Int goalSize = ai ? ai->friend_getWaypointGoalPathSize() : 0;
				Int gpIdx = ai ? ai->friend_getCurrentGoalPathIndex() : 0;
				if( ai && gpIdx >= 0 && gpIdx < goalSize )
				{
					const Coord3D *pos = obj->getPosition();
					points[ 0 ].Set( Vector3( pos->x, pos->y, pos->z ) );

					for( int i = gpIdx; i < goalSize; i++ )
					{
						const Coord3D *waypoint = ai->friend_getGoalPathPosition( i );
						if( waypoint )
						{
							//Render line from previous point to current node.

							if( numPoints < MAX_DISPLAY_NODES + 1 )
							{
								points[ numPoints ].Set( Vector3( waypoint->x, waypoint->y, waypoint->z ) );
								numPoints++;
							}

							m_waypointNodeRobj->Set_Position(Vector3(waypoint->x,waypoint->y,waypoint->z));
							WW3D::Render(*m_waypointNodeRobj,localRinfo);
						}
					}
					//Now render the lines in one pass!
					m_line->Set_Points( numPoints, points );
					m_line->Render( localRinfo );
				}
			}
		}
	}
	else // maybe we want to draw rally points, then?
	{
		//Create a default light environment with no lights and only full ambient.
		//@todo: Fix later by copying default scene light environment from W3DScene.cpp.
		LightEnvironmentClass lightEnv;
		lightEnv.Reset(Vector3(0,0,0), Vector3(1.0f,1.0f,1.0f));
		lightEnv.Pre_Render_Update(rinfo.Camera.Get_Transform());
		RenderInfoClass localRinfo(rinfo.Camera);
		localRinfo.light_environment=&lightEnv;
		Vector3 points[ MAX_DISPLAY_NODES + 1 ]; //Lines have nodes + 1 points.

		const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
		Drawable *draw;
		for( DrawableListCIt it = selected->begin(); it != selected->end(); ++it )
		{
			draw = *it;
			Object *obj = draw->getObject();

			Int numPoints = 0;
			if( obj )
			{
				if ( obj->getControllingPlayer() != rts::getObservedOrLocalPlayer())
					continue;



        // WAIT! before we go browsing the drawable list for buildings that want to draw their rally points
        // lets test for that very special case of having a listeningoutpost selected, and some enemy drawable moused-over
        if ( obj->isKindOf( KINDOF_REVEALS_ENEMY_PATHS ) )
        {

          DrawableID enemyID = TheInGameUI->getMousedOverDrawableID();
          Drawable *enemyDraw = TheGameClient->findDrawableByID( enemyID );
          if ( enemyDraw )
          {
            Object *enemy = enemyDraw->getObject();
            if ( enemy )
            {
              if ( enemy->getRelationship( obj ) == ENEMIES )
              {

                Coord3D delta = *obj->getPosition();
                delta.sub( *enemy->getPosition() );
                if ( delta.length() <= obj->getVisionRange() ) // is listening outpost close enough to do this?
                {


                  //////////////////////////////////////////////////////////////////////
                  AIUpdateInterface *ai = enemy->getAI();
				          Int goalSize = ai ? ai->friend_getWaypointGoalPathSize() : 0;
				          Int gpIdx = ai ? ai->friend_getCurrentGoalPathIndex() : 0;
                  if( ai )
                  {
                    Bool lineExists = FALSE;

					          const Coord3D *pos = enemy->getPosition();
					          points[ numPoints++ ].Set( Vector3( pos->x, pos->y, pos->z ) );

                    if ( gpIdx >= 0 && gpIdx < goalSize )// Ooh, the enemy is in waypoint mode
				            {

					            for( int i = gpIdx; i < goalSize; i++ )
					            {
						            const Coord3D *waypoint = ai->friend_getGoalPathPosition( i );
						            if( waypoint )
						            {
							            //Render line from previous point to current node.

							            if( numPoints < MAX_DISPLAY_NODES + 1 )
							            {
								            points[ numPoints++ ].Set( Vector3( waypoint->x, waypoint->y, waypoint->z ) );
							            }

							            m_waypointNodeRobj->Set_Position(Vector3(waypoint->x,waypoint->y,waypoint->z));
							            WW3D::Render(*m_waypointNodeRobj,localRinfo);
                          lineExists = TRUE;
						            }
					            }
                    }
                    else // then enemy may be moving to a goal position
                    {
                      const Coord3D *destinationPoint = ai->getGoalPosition();
                      if ( destinationPoint->length() > 1.0f )
                      {
								        points[ numPoints++ ].Set( Vector3( destinationPoint->x, destinationPoint->y, destinationPoint->z ) );
							          m_waypointNodeRobj->Set_Position(Vector3(destinationPoint->x,destinationPoint->y,destinationPoint->z));
							          WW3D::Render(*m_waypointNodeRobj,localRinfo);
                        lineExists = TRUE;
                      }
                    }

                    if ( lineExists )
                    {
					            //Now render the lines in one pass!

                      m_line->Set_Color( Vector3( 0.95f, 0.5f, 0.0f ) );
                      m_line->Set_Width( 3.0f );

					            m_line->Set_Points( numPoints, points );
					            m_line->Render( localRinfo );
                    }
                  }
                  //////////////////////////////////////////////////////////////////////




                }
              }
            }
          }

          break;// dont even bother with the rest, since this one listening outpost satisfies the single path-line limit
        }




				ExitInterface *exitInterface = obj->getObjectExitInterface();
				if( exitInterface )
				{

					Coord3D exitPoint;
					if ( ! exitInterface->getExitPosition(exitPoint))
						exitPoint = *obj->getPosition();

					points[ numPoints ].Set( Vector3( exitPoint.x, exitPoint.y, exitPoint.z ) );
					numPoints++;

					Bool boxWrap = TRUE;
					Coord3D naturalRallyPoint;
					if (exitInterface->getNaturalRallyPoint(naturalRallyPoint, FALSE))//FALSE means "without the extra offset"
					{
						if( !naturalRallyPoint.equals( exitPoint ) )
						{
							points[ numPoints ].Set( Vector3( naturalRallyPoint.x, naturalRallyPoint.y, naturalRallyPoint.z ) );
							numPoints++;
						}
						else
						{
							//Helipad rally point -- so don't use box wrapping.
							boxWrap = FALSE;
						}
					}
					else
						continue; //next drawable

					const Coord3D *rallyPoint = exitInterface->getRallyPoint();
					if( rallyPoint )
					{
						if( boxWrap )
						{

							//test to se whether the rally point flanks the side of the natural rally point
							//to do this we find the two corners of the geometry extents that are nearest the natural rally point
							// these define the natural rally point edge
							// an intermediate point should be inserted at the corner nearest the rally point
							const GeometryInfo& geom = obj->getGeometryInfo();
							const Coord3D *ctr = obj->getPosition();
							Coord3D NRPDelta;
							NRPDelta.x = naturalRallyPoint.x - exitPoint.x;
							NRPDelta.y = naturalRallyPoint.y - exitPoint.y;
							NRPDelta.z = 0.0f;


							//This is a quick idiot test to se whether the rally line needs to wrap the box at all
							Coord3D wayOutPoint = NRPDelta;
							wayOutPoint.normalize();
							wayOutPoint.scale( 99999.9f );
							Real wayOutLength = wayOutPoint.length();
							wayOutPoint.add(naturalRallyPoint);


							//if the rallypoint is closer to the wayoutpoint than it is to the natural rally point then we definitely do not wrap
							Coord3D rallyToWayOutDelta = wayOutPoint;
							rallyToWayOutDelta.sub(*rallyPoint);
							if ( (100.0f + rallyToWayOutDelta.length()) > wayOutLength)
							{

								//if we passed the above idiot test, now lets be sure by testing the dotproduct of the rp against the wayoutpoint
								wayOutPoint.normalize();// a normal shooting straight out the door
								//next comes the delta between the NRP and the RP
								Coord3D NRPToRPDelta = naturalRallyPoint;
								NRPToRPDelta.sub(*rallyPoint);
								NRPToRPDelta.normalize();
								Real dot = NRPToRPDelta.x * wayOutPoint.x + NRPToRPDelta.y * wayOutPoint.y;
								if (dot > 0)
								{

									Real angle = obj->getOrientation();
									Real c = (Real)cos(angle);
									Real s = (Real)sin(angle);

									Coord3D NRPToCtrDelta;
									NRPToCtrDelta.x = naturalRallyPoint.x - ctr->x;
									NRPToCtrDelta.y = naturalRallyPoint.y - ctr->y;
									NRPToCtrDelta.x = 0.0f;

									Real exc = geom.getMajorRadius() * c;
									Real eyc = geom.getMinorRadius() * c;
									Real exs = geom.getMajorRadius() * s;
									Real eys = geom.getMinorRadius() * s;

									Coord2D corners[ 4 ];

									corners[0].x = ctr->x - exc - eys;
									corners[0].y = ctr->y + eyc - exs;
									corners[1].x = ctr->x + exc - eys;
									corners[1].y = ctr->y + eyc + exs;
									corners[2].x = ctr->x + exc + eys;
									corners[2].y = ctr->y - eyc + exs;
									corners[3].x = ctr->x - exc + eys;
									corners[3].y = ctr->y - eyc - exs;

									Coord2D *pNearElbow = nullptr;//find the closest corner to the rallyPoint same end as door
									Coord2D *pFarElbow = nullptr; //find the closest corner to the rallypoint away from door
									Coord2D *nearCandidate = nullptr;
									Coord3D cornerToRPDelta, cornerToExitDelta;
									cornerToRPDelta.z = 0.0f;
									cornerToExitDelta.z = 0.0f;
									Real elbowDistanceNear = 99999.9f;
									Real elbowDistanceFar = 99999.9f;

									for (UnsignedInt cornerIndex = 0; cornerIndex < 4; ++ cornerIndex)
									{
										nearCandidate = &corners[cornerIndex];//for quicker array access
										cornerToExitDelta.x = exitPoint.x - nearCandidate->x;
										cornerToExitDelta.y = exitPoint.y - nearCandidate->y;
										cornerToExitDelta.normalize();

										dot = cornerToExitDelta.x * wayOutPoint.x + cornerToExitDelta.y * wayOutPoint.y;
										if ( dot < 0.0f )
										{
											cornerToRPDelta.x = rallyPoint->x - nearCandidate->x;
											cornerToRPDelta.y = rallyPoint->y - nearCandidate->y;
											if (cornerToRPDelta.length() < elbowDistanceNear)
											{
												elbowDistanceNear = cornerToRPDelta.length();
												pNearElbow = nearCandidate;
											}
										}
										else
										{
											cornerToRPDelta.x = rallyPoint->x - nearCandidate->x;
											cornerToRPDelta.y = rallyPoint->y - nearCandidate->y;
											if (cornerToRPDelta.length() < elbowDistanceFar)
											{
												elbowDistanceFar = cornerToRPDelta.length();
												pFarElbow = nearCandidate;
											}
										}



									}

									if (pNearElbow)//did we find a nearest corner?
									{
										m_waypointNodeRobj->Set_Position(Vector3(pNearElbow->x,pNearElbow->y,ctr->z));
										WW3D::Render(*m_waypointNodeRobj,localRinfo); //The little hockey puck
										points[ numPoints ].Set( Vector3( pNearElbow->x, pNearElbow->y, ctr->z ) );
										numPoints++;


										//and for that matter did we find a far side corner?
										if (pFarElbow)//did we find a nearest corner?
										{
											// but let's test the dot of the first elbow against the rally point to find out
											//whethet the rally point wraps around this one, too
											Coord3D firstElbowDelta;
											firstElbowDelta.x = naturalRallyPoint.x - pNearElbow->x;
											firstElbowDelta.y = naturalRallyPoint.y - pNearElbow->y;
											firstElbowDelta.z = 0.0f;
											firstElbowDelta.normalize();

											Coord3D firstToRPDelta;
											firstToRPDelta.x = pNearElbow->x - rallyPoint->x;
											firstToRPDelta.y = pNearElbow->y - rallyPoint->y;
											firstToRPDelta.z = 0.0f;
											firstToRPDelta.normalize();

											dot = firstToRPDelta.x * firstElbowDelta.x + firstToRPDelta.y * firstElbowDelta.y;
											if (dot < 0)// we have a second elbow
											{
												m_waypointNodeRobj->Set_Position(Vector3(pFarElbow->x,pFarElbow->y,ctr->z));
												WW3D::Render(*m_waypointNodeRobj,localRinfo); //The little hockey puck
												points[ numPoints ].Set( Vector3( pFarElbow->x, pFarElbow->y, ctr->z ) );
												numPoints++;
											}
										}

									}

								}

							}
						}

						// Finally draw the line out to the RallyPoint
						points[ numPoints ].Set( Vector3( rallyPoint->x, rallyPoint->y, rallyPoint->z ) );
						numPoints++;

					}
					else
						continue;

					m_waypointNodeRobj->Set_Position(Vector3(naturalRallyPoint.x,naturalRallyPoint.y,naturalRallyPoint.z));
					WW3D::Render(*m_waypointNodeRobj,localRinfo); //The little hockey puck


					m_line->Set_Points( numPoints, points );
					m_line->Render( localRinfo );

				}

			}
		}

	}
}


