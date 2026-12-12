/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// FILE: FindCoverBehavior.cpp ////////////////////////////////////////////////////////////////////
// Tiberium Project @feature infantry cover (08.24): see the header. Where SAGE's own code was read (C&C4's binary,
// research R24) the addresses are given; the rest is the port's.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/ThingTemplate.h"
#include "Common/TiberiumTest.h"
#include "Common/Xfer.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/AttributeModifier.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/FindCoverBehavior.h"
#include "GameLogic/Module/TiberiumCrystalUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"

namespace
{
	/// a unit's footprint in pathfinding cells, as the pathfinder reckons it (Pathfinder::getRadiusAndCenter): the
	/// cells from -radius to radius round its cell when centred, to radius - 1 when not
	void getFootprint( const Object *obj, Int &radius, Bool &center )
	{
		enum { MAX_RADIUS = 2 };
		Real diameter = 2.0f * obj->getGeometryInfo().getBoundingCircleRadius();
		if( diameter > PATHFIND_CELL_SIZE_F && diameter < 2.0f * PATHFIND_CELL_SIZE_F )
			diameter = 2.0f * PATHFIND_CELL_SIZE_F;
		radius = REAL_TO_INT_FLOOR( diameter / PATHFIND_CELL_SIZE_F + 0.3f );
		if( radius == 0 )
			++radius;
		center = ( radius & 1 ) != 0;
		radius /= 2;
		if( radius > MAX_RADIUS )
		{
			radius = MAX_RADIUS;
			center = TRUE;
		}
	}

	/// what touches a spot's footprint at one cell: a cover object counted and its middle added in
	struct CoverTally
	{
		Int count;
		Real x, y;
		ObjectID last;
	};
	void tallyCover( const FindCoverBehavior *fc, Pathfinder *pf, PathfindLayerEnum layer, Int x, Int y, CoverTally &t )
	{
		const ObjectID id = pf->getCellObstacle( layer, x, y );
		const Object *obj = id != INVALID_ID ? TheGameLogic->findObjectByID( id ) : nullptr;
		if( obj == nullptr || !fc->isCover( obj ) )
			return;
		++t.count;
		t.x += obj->getPosition()->x;
		t.y += obj->getPosition()->y;
		t.last = id;
	}

	/// whether the unit could stand in cover with its footprint round cell (cx, cy) (SAGE's 0x8a3970): every cell of it
	/// passable and held by no other unit, one of them next to an obstacle (the pathfinder's pinched cells: those beside
	/// a structure), a line to it passable, and a cover object in a cell touching its sides (not its corners). The spot,
	/// its facing (away from the middle of the cover objects touching it, 0x8a3ee0) and the last cover object found
	Bool checkSpot( const Object *me, const FindCoverBehavior *fc, Pathfinder *pf, PathfindLayerEnum layer, Int cx, Int cy,
		Int lo, Int hi, Bool center, Bool crusher, LocomotorSurfaceTypeMask surfaces, Coord3D *spot, Real *facing, ObjectID *coverID )
	{
		const ObjectID myID = me->getID();
		Bool nearObstacle = FALSE;
		for( Int x = cx + lo; x <= cx + hi; ++x )
		{
			for( Int y = cy + lo; y <= cy + hi; ++y )
			{
				PathfindCell *cell = pf->getCell( layer, x, y );
				if( cell == nullptr )
					return FALSE;
				const ObjectID goal = cell->getGoalUnit();
				const ObjectID there = cell->getPosUnit();
				if( ( goal != INVALID_ID && goal != myID ) || ( there != INVALID_ID && there != myID ) )
					return FALSE;
				if( !pf->validMovementPosition( crusher, surfaces, cell ) )
					return FALSE;
				if( cell->getPinched() )
					nearObstacle = TRUE;
			}
		}
		if( !nearObstacle )
			return FALSE;

		Coord3D pos;
		pos.x = center ? ( (Real)cx + 0.5f ) * PATHFIND_CELL_SIZE_F : (Real)cx * PATHFIND_CELL_SIZE_F;
		pos.y = center ? ( (Real)cy + 0.5f ) * PATHFIND_CELL_SIZE_F : (Real)cy * PATHFIND_CELL_SIZE_F;
		pos.z = TheTerrainLogic->getLayerHeight( pos.x, pos.y, layer );
		if( !pf->isLinePassable( me, surfaces, layer, *me->getPosition(), pos, FALSE, TRUE ) )
			return FALSE;

		// (SAGE's order: the rows above and below it, then the columns left and right of it)
		CoverTally t;
		t.count = 0;
		t.x = t.y = 0.0f;
		t.last = INVALID_ID;
		for( Int x = cx + lo; x <= cx + hi; ++x )
		{
			tallyCover( fc, pf, layer, x, cy + lo - 1, t );
			tallyCover( fc, pf, layer, x, cy + hi + 1, t );
		}
		for( Int y = cy + lo; y <= cy + hi; ++y )
		{
			tallyCover( fc, pf, layer, cx + lo - 1, y, t );
			tallyCover( fc, pf, layer, cx + hi + 1, y, t );
		}
		if( t.count == 0 )
			return FALSE;
		const Real mx = t.x / (Real)t.count;
		const Real my = t.y / (Real)t.count;
		*spot = pos;
		*facing = WWMath::Atan2( pos.y - my, pos.x - mx );
		*coverID = t.last;
		return TRUE;
	}

	Real distSqr2D( const Coord3D &a, const Coord3D &b )
	{
		const Real dx = a.x - b.x;
		const Real dy = a.y - b.y;
		return dx * dx + dy * dy;
	}
}

//-------------------------------------------------------------------------------------------------
FindCoverBehaviorModuleData::FindCoverBehaviorModuleData()
{
	m_scanRange = 10.0f;
	m_coverModifier = NAMEKEY_INVALID;
	m_coverKindOf = MAKE_KINDOF_MASK( KINDOF_COVER );
	m_forbiddenCoverKindOf.clear();
	m_forbiddenStatus.clear();
}

//-------------------------------------------------------------------------------------------------
/*static*/ void FindCoverBehaviorModuleData::buildFieldParse( MultiIniFieldParse &p )
{
	UpdateModuleData::buildFieldParse( p );
	static const FieldParse dataFieldParse[] =
	{
		{ "CoverScanRange",				INI::parseReal,												nullptr, offsetof( FindCoverBehaviorModuleData, m_scanRange ) },
		{ "CoverModifier",				AttributeModifierStore::parseModifierName,	nullptr, offsetof( FindCoverBehaviorModuleData, m_coverModifier ) },
		{ "CoverKindOf",					KindOfMaskType::parseFromINI,					nullptr, offsetof( FindCoverBehaviorModuleData, m_coverKindOf ) },
		{ "ForbiddenCoverKindOf",	KindOfMaskType::parseFromINI,					nullptr, offsetof( FindCoverBehaviorModuleData, m_forbiddenCoverKindOf ) },
		{ "ForbiddenStatus",			ObjectStatusMaskType::parseFromINI,		nullptr, offsetof( FindCoverBehaviorModuleData, m_forbiddenStatus ) },
		{ nullptr, nullptr, nullptr, 0 }
	};
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
FindCoverBehavior::FindCoverBehavior( Thing *thing, const ModuleData *moduleData ) :
	UpdateModule( thing, moduleData ),
	m_state( COVER_NONE ),
	m_facing( 0.0f ),
	m_coverID( INVALID_ID ),
	m_wasIdle( FALSE ),
	m_nextCoverCheck( 0 )
{
	m_spot.zero();
	m_coverPos.zero();
	setWakeFrame( getObject(), UPDATE_SLEEP_NONE );
}

//-------------------------------------------------------------------------------------------------
FindCoverBehavior::~FindCoverBehavior()
{
}

//-------------------------------------------------------------------------------------------------
/*static*/ FindCoverBehavior *FindCoverBehavior::find( const Object *obj )
{
	static const NameKeyType key = NAMEKEY( "FindCoverBehavior" );
	return obj != nullptr ? (FindCoverBehavior *)obj->findUpdateModule( key ) : nullptr;
}

//-------------------------------------------------------------------------------------------------
/*static*/ Bool FindCoverBehavior::isTakingCover( const Object *obj )
{
	if( obj == nullptr )
		return FALSE;
	if( obj->testStatus( OBJECT_STATUS_IN_COVER ) )
		return TRUE;
	const FindCoverBehavior *fc = find( obj );
	return fc != nullptr && fc->m_state != COVER_NONE;
}

//-------------------------------------------------------------------------------------------------
Bool FindCoverBehavior::isCover( const Object *obj ) const
{
	const FindCoverBehaviorModuleData *d = getFindCoverBehaviorModuleData();
	if( obj == nullptr || obj == getObject() || obj->isEffectivelyDead() )
		return FALSE;
	return obj->isAnyKindOf( d->m_coverKindOf ) && !obj->isAnyKindOf( d->m_forbiddenCoverKindOf );
}

//-------------------------------------------------------------------------------------------------
Bool FindCoverBehavior::mayTakeCover() const
{
	const FindCoverBehaviorModuleData *d = getFindCoverBehaviorModuleData();
	const Object *me = getObject();
	// (SAGE's 0x736390: on the ground layer, not dead; inside a transport or a building it is out of the world)
	if( me->isEffectivelyDead() || me->getContainedBy() != nullptr || me->getLayer() != LAYER_GROUND )
		return FALSE;
	if( d->m_forbiddenStatus.any() && me->getStatusBits().testForAny( d->m_forbiddenStatus ) )
		return FALSE;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool FindCoverBehavior::findCover( Coord3D *spot, Real *facing, ObjectID *coverID ) const
{
	const FindCoverBehaviorModuleData *d = getFindCoverBehaviorModuleData();
	const Object *me = getObject();
	const AIUpdateInterface *ai = me->getAI();
	if( ai == nullptr || TheAI == nullptr || TheAI->pathfinder() == nullptr )
		return FALSE;
	Pathfinder *pf = TheAI->pathfinder();
	const PathfindLayerEnum layer = me->getLayer();
	ICoord2D here;
	pf->worldToCell( me->getPosition(), &here );
	Int radius = 0;
	Bool center = TRUE;
	getFootprint( me, radius, center );
	const Int lo = -radius;
	const Int hi = center ? radius : radius - 1;

	// SAGE's reach (0x8a3d20): CoverScanRange times 0.05, rounded up, in cells past its footprint; holding its position it
	// looks only where it stands
	const Bool holding = ai->hasStances() && ai->getStance() == STANCE_HOLD_POSITION;
	Int reach = 0;
	if( !holding && d->m_scanRange > 0.0f )
	{
		enum { MAX_REACH = 8 };
		reach = (Int)WWMath::Ceil( d->m_scanRange * 0.05f ) + radius;
		if( reach > MAX_REACH )
			reach = MAX_REACH;
	}
	const Bool crusher = me->getCrusherLevel() > 0;
	const LocomotorSurfaceTypeMask surfaces = ai->getLocomotorSet().getValidSurfaces();

	// the nearest by cells squared, the first found of those as near (SAGE's order: by rows, then by columns)
	Int best = 0x7fffffff;
	Bool found = FALSE;
	for( Int dy = -reach; dy <= reach; ++dy )
	{
		for( Int dx = -reach; dx <= reach; ++dx )
		{
			const Int d2 = dx * dx + dy * dy;
			if( d2 >= best )
				continue;
			Coord3D at;
			Real face = 0.0f;
			ObjectID cover = INVALID_ID;
			if( checkSpot( me, this, pf, layer, here.x + dx, here.y + dy, lo, hi, center, crusher, surfaces, &at, &face, &cover ) )
			{
				// Tiberium Project @feature (12.02) no cover where Tiberium hurts the unit (within a crystal's DamageRadius): a
				// saboteur took cover by a hangar in a field and stood there until it died
				if( TiberiumCrystalUpdate::hurtsAt( me, &at ) )
					continue;
				best = d2;
				*spot = at;
				*facing = face;
				*coverID = cover;
				found = TRUE;
			}
		}
	}
	return found;
}

//-------------------------------------------------------------------------------------------------
Bool FindCoverBehavior::lookForCover()
{
	Object *me = getObject();
	AIUpdateInterface *ai = me->getAI();
	Coord3D spot;
	Real facing = 0.0f;
	ObjectID cover = INVALID_ID;
	if( ai == nullptr || !mayTakeCover() || !findCover( &spot, &facing, &cover ) )
		return FALSE;
	m_spot = spot;
	m_facing = facing;
	m_coverID = cover;
	// (already in the spot's cell: it takes cover where it stands; otherwise it walks there, SAGE's move to cover)
	ICoord2D mine, there;
	TheAI->pathfinder()->worldToCell( me->getPosition(), &mine );
	TheAI->pathfinder()->worldToCell( &spot, &there );
	if( mine.x == there.x && mine.y == there.y )
	{
		enterCover();
		return TRUE;
	}
	m_state = COVER_HEADING;
	ai->aiMoveToPosition( &m_spot, CMD_FROM_AI );
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: cover: %s #%u heads for cover by #%u at %.0f %.0f", TheGameLogic->getFrame(),
			me->getTemplate()->getName().str(), (unsigned)me->getID(), (unsigned)m_coverID, m_spot.x, m_spot.y );
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void FindCoverBehavior::enterCover()
{
	// SAGE's 0x7942a0: the status, the modifier for as long as it is in cover, turned to its facing
	const FindCoverBehaviorModuleData *d = getFindCoverBehaviorModuleData();
	Object *me = getObject();
	me->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_IN_COVER ), TRUE );
	const AttributeModifierTemplate *mod = TheAttributeModifierStore != nullptr ? TheAttributeModifierStore->find( d->m_coverModifier ) : nullptr;
	if( mod != nullptr )
		me->applyAttributeModifier( mod, me->getID(), 0 );
	me->setOrientation( m_facing );
	m_coverPos = *me->getPosition();
	m_state = COVER_IN;
	m_nextCoverCheck = TheGameLogic->getFrame() + LOGICFRAMES_PER_SECOND;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: cover: %s #%u takes cover by #%u at %.0f %.0f, facing %.2f", TheGameLogic->getFrame(),
			me->getTemplate()->getName().str(), (unsigned)me->getID(), (unsigned)m_coverID, me->getPosition()->x, me->getPosition()->y, m_facing );
}

//-------------------------------------------------------------------------------------------------
void FindCoverBehavior::leaveCover( const char *why )
{
	const FindCoverBehaviorModuleData *d = getFindCoverBehaviorModuleData();
	Object *me = getObject();
	me->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_IN_COVER ), FALSE );
	const AttributeModifierTemplate *mod = TheAttributeModifierStore != nullptr ? TheAttributeModifierStore->find( d->m_coverModifier ) : nullptr;
	if( mod != nullptr && me->hasAttributeModifier( mod ) )
		me->removeAttributeModifier( mod, me->getID() );
	m_state = COVER_NONE;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: cover: %s #%u leaves cover (%s)", TheGameLogic->getFrame(),
			me->getTemplate()->getName().str(), (unsigned)me->getID(), why );
	m_coverID = INVALID_ID;
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime FindCoverBehavior::update()
{
	Object *me = getObject();
	AIUpdateInterface *ai = me->getAI();
	// (six looks a second while it waits; SAGE acts as the unit's AI goes idle)
	const UnsignedInt look = LOGICFRAMES_PER_SECOND >= 6 ? (UnsignedInt)LOGICFRAMES_PER_SECOND / 6 : 1;
	if( me->isEffectivelyDead() || ai == nullptr )
	{
		if( m_state == COVER_IN )
			leaveCover( "dead" );
		m_state = COVER_NONE;
		return UPDATE_SLEEP_FOREVER;
	}
	const Bool idle = ai->isIdle();

	if( m_state == COVER_IN )
	{
		// it leaves cover as it moves (SAGE: a path move begins, 0x7a5a30; not as it turns to aim), whatever moved it, or as
		// it may no longer take it (put inside something, a forbidden status)
		const char *why = nullptr;
		if( !mayTakeCover() )
			why = "may not now";
		else if( !idle && ai->isHeadingForPosition() )
			why = "moves";
		else if( distSqr2D( *me->getPosition(), m_coverPos ) > 0.25f * PATHFIND_CELL_SIZE_F * 0.25f * PATHFIND_CELL_SIZE_F )
			why = "moved";
		if( why != nullptr )
		{
			leaveCover( why );
			m_wasIdle = idle;
			return UPDATE_SLEEP( look );
		}
		// its cover gone (destroyed, sold, no longer cover): out of it, and it looks again at once (SAGE's 0x7a9cc0, once
		// a second)
		const UnsignedInt now = TheGameLogic->getFrame();
		if( now >= m_nextCoverCheck )
		{
			m_nextCoverCheck = now + LOGICFRAMES_PER_SECOND;
			const Object *cover = TheGameLogic->findObjectByID( m_coverID );
			if( cover == nullptr || !isCover( cover ) )
			{
				leaveCover( "its cover is gone" );
				if( idle )
					lookForCover();
				m_wasIdle = TRUE;
				return UPDATE_SLEEP( m_state == COVER_IN ? 1 : look );
			}
		}
		return UPDATE_SLEEP_NONE;
	}

	if( m_state == COVER_HEADING )
	{
		if( idle )
		{
			// there (SAGE's enter cover: within 20 of the spot, 0x85d110), or it gave up on the way
			m_state = COVER_NONE;
			m_wasIdle = TRUE;
			if( mayTakeCover() && distSqr2D( *me->getPosition(), m_spot ) < 4.0f * PATHFIND_CELL_SIZE_F * PATHFIND_CELL_SIZE_F )
			{
				enterCover();
				return UPDATE_SLEEP_NONE;
			}
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: cover: %s #%u did not reach its cover", TheGameLogic->getFrame(),
					me->getTemplate()->getName().str(), (unsigned)me->getID() );
			m_coverID = INVALID_ID;
			return UPDATE_SLEEP( look );
		}
		// told to do something else on the way (its goal moved off the spot; the pathfinder may shift it a cell or so)
		const Coord3D *goal = ai->getGoalPosition();
		if( goal == nullptr || distSqr2D( *goal, m_spot ) > 4.0f * PATHFIND_CELL_SIZE_F * PATHFIND_CELL_SIZE_F )
		{
			m_state = COVER_NONE;
			m_coverID = INVALID_ID;
		}
		m_wasIdle = FALSE;
		return UPDATE_SLEEP( look );
	}

	// gone idle: it looks for cover; still idle with none found, it looks again each second (SAGE's guard stance comes
	// back to its idle state, and to its look for cover, as it watches for enemies)
	const UnsignedInt now = TheGameLogic->getFrame();
	if( idle && ( !m_wasIdle || now >= m_nextCoverCheck ) )
	{
		m_nextCoverCheck = now + LOGICFRAMES_PER_SECOND;
		lookForCover();
	}
	m_wasIdle = idle;
	return m_state == COVER_IN ? UPDATE_SLEEP_NONE : UPDATE_SLEEP( look );
}

// ------------------------------------------------------------------------------------------------
void FindCoverBehavior::crc( Xfer *xfer )
{
	UpdateModule::crc( xfer );
}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version */
// ------------------------------------------------------------------------------------------------
void FindCoverBehavior::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
	UpdateModule::xfer( xfer );
	xfer->xferInt( &m_state );
	xfer->xferCoord3D( &m_spot );
	xfer->xferReal( &m_facing );
	xfer->xferObjectID( &m_coverID );
	xfer->xferBool( &m_wasIdle );
	xfer->xferUnsignedInt( &m_nextCoverCheck );
	xfer->xferCoord3D( &m_coverPos );
}

// ------------------------------------------------------------------------------------------------
void FindCoverBehavior::loadPostProcess()
{
	UpdateModule::loadPostProcess();
}
