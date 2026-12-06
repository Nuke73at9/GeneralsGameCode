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

// FILE: TiberiumZoneNodeUpdate.cpp ///////////////////////////////////////////////////////////////
// Tiberium Project @feature C&C4's zone node (see TiberiumZoneNodeUpdate.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/TiberiumZoneNodeUpdate.h"

#include "Common/NameKeyGenerator.h"
#include "Common/Player.h"
#include "Common/TiberiumTest.h"
#include "Common/GameUtility.h"	// Tiberium Project (14.03)
#include "Common/PlayerList.h"
#include "Common/Team.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "GameClient/Eva.h"	// Tiberium Project (14.03)
#include "GameClient/FXList.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/ObjectIter.h"
#include "GameLogic/PartitionManager.h"

namespace
{
	const UnsignedInt CHECK_EVERY = 6;

	Bool isPlayable( const Player *player )
	{
		if( player == nullptr || ThePlayerList == nullptr || player == ThePlayerList->getNeutralPlayer() )
			return FALSE;
		// Tiberium Project @bugfix (4/12) a match's players only, as Zero Hour's tech buildings count them: a map's
		// civilians (a computer player of a side no one plays) took hubs with their cars, held them in GDI's look and
		// stood near others so that no player could take them
		if( !player->isPlayableSide() )
			return FALSE;
		return player->getPlayerType() == PLAYER_HUMAN || player->getPlayerType() == PLAYER_COMPUTER;
	}

	/// Tiberium Project (14.03) the player the announcer speaks to (the local one, or the one observed) or its ally
	Bool isSeenAsOurs( const Player *player )
	{
		const Player *viewer = rts::getObservedOrLocalPlayer();
		return player != nullptr && viewer != nullptr
			&& ( player == viewer || viewer->getRelationship( player->getDefaultTeam() ) == ALLIES );
	}

	/// one side: the same player or allies
	Bool sameSide( const Player *a, const Player *b )
	{
		if( a == nullptr || b == nullptr )
			return FALSE;
		return a == b || ( a->getRelationship( b->getDefaultTeam() ) == ALLIES && b->getRelationship( a->getDefaultTeam() ) == ALLIES );
	}

	NameKeyType nodeKey()
	{
		static NameKeyType key = NAMEKEY_INVALID;
		if( key == NAMEKEY_INVALID )
			key = NAMEKEY( "TiberiumZoneNodeUpdate" );
		return key;
	}

	/// Tiberium Project (4/12, 09.08) the objects whose node has a deploy or build radius, kept by the module as it is
	/// made and destroyed (the logic's own order: a few towers a map, looked up for every landing and building place)
	std::vector<const Object *> s_forwardNodes;
}

//-------------------------------------------------------------------------------------------------
TiberiumZoneNodeUpdateModuleData::TiberiumZoneNodeUpdateModuleData()
{
	m_captureRadius = 120.0f;
	m_captureTime = LOGICFRAMES_PER_SECOND * 20;
	m_decaptureTime = LOGICFRAMES_PER_SECOND * 30;
	m_capturerKindOf = MAKE_KINDOF_MASK( KINDOF_INFANTRY );
	m_capturerKindOf.set( KINDOF_VEHICLE );
	m_capturerForbiddenKindOf = MAKE_KINDOF_MASK( KINDOF_AIRCRAFT );
	m_capturerForbiddenStatus.clear();
	m_captureFX = nullptr;
	m_loseFX = nullptr;
	m_claimsZone = TRUE;
	m_deployRadius = 0.0f;
	m_buildRadius = 0.0f;
}

//-------------------------------------------------------------------------------------------------
void TiberiumZoneNodeUpdateModuleData::buildFieldParse( MultiIniFieldParse& p )
{
	static const FieldParse dataFieldParse[] =
	{
		{ "CaptureRadius",						INI::parseReal,									nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_captureRadius ) },
		{ "CaptureTime",							INI::parseDurationUnsignedInt,	nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_captureTime ) },
		{ "DecaptureTime",						INI::parseDurationUnsignedInt,	nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_decaptureTime ) },
		{ "CapturerKindOf",						KindOfMaskType::parseFromINI,		nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_capturerKindOf ) },
		{ "CapturerForbiddenKindOf",	KindOfMaskType::parseFromINI,		nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_capturerForbiddenKindOf ) },
		{ "CapturerForbiddenStatus",	ObjectStatusMaskType::parseFromINI,	nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_capturerForbiddenStatus ) },	// Tiberium Project @feature
		{ "CaptureFX",								INI::parseFXList,								nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_captureFX ) },
		{ "LoseFX",										INI::parseFXList,								nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_loseFX ) },
		{ "ClaimsZone",								INI::parseBool,									nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_claimsZone ) },	// Tiberium Project @feature (4/12)
		{ "DeployRadius",							INI::parseReal,									nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_deployRadius ) },	// Tiberium Project @feature (4/12)
		{ "BuildRadius",							INI::parseReal,									nullptr, offsetof( TiberiumZoneNodeUpdateModuleData, m_buildRadius ) },	// Tiberium Project @feature (4/12)
		{ nullptr, nullptr, nullptr, 0 }
	};
	UpdateModuleData::buildFieldParse( p );
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
TiberiumZoneNodeUpdate::TiberiumZoneNodeUpdate( Thing *thing, const ModuleData* moduleData ) : UpdateModule( thing, moduleData )
{
	m_capturer = -1;
	m_progress = 0;
	setWakeFrame( getObject(), UPDATE_SLEEP( CHECK_EVERY ) );
	const TiberiumZoneNodeUpdateModuleData *d = getTiberiumZoneNodeUpdateModuleData();
	if( d->m_deployRadius > 0.0f || d->m_buildRadius > 0.0f )
		s_forwardNodes.push_back( getObject() );
}

//-------------------------------------------------------------------------------------------------
TiberiumZoneNodeUpdate::~TiberiumZoneNodeUpdate()
{
	for( size_t i = 0; i < s_forwardNodes.size(); ++i )
		if( s_forwardNodes[i] == getObject() )
		{
			s_forwardNodes.erase( s_forwardNodes.begin() + i );
			break;
		}
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumZoneNodeUpdate::isNode( const Object *obj )
{
	return obj != nullptr && obj->findUpdateModule( nodeKey() ) != nullptr;
}

//-------------------------------------------------------------------------------------------------
Real TiberiumZoneNodeUpdate::getCaptureRadius( const Object *obj )
{
	const TiberiumZoneNodeUpdate *node = obj != nullptr ? (const TiberiumZoneNodeUpdate *)obj->findUpdateModule( nodeKey() ) : nullptr;
	return node != nullptr ? node->getTiberiumZoneNodeUpdateModuleData()->m_captureRadius : 0.0f;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumZoneNodeUpdate::getCapture( const Object *obj, Int *playerIndex, Real *fraction, Bool *decapturing )
{
	if( obj == nullptr )
		return FALSE;
	const TiberiumZoneNodeUpdate *node = (const TiberiumZoneNodeUpdate *)obj->findUpdateModule( nodeKey() );
	if( node == nullptr || node->m_capturer < 0 || node->m_progress == 0 )
		return FALSE;
	const TiberiumZoneNodeUpdateModuleData *d = node->getTiberiumZoneNodeUpdateModuleData();
	const Bool held = isPlayable( obj->getControllingPlayer() );
	const UnsignedInt need = max( (UnsignedInt)1, held ? d->m_decaptureTime : d->m_captureTime );
	*playerIndex = node->m_capturer;
	*fraction = min( 1.0f, (Real)node->m_progress / (Real)need );
	*decapturing = held;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Int TiberiumZoneNodeUpdate::getHolderSide( const Player *player )
{
	if( !isPlayable( player ) )
		return -1;
	return ( player->getSide().compareNoCase( "China" ) == 0 || player->getBaseSide().compareNoCase( "China" ) == 0 ) ? 1 : 0;
}

//-------------------------------------------------------------------------------------------------
/** GDI's light while GDI holds it (Zero Hour's China's sides are Nod's), Nod's while Nod does */
void TiberiumZoneNodeUpdate::showHolder()
{
	Object *me = getObject();
	const Int side = getHolderSide( me->getControllingPlayer() );
	ModelConditionFlags clear;
	clear.set( MODELCONDITION_USER_1 );
	clear.set( MODELCONDITION_USER_2 );
	clear.set( MODELCONDITION_CAPTURED );
	ModelConditionFlags set;
	if( side >= 0 )
	{
		set.set( side == 1 ? MODELCONDITION_USER_2 : MODELCONDITION_USER_1 );
		// Tiberium Project @feature (4/12, 09.08) and held by anyone, as Zero Hour's tech buildings show it (C&C4's
		// Uplink Tower: its captured look whoever holds it)
		set.set( MODELCONDITION_CAPTURED );
	}
	me->clearAndSetModelConditionFlags( clear, set );
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumZoneNodeUpdate::claimsZone( const Object *obj )
{
	if( obj == nullptr )
		return FALSE;
	const TiberiumZoneNodeUpdate *node = (const TiberiumZoneNodeUpdate *)obj->findUpdateModule( nodeKey() );
	return node != nullptr && node->getTiberiumZoneNodeUpdateModuleData()->m_claimsZone;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumZoneNodeUpdate::claimsZone( const ThingTemplate *tmpl )
{
	if( tmpl == nullptr )
		return FALSE;
	const ModuleInfo &info = tmpl->getBehaviorModuleInfo();
	for( Int i = 0; i < info.getCount(); ++i )
	{
		if( info.getNthName( i ).compareNoCase( "TiberiumZoneNodeUpdate" ) != 0 )
			continue;
		const TiberiumZoneNodeUpdateModuleData *d = (const TiberiumZoneNodeUpdateModuleData *)info.getNthData( i );
		return d == nullptr || d->m_claimsZone;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
namespace
{
	/// Tiberium Project (4/12, 09.08) the living nodes with a deploy or build radius (C&C4's Uplink Towers), as the
	/// registry below holds them: in the order they were made, so the same on every machine
	void forwardNodes( std::vector<const Object *> *out )
	{
		out->clear();
		for( size_t i = 0; i < s_forwardNodes.size(); ++i )
			if( !s_forwardNodes[i]->isEffectivelyDead() )
				out->push_back( s_forwardNodes[i] );
	}
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumZoneNodeUpdate::isInForwardZone( const Player *player, const Coord3D *pos, Bool building )
{
	if( player == nullptr || pos == nullptr )
		return FALSE;
	std::vector<const Object *> nodes;
	forwardNodes( &nodes );
	for( size_t i = 0; i < nodes.size(); ++i )
	{
		const Object *obj = nodes[i];
		const Player *holder = obj->getControllingPlayer();
		if( !isPlayable( holder ) || !sameSide( holder, player ) )
			continue;
		const TiberiumZoneNodeUpdate *node = (const TiberiumZoneNodeUpdate *)obj->findUpdateModule( nodeKey() );
		const TiberiumZoneNodeUpdateModuleData *d = node->getTiberiumZoneNodeUpdateModuleData();
		const Real r = building ? d->m_buildRadius : d->m_deployRadius;
		const Real dx = pos->x - obj->getPosition()->x, dy = pos->y - obj->getPosition()->y;
		if( r > 0.0f && dx * dx + dy * dy <= r * r )
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumZoneNodeUpdate::getForwardZone( Int k, Coord3D *pos, Real *radius, const Player **holder )
{
	std::vector<const Object *> nodes;
	forwardNodes( &nodes );
	if( k < 0 || k >= (Int)nodes.size() )
		return FALSE;
	const Object *obj = nodes[k];
	const TiberiumZoneNodeUpdate *node = (const TiberiumZoneNodeUpdate *)obj->findUpdateModule( nodeKey() );
	const TiberiumZoneNodeUpdateModuleData *d = node->getTiberiumZoneNodeUpdateModuleData();
	if( pos != nullptr )
		*pos = *obj->getPosition();
	if( radius != nullptr )
		*radius = d->m_deployRadius > 0.0f ? d->m_deployRadius : d->m_buildRadius;
	if( holder != nullptr )
		*holder = isPlayable( obj->getControllingPlayer() ) ? obj->getControllingPlayer() : nullptr;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumZoneNodeUpdate::onCapture( Player * /*oldOwner*/, Player * /*newOwner*/ )
{
	// (its own taking shows the holder too; this is for every other change of holder: the look was left as it was)
	// Tiberium Project @bugfix (4/12 evening) and a taking under way starts over: a holder a script set, say, does not
	// find another's taking half done towards its own loss
	m_progress = 0;
	m_capturer = -1;
	showHolder();
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime TiberiumZoneNodeUpdate::update()
{
	const TiberiumZoneNodeUpdateModuleData *d = getTiberiumZoneNodeUpdateModuleData();
	Object *me = getObject();
	if( me->isEffectivelyDead() )
		return UPDATE_SLEEP_FOREVER;
	Player *holder = me->getControllingPlayer();
	// Tiberium Project @bugfix (4/12 evening) its holder out of the match (defeated, or left): back to nobody's at once.
	// Zero Hour gives a defeated player's tech buildings to nobody (Team::killTeam); a node, which cannot die, stayed the
	// dead player's, and its zone with it, until another side stood by it for its 30 s
	if( holder != nullptr && ThePlayerList != nullptr && holder != ThePlayerList->getNeutralPlayer() && holder->isPlayableSide()
		&& !holder->isPlayerActive() )
	{
		if( d->m_loseFX != nullptr )
			FXList::doFXObj( d->m_loseFX, me );
		me->setTeam( ThePlayerList->getNeutralPlayer()->getDefaultTeam() );
		return UPDATE_SLEEP( CHECK_EVERY );
	}
	const Bool held = isPlayable( holder );

	// who stands near: one side, or both (contested), or nobody
	Player *side = nullptr;
	Bool contested = FALSE;
	Bool capturerNear = FALSE;
	{
		PartitionFilterAlive alive;
		PartitionFilter *filters[] = { &alive, nullptr };
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, d->m_captureRadius, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
		MemoryPoolObjectHolder hold( iter );
		for( Object *other = iter->first(); other != nullptr && !contested; other = iter->next() )
		{
			if( other == me || !other->isAnyKindOf( d->m_capturerKindOf ) || other->isAnyKindOf( d->m_capturerForbiddenKindOf ) )
				continue;
			if( other->isAirborneTarget() || other->isContained() || other->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
				continue;
			// Tiberium Project @feature C&C4's capturers leave out what has any of these (a decoy: CLONED)
			if( other->getStatusBits().testForAny( d->m_capturerForbiddenStatus ) )
				continue;
			Player *p = other->getControllingPlayer();
			if( !isPlayable( p ) )
				continue;
			if( side == nullptr )
				side = p;
			else if( !sameSide( side, p ) )
				contested = TRUE;
			if( p->getPlayerIndex() == m_capturer )
				capturerNear = TRUE;
		}
	}

	if( contested )
		return UPDATE_SLEEP( CHECK_EVERY );

	// nobody taking it (nobody near, or its holder's side): what was done fades
	if( side == nullptr || ( held && sameSide( holder, side ) ) )
	{
		m_progress = m_progress > CHECK_EVERY ? m_progress - CHECK_EVERY : 0;
		if( m_progress == 0 )
			m_capturer = -1;
		return UPDATE_SLEEP( CHECK_EVERY );
	}

	// another side's taking fades before this one's starts
	if( m_capturer >= 0 && !capturerNear )
	{
		const Player *was = ThePlayerList->getNthPlayer( m_capturer );
		if( !sameSide( was, side ) )
		{
			m_progress = m_progress > CHECK_EVERY ? m_progress - CHECK_EVERY : 0;
			if( m_progress == 0 )
				m_capturer = -1;
			return UPDATE_SLEEP( CHECK_EVERY );
		}
		// Tiberium Project @bugfix (4/12 evening) an ally of the one taking it, there without it, takes it on where it was
		// (it went to the one who began it, gone or not)
		m_capturer = side->getPlayerIndex();
	}
	if( m_capturer < 0 )
		m_capturer = side->getPlayerIndex();

	m_progress += CHECK_EVERY;
	const UnsignedInt need = held ? d->m_decaptureTime : d->m_captureTime;
	if( m_progress >= need )
	{
		m_progress = 0;
		if( held )
		{
			// back to nobody's; the side here goes on to take it
			if( d->m_loseFX != nullptr )
				FXList::doFXObj( d->m_loseFX, me );
			// Tiberium Project @feature (14.03) the announcer's "control node lost" for the side that held it (C&C4's
			// ControlPointLost: ControlNodeLost)
			if( isSeenAsOurs( holder ) )
				TheEva->setShouldPlay( EVA_ControlNodeLost );
			// Tiberium Project @feature (the test, 12.16) who takes and loses the nodes (an AI's use of them)
			if( TiberiumTest::isActive() && holder != nullptr )
				TiberiumTest::log( "frame %u: node %s at %.0f %.0f: player %d's, now nobody's", TheGameLogic->getFrame(),
					me->getTemplate()->getName().str(), me->getPosition()->x, me->getPosition()->y, (Int)holder->getPlayerIndex() );
			me->setTeam( ThePlayerList->getNeutralPlayer()->getDefaultTeam() );
		}
		else
		{
			Player *taker = ThePlayerList->getNthPlayer( m_capturer );
			if( taker == nullptr )
				taker = side;
			if( d->m_captureFX != nullptr )
				FXList::doFXObj( d->m_captureFX, me );
			// Tiberium Project @feature (14.03) the announcer's "control node gained" for the side that takes it (C&C4's
			// ControlPointCaptured: ControlNodeGained)
			if( isSeenAsOurs( taker ) )
				TheEva->setShouldPlay( EVA_ControlNodeGained );
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: node %s at %.0f %.0f: taken by player %d", TheGameLogic->getFrame(),
					me->getTemplate()->getName().str(), me->getPosition()->x, me->getPosition()->y, (Int)taker->getPlayerIndex() );
			me->setTeam( taker->getDefaultTeam() );
			m_capturer = -1;
		}
		showHolder();
	}
	return UPDATE_SLEEP( CHECK_EVERY );
}

//-------------------------------------------------------------------------------------------------
void TiberiumZoneNodeUpdate::crc( Xfer *xfer )
{
	UpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version
//-------------------------------------------------------------------------------------------------
void TiberiumZoneNodeUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
	UpdateModule::xfer( xfer );
	xfer->xferInt( &m_capturer );
	xfer->xferUnsignedInt( &m_progress );
}

//-------------------------------------------------------------------------------------------------
void TiberiumZoneNodeUpdate::loadPostProcess()
{
	UpdateModule::loadPostProcess();
}
