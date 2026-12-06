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

// FILE: SquadReinforceUpdate.cpp /////////////////////////////////////////////////////////////////
// Tiberium Project @feature a structure that brings back the dead of its player's squads (see SquadReinforceUpdate.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/SquadReinforceUpdate.h"

#include "Common/GameAudio.h"
#include "Common/GlobalData.h"
#include "Common/Money.h"
#include "Common/Player.h"
#include "Common/TiberiumTest.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "Common/Xfer.h"
#include "GameClient/FXList.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"

#include <algorithm>

namespace
{
	Bool byID( const Object *a, const Object *b )
	{
		return a->getID() < b->getID();
	}

	/// how much farther than a range another object's centre may be and still have its edge within it (the partition
	/// manager searches cells by distance from centre to centre, whatever the distance asked for)
	const Real OTHER_REACH = 150.0f;

	/// the objects the filters allow whose edges come within 'range' of the structure's edge, in no set order
	void objectsInRange( const Object *me, Real range, PartitionFilter **filters, std::vector<Object *> &out )
	{
		const Real reach = range + me->getGeometryInfo().getBoundingCircleRadius() + OTHER_REACH;
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters );
		MemoryPoolObjectHolder hold( iter );
		for( Object *o = iter->first(); o != nullptr; o = iter->next() )
			if( ThePartitionManager->getDistanceSquared( me, o, FROM_BOUNDINGSPHERE_2D ) <= range * range )
				out.push_back( o );
	}

	void playAt( const AudioEventRTS &sound, const Object *obj )
	{
		if( obj == nullptr || sound.getEventName().isEmpty() || TheAudio == nullptr )
			return;
		AudioEventRTS ev = sound;
		ev.setObjectID( obj->getID() );
		TheAudio->addAudioEvent( &ev );
	}

}

//-------------------------------------------------------------------------------------------------
SquadReinforceUpdateModuleData::SquadReinforceUpdateModuleData()
{
	m_radius = 100.0f;
	m_time = LOGICFRAMES_PER_SECOND * 3;
	m_timePercent = 100;
	m_costPercent = 100;
	m_soldiersAtOnce = 1;
	m_maxSquads = 0;
	m_combatDelay = LOGICFRAMES_PER_SECOND * 3;
	m_enemyRadius = 0.0f;
	m_requiresPower = TRUE;
	m_allowAllies = FALSE;
	m_squadKindOf = KINDOFMASK_NONE;
	m_soldierFX = nullptr;
	m_showCost = TRUE;
}

//-------------------------------------------------------------------------------------------------
void SquadReinforceUpdateModuleData::buildFieldParse( MultiIniFieldParse& p )
{
	UpdateModuleData::buildFieldParse( p );
	static const FieldParse dataFieldParse[] =
	{
		{ "ReinforceRadius",						INI::parseReal,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_radius ) },
		{ "ReinforceTime",							INI::parseDurationUnsignedInt,				nullptr, offsetof( SquadReinforceUpdateModuleData, m_time ) },
		{ "TimePercent",								INI::parseInt,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_timePercent ) },
		{ "CostPercent",								INI::parseInt,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_costPercent ) },
		{ "SoldiersAtOnce",							INI::parseInt,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_soldiersAtOnce ) },
		{ "MaxSquads",									INI::parseInt,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_maxSquads ) },
		{ "CombatDelay",								INI::parseDurationUnsignedInt,				nullptr, offsetof( SquadReinforceUpdateModuleData, m_combatDelay ) },
		{ "NoReinforceIfEnemyInRadius",	INI::parseReal,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_enemyRadius ) },
		{ "RequiresPower",							INI::parseBool,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_requiresPower ) },
		{ "RequiredUpgrade",						INI::parseAsciiString,								nullptr, offsetof( SquadReinforceUpdateModuleData, m_requiredUpgrade ) },
		{ "AllowAllies",								INI::parseBool,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_allowAllies ) },
		{ "SquadSides",									INI::parseAsciiStringVectorAppend,		nullptr, offsetof( SquadReinforceUpdateModuleData, m_squadSides ) },
		{ "SquadKindOf",								KindOfMaskType::parseFromINI,					nullptr, offsetof( SquadReinforceUpdateModuleData, m_squadKindOf ) },
		{ "StartSound",									INI::parseAudioEventRTS,							nullptr, offsetof( SquadReinforceUpdateModuleData, m_startSound ) },
		{ "SoldierFX",									INI::parseFXList,											nullptr, offsetof( SquadReinforceUpdateModuleData, m_soldierFX ) },
		{ "DoneSound",									INI::parseAudioEventRTS,							nullptr, offsetof( SquadReinforceUpdateModuleData, m_doneSound ) },
		{ "ShowCost",										INI::parseBool,												nullptr, offsetof( SquadReinforceUpdateModuleData, m_showCost ) },
		{ nullptr, nullptr, nullptr, 0 }
	};
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
SquadReinforceUpdate::SquadReinforceUpdate( Thing *thing, const ModuleData* moduleData ) : UpdateModule( thing, moduleData )
{
	// (the structures spread their looks over the frames by their IDs)
	const UnsignedInt look = squadReinforceLook();
	setWakeFrame( getObject(), UPDATE_SLEEP( 1 + ( (UnsignedInt)getObject()->getID() % look ) ) );
}

//-------------------------------------------------------------------------------------------------
SquadReinforceUpdate::~SquadReinforceUpdate()
{
}

//-------------------------------------------------------------------------------------------------
SquadReinforceUpdate *SquadReinforceUpdate::find( const Object *structure )
{
	static const NameKeyType key = NAMEKEY( "SquadReinforceUpdate" );
	return structure != nullptr ? (SquadReinforceUpdate *)structure->findUpdateModule( key ) : nullptr;
}

//-------------------------------------------------------------------------------------------------
Bool SquadReinforceUpdate::serves( const Object *squad ) const
{
	const SquadReinforceUpdateModuleData *d = getSquadReinforceUpdateModuleData();
	const Object *me = getObject();
	if( squad == nullptr || squad->isEffectivelyDead() || SquadUpdate::getSquadUpdate( squad ) == nullptr )
		return FALSE;
	// its player's own squads; an ally's only where AllowAllies says so (both ways allied); never an enemy's
	const Player *owner = me->getControllingPlayer();
	const Player *whose = squad->getControllingPlayer();
	if( owner == nullptr || whose == nullptr )
		return FALSE;
	if( whose != owner )
	{
		if( !d->m_allowAllies || owner->getRelationship( whose->getDefaultTeam() ) != ALLIES
			|| whose->getRelationship( owner->getDefaultTeam() ) != ALLIES )
			return FALSE;
	}
	// the sides it serves (none listed: its own), and the kinds
	const AsciiString &side = squad->getTemplate()->getDefaultOwningSide();
	if( d->m_squadSides.empty() )
	{
		if( side != me->getTemplate()->getDefaultOwningSide() )
			return FALSE;
	}
	else if( std::find( d->m_squadSides.begin(), d->m_squadSides.end(), side ) == d->m_squadSides.end() )
		return FALSE;
	if( d->m_squadKindOf.any() && !squad->getTemplate()->isKindOfMulti( d->m_squadKindOf, KINDOFMASK_NONE ) )
		return FALSE;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool SquadReinforceUpdate::isEnemyNear() const
{
	const SquadReinforceUpdateModuleData *d = getSquadReinforceUpdateModuleData();
	if( d->m_enemyRadius <= 0.0f )
		return FALSE;
	const Object *me = getObject();
	PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilterAcceptByKindOf canAttack( MAKE_KINDOF_MASK( KINDOF_CAN_ATTACK ), KINDOFMASK_NONE );
	PartitionFilter *filters[] = { &enemies, &alive, &sameMap, &canAttack, nullptr };
	std::vector<Object *> nearby;
	objectsInRange( me, d->m_enemyRadius, filters, nearby );
	for( size_t i = 0; i < nearby.size(); ++i )
	{
		// (one hidden and not found does not give itself away)
		if( nearby[i]->testStatus( OBJECT_STATUS_STEALTHED ) && !nearby[i]->testStatus( OBJECT_STATUS_DETECTED ) )
			continue;
		return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
SquadReinforceStatus SquadReinforceUpdate::getHold() const
{
	const SquadReinforceUpdateModuleData *d = getSquadReinforceUpdateModuleData();
	const Object *me = getObject();
	const Player *owner = me->getControllingPlayer();
	if( d->m_requiredUpgrade.isNotEmpty() )
	{
		const UpgradeTemplate *up = TheUpgradeCenter != nullptr ? TheUpgradeCenter->findUpgrade( d->m_requiredUpgrade ) : nullptr;
		const Bool had = up != nullptr && ( up->getUpgradeType() == UPGRADE_TYPE_PLAYER
			? ( owner != nullptr && owner->hasUpgradeComplete( up ) )
			: me->hasUpgrade( up ) );
		if( !had )
			return REINFORCE_HELD_TECH;
	}
	if( d->m_requiresPower && me->isDisabledByType( DISABLED_UNDERPOWERED ) )
		return REINFORCE_HELD_POWER;
	DisabledMaskType other = me->getDisabledFlags();
	other.set( DISABLED_UNDERPOWERED, FALSE );
	if( other.any() )
		return REINFORCE_HELD_DISABLED;
	if( isEnemyNear() )
		return REINFORCE_HELD_ENEMY;
	return REINFORCE_WORKING;
}

//-------------------------------------------------------------------------------------------------
// its player short of power: the rate production runs at (ThingTemplate::calcTimeToBuild's, GameData's
// LowEnergyPenaltyModifier, MinLowEnergyProductionSpeed and MaxLowEnergyProductionSpeed), in whole percent
//-------------------------------------------------------------------------------------------------
Int SquadReinforceUpdate::getPowerRate() const
{
	const Player *owner = getObject()->getControllingPlayer();
	if( !getSquadReinforceUpdateModuleData()->m_requiresPower || owner == nullptr || owner->getEnergy()->hasSufficientPower() )
		return 100;
	Real supply = owner->getEnergy()->getEnergySupplyRatio();
	if( supply > 1.0f )
		supply = 1.0f;
	Real rate = 1.0f - ( 1.0f - supply ) * TheGlobalData->m_LowEnergyPenaltyModifier;
	rate = max( rate, TheGlobalData->m_MinLowEnergyProductionSpeed );
	if( supply < 1.0f )
		rate = min( rate, TheGlobalData->m_MaxLowEnergyProductionSpeed );
	const Int percent = REAL_TO_INT_FLOOR( rate * 100.0f );
	return percent < 1 ? 1 : ( percent > 100 ? 100 : percent );
}

//-------------------------------------------------------------------------------------------------
Int SquadReinforceUpdate::whereSoldiers( const SquadUpdate *su ) const
{
	Int outside = 0, here = 0, elsewhere = 0;
	for( size_t k = 0; k < su->m_members.size(); ++k )
	{
		const Object *m = su->m_members[k] != INVALID_ID ? TheGameLogic->findObjectByID( su->m_members[k] ) : nullptr;
		if( m == nullptr || m->isEffectivelyDead() )
			continue;
		const Object *in = m->getContainedBy();
		if( in == nullptr )
			++outside;
		else if( in == getObject() )
			++here;
		else
			++elsewhere;
	}
	if( outside > 0 )
		return 1;
	if( here > 0 && elsewhere == 0 )
		return 2;
	return elsewhere > 0 ? 3 : 0;
}

//-------------------------------------------------------------------------------------------------
void SquadReinforceUpdate::note( SquadUpdate *su, SquadReinforceStatus s )
{
	su->m_rfStatus = s;
	su->m_rfStatusFrame = TheGameLogic->getFrame();
}

//-------------------------------------------------------------------------------------------------
Bool SquadReinforceUpdate::bringSoldiers( Object *squad, SquadUpdate *su )
{
	const SquadReinforceUpdateModuleData *d = getSquadReinforceUpdateModuleData();
	Player *payer = squad->getControllingPlayer();
	const Int cost = ( su->getReinforceCost( payer ) * ( d->m_costPercent > 0 ? d->m_costPercent : 0 ) + 50 ) / 100;
	// (its soldiers all inside this structure: the new ones go in with them, while it has room)
	ContainModuleInterface *contain = whereSoldiers( su ) == 2 ? getObject()->getContain() : nullptr;
	const Int lacking = su->getCapacity() - su->getStrength();
	const Int due = min( d->m_soldiersAtOnce > 0 ? d->m_soldiersAtOnce : 1, lacking );
	Int made = 0;
	Bool broke = FALSE;
	while( made < due )
	{
		if( cost > 0 && ( payer == nullptr || (Int)payer->getMoney()->countMoney() < cost ) )
		{
			broke = TRUE;
			break;
		}
		Object *soldier = su->reinforceOne();
		if( soldier == nullptr )
			break;
		if( cost > 0 )
			payer->getMoney()->withdraw( (UnsignedInt)cost );
		++made;
		if( contain != nullptr && contain->isValidContainerFor( soldier, TRUE ) )
			contain->addToContain( soldier );
		// what it shows (the effect for all; the price over the soldier for its player only)
		if( d->m_soldierFX != nullptr )
			FXList::doFXObj( d->m_soldierFX, soldier );
		if( d->m_showCost && cost > 0 && soldier->isLocallyControlled() && TheInGameUI != nullptr && TheGameText != nullptr )
		{
			UnicodeString text;
			text.format( TheGameText->fetch( "GUI:LoseCash" ), cost );
			Coord3D pos = *soldier->getPosition();
			pos.z += 20.0f;
			TheInGameUI->addFloatingText( text, &pos, GameMakeColor( 255, 0, 0, 255 ) );
		}
	}
	if( made == 0 )
	{
		note( su, broke ? REINFORCE_HELD_FUNDS : REINFORCE_WORKING );
		return FALSE;
	}
	// Tiberium Project @feature (the test, 12.16) each refill, by whom (an AI's use of it)
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: refill: player %d's %s gets %d soldiers at its %s (%d of %d)", TheGameLogic->getFrame(),
			payer != nullptr ? (Int)payer->getPlayerIndex() : -1, squad->getTemplate()->getName().str(), made,
			getObject()->getTemplate()->getName().str(), su->getStrength(), su->getCapacity() );
	if( su->getStrength() >= su->getCapacity() )
	{
		// full again: the squad says so as a new one does, and the structure's sound
		playAt( *squad->getTemplate()->getVoiceCreated(), squad );
		playAt( d->m_doneSound, squad );
		su->m_rfBegun = FALSE;
		note( su, REINFORCE_FULL );
	}
	else
		note( su, REINFORCE_WORKING );
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime SquadReinforceUpdate::update()
{
	const UnsignedInt look = squadReinforceLook();
	const SquadReinforceUpdateModuleData *d = getSquadReinforceUpdateModuleData();
	Object *me = getObject();
	if( me->isEffectivelyDead() || me->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || me->testStatus( OBJECT_STATUS_SOLD )
		|| me->testStatus( OBJECT_STATUS_RECONSTRUCTING ) )
		return UPDATE_SLEEP( look );
	const Player *owner = me->getControllingPlayer();
	if( owner == nullptr || !owner->isPlayableSide() )
		return UPDATE_SLEEP( look );

	// the squads it serves by it, by ID (the same order on every machine, and after a load)
	std::vector<Object *> squads;
	{
		PartitionFilterAlive alive;
		PartitionFilter *filters[] = { &alive, nullptr };
		std::vector<Object *> nearby;
		objectsInRange( me, d->m_radius, filters, nearby );
		for( size_t i = 0; i < nearby.size(); ++i )
			if( serves( nearby[i] ) )
				squads.push_back( nearby[i] );
	}
	if( squads.empty() )
		return UPDATE_SLEEP( look );
	std::sort( squads.begin(), squads.end(), byID );

	const UnsignedInt now = TheGameLogic->getFrame();
	const SquadReinforceStatus hold = getHold();
	Int serving = 0;
	// the squads it holds already first (one that came later never takes its place), then the others
	for( Int pass = 0; pass < 2; ++pass )
	{
		for( size_t i = 0; i < squads.size(); ++i )
		{
			Object *squad = squads[i];
			SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
			const ObjectID by = su->getReinforcer();
			const Bool mine = by == me->getID();
			if( ( pass == 0 ) != mine )
				continue;
			if( !su->isReinforceable() || su->getStrength() >= su->getCapacity() )
				continue;
			if( !mine && by != INVALID_ID )
				continue;	// another structure has it
			const Int where = whereSoldiers( su );
			if( where == 0 || where == 3 )
			{
				if( !mine )
					note( su, REINFORCE_HELD_INSIDE );
				continue;
			}
			if( !mine && d->m_maxSquads > 0 && serving >= d->m_maxSquads )
			{
				note( su, REINFORCE_HELD_BUSY );
				continue;
			}

			// held: a new hold starts its next soldier over
			if( !mine )
			{
				su->m_rfBy = me->getID();
				su->m_rfProgress = 0;
				su->m_rfBegun = FALSE;
			}
			su->m_rfTouched = now;
			const UnsignedInt base = su->getReinforceTime( d->m_time );
			const UnsignedInt need = base * (UnsignedInt)( d->m_timePercent > 0 ? d->m_timePercent : 1 ) / 100;
			su->m_rfNeed = need > 0 ? need : 1;
			++serving;

			SquadReinforceStatus why = hold;
			if( why == REINFORCE_WORKING && su->isInCombat( d->m_combatDelay ) )
				why = REINFORCE_HELD_COMBAT;
			if( why != REINFORCE_WORKING )
			{
				note( su, why );	// (paused: its time so far kept)
				continue;
			}
			if( !su->m_rfBegun )
			{
				su->m_rfBegun = TRUE;
				playAt( d->m_startSound, squad );
			}
			// (short of power, it runs as production would: the time it gains a look, in whole frames, at least one)
			const Int rate = getPowerRate();
			UnsignedInt gained = look * (UnsignedInt)rate / 100;
			if( gained == 0 )
				gained = 1;
			const Bool due = su->m_rfProgress >= su->m_rfNeed;	// (held when it was due: it comes as soon as it can)
			if( !due )
				su->m_rfProgress += gained;
			if( su->m_rfProgress < su->m_rfNeed )
			{
				note( su, rate < 100 ? REINFORCE_SLOWED_POWER : REINFORCE_WORKING );
				continue;
			}
			if( bringSoldiers( squad, su ) )
			{
				// (the time past this soldier's counts towards the next, so that the looks' third of a second does not round
				// each soldier's time up; none after a hold)
				const UnsignedInt over = due || su->getStrength() >= su->getCapacity() ? 0 : su->m_rfProgress - su->m_rfNeed;
				su->m_rfProgress = over < su->m_rfNeed ? over : su->m_rfNeed - 1;
			}
			else
				su->m_rfProgress = su->m_rfNeed;
		}
	}
	return UPDATE_SLEEP( look );
}

//-------------------------------------------------------------------------------------------------
void SquadReinforceUpdate::crc( Xfer *xfer )
{
	UpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Version Info:
// 1: Initial version (its squads' state is theirs: SquadUpdate)
//-------------------------------------------------------------------------------------------------
void SquadReinforceUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
	UpdateModule::xfer( xfer );
}

//-------------------------------------------------------------------------------------------------
void SquadReinforceUpdate::loadPostProcess()
{
	UpdateModule::loadPostProcess();
}
