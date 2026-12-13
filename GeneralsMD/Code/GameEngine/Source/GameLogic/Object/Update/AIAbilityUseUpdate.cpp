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

// FILE: AIAbilityUseUpdate.cpp ///////////////////////////////////////////////////////////////////
// Tiberium Project @feature the skirmish AI's use of a unit's abilities (see AIAbilityUseUpdate.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/AIAbilityUseUpdate.h"

#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/SpecialPower.h"
#include "Common/TiberiumTest.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/DozerAIUpdate.h"
#include "GameLogic/Module/FireWeaponAbilityUpdate.h"
#include "GameLogic/Module/ModifierAbilityUpdate.h"	// Tiberium Project (07.37)
#include "GameLogic/Module/RadarHackSpecialPower.h"
#include "GameLogic/Module/ReloadAmmoSpecialPower.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SquadUpdate.h"
#include "GameLogic/Module/StoredResourceUpdate.h"
#include "GameLogic/Module/ToggleAbilityUpdate.h"

static const char *const TheAIAbilityHeuristicNames[] =
{
	"IN_COMBAT",
	"AT_VICTIM",
	"TOGGLE",
	"TRANSFORM",
	"SUPER_WEAPON",
	"MINEFIELD",
	"SPEED_BOOST",
	"MANUAL_RELOAD",
	"BURROW",
	"AREA",
	"MOVEMENT",
	"DIG_IN",
	"ANTI_MISSILE",
	"SPOTTER",
	"CHARGE",
	"COMMANDEER",
	"DECOY",
	"GLIDE",
	"TRAP",
	"CAPTURE",
	"LOAD",
	"REPAIR",
	nullptr
};
static_assert(ARRAY_SIZE(TheAIAbilityHeuristicNames) == AI_ABILITY_HEURISTIC_COUNT + 1, "Incorrect array size");

// Tiberium Project (12.02) DIG_IN: what it gets into within this long of digging in is its foxhole; out of it once its
// fight has been over this long (custom: SAGE's squads leave their foxhole by their player's order)
static const UnsignedInt DIG_IN_WAIT = 5 * LOGICFRAMES_PER_SECOND;
static const UnsignedInt DIG_OUT_CALM = 10 * LOGICFRAMES_PER_SECOND;

//-------------------------------------------------------------------------------------------------
/** what a weapon set's weapons can hit (their anti mask), and the longest reach among them */
static Int weaponSetAntiMask( const WeaponTemplateSet *set, Real &reach )
{
	Int mask = 0;
	if( set == nullptr )
		return 0;
	for( Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot )
	{
		const WeaponTemplate *weapon = set->getNth( (WeaponSlotType)slot );
		if( weapon == nullptr )
			continue;
		mask |= weapon->getAntiMask();
		if( weapon->getUnmodifiedAttackRange() > reach )
			reach = weapon->getUnmodifiedAttackRange();
	}
	return mask;
}

//-------------------------------------------------------------------------------------------------
/** TRANSFORM: whether the toggle's other state (the ABILITY_TOGGLED weapon set flipped) suits what is
	near: the nearest enemy, within the longer reach of the two states' weapons, that either state can
	hit decides; one the weapons now can hit keeps the unit as it is */
static Bool otherStateSuits( const Object *me )
{
	WeaponSetFlags other = me->getWeaponSetFlags();
	other.set( WEAPONSET_ABILITY_TOGGLED, me->testWeaponSetFlag( WEAPONSET_ABILITY_TOGGLED ) ? 0 : 1 );
	Real reach = 0.0f;
	const Int now = weaponSetAntiMask( me->getTemplate()->findWeaponTemplateSet( me->getWeaponSetFlags() ), reach );
	const Int then = weaponSetAntiMask( me->getTemplate()->findWeaponTemplateSet( other ), reach );
	if( then == 0 || then == now || reach <= 0.0f )
		return FALSE;
	PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilterStealthedAndUndetected seen( me, FALSE );
	PartitionFilter *filters[] = { &enemies, &alive, &sameMap, &seen, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_BOUNDINGSPHERE_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		const Int need = WeaponSet::getVictimAntiMaskFor( o );
		if( ( now & need ) != 0 )
			return FALSE;
		if( ( then & need ) != 0 )
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature SUPER_WEAPON: what the enemies' things within the superweapon's radius of
	the spot are worth (what they cost) */
static Int valueAround( const Object *me, const Coord3D *pos, Real radius )
{
	PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilter *filters[] = { &enemies, &alive, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( pos, radius, FROM_CENTER_2D, filters );
	MemoryPoolObjectHolder hold( iter );
	Int value = 0;
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( !o->isKindOf( KINDOF_STRUCTURE ) && !o->isKindOf( KINDOF_INFANTRY ) && !o->isKindOf( KINDOF_VEHICLE ) &&
				!o->isKindOf( KINDOF_AIRCRAFT ) )
			continue;
		value += o->getTemplate()->calcCostToBuild( o->getControllingPlayer() );
	}
	return value;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature SUPER_WEAPON: the spot worth most, among each enemy player's things (the
	skirmish AI's own superweapon targeting picks the spot in each), if it is worth the power's MinValue */
static Bool findSuperweaponTarget( const Object *me, const AIAbilityUseUpdateModuleData::Power &power, Coord3D *target )
{
	Player *owner = me->getControllingPlayer();
	if( owner == nullptr || ThePlayerList == nullptr )
		return FALSE;
	Real radius = power.power->getRadiusCursorRadius();
	if( radius < 50.0f )
		radius = 50.0f;
	Int best = -1;
	for( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
	{
		Player *enemy = ThePlayerList->getNthPlayer( i );
		if( enemy == nullptr || enemy == owner || !enemy->isPlayerActive() || enemy->getDefaultTeam() == nullptr ||
				owner->getRelationship( enemy->getDefaultTeam() ) != ENEMIES )
			continue;
		Coord3D pos;
		if( !owner->computeSuperweaponTarget( power.power, &pos, enemy->getPlayerIndex(), radius ) || pos.lengthSqr() <= 0.0f )
			continue;
		const Int value = valueAround( me, &pos, radius );
		if( value > best )
		{
			best = value;
			*target = pos;
		}
	}
	return best >= 0 && best >= power.minValue && best > 0;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) MINEFIELD: the nearest enemy fighting unit on the ground (seen) within the power's
	outer distance of the unit, if it is still no nearer than its inner one: one coming, the mines laid before it */
static Object *findMineTarget( const Object *me, const AIAbilityUseUpdateModuleData::Power &power )
{
	if( power.outerDistance <= 0.0f )
		return nullptr;
	PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilterStealthedAndUndetected seen( me, FALSE );
	PartitionFilter *filters[] = { &enemies, &alive, &sameMap, &seen, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, power.outerDistance, FROM_CENTER_2D, filters,
		ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		// (a fighting unit: not a builder, a harvester or anything unarmed, which the mines would be wasted on)
		if( !( o->isKindOf( KINDOF_INFANTRY ) || o->isKindOf( KINDOF_VEHICLE ) ) || o->isKindOf( KINDOF_STRUCTURE )
				|| o->isAirborneTarget() || o->isContained() || o->isKindOf( KINDOF_DOZER ) || o->isKindOf( KINDOF_HARVESTER )
				|| !o->isAbleToAttack() )
			continue;
		const Coord3D *a = me->getPosition();
		const Coord3D *b = o->getPosition();
		const Real dx = a->x - b->x, dy = a->y - b->y;
		return dx * dx + dy * dy >= power.innerDistance * power.innerDistance ? o : nullptr;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) the toggle the power switches (nullptr: none) */
static ToggleAbilityUpdate *findToggle( Object *me, const SpecialPowerTemplate *power )
{
	static const NameKeyType key = NAMEKEY( "ToggleAbilityUpdate" );
	for( BehaviorModule **m = me->getBehaviorModules(); *m != nullptr; ++m )
	{
		if( (*m)->getModuleNameKey() != key )
			continue;
		ToggleAbilityUpdate *toggle = static_cast<ToggleAbilityUpdate *>( *m );
		if( toggle->friend_getSpecialPowerTemplate() == power )
			return toggle;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) an enemy (seen, on the ground, a unit or a structure) within reach of the unit;
	with a mask, only one that a weapon of that anti mask can hit */
static Bool enemyWithin( const Object *me, Real reach, Int mask )
{
	if( reach <= 0.0f )
		return FALSE;
	PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilterStealthedAndUndetected seen( me, FALSE );
	PartitionFilter *filters[] = { &enemies, &alive, &sameMap, &seen, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_BOUNDINGSPHERE_2D, filters );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( !( o->isKindOf( KINDOF_INFANTRY ) || o->isKindOf( KINDOF_VEHICLE ) || o->isKindOf( KINDOF_STRUCTURE ) )
				|| o->isContained() || o->isEffectivelyDead() )
			continue;
		if( mask != 0 ? ( mask & WeaponSet::getVictimAntiMaskFor( o ) ) != 0 : !o->isAirborneTarget() )
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) ANTI_MISSILE: the nearest enemy missile (what point defences shoot down) flying
	within reach, or an enemy there attacking with a weapon that fires missiles, if any (a missile in flight is
	short-lived, shorter still once shot down: a look a second sees one only now and then) */
static Object *enemyMissileWithin( const Object *me, Real reach )
{
	if( reach <= 0.0f )
		return nullptr;
	PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilter *filters[] = { &enemies, &alive, &sameMap, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( o->isEffectivelyDead() )
			continue;
		if( o->isKindOf( KINDOF_SMALL_MISSILE ) )
			return o;
		if( o->isKindOf( KINDOF_PROJECTILE ) || o->isContained() || o->getAI() == nullptr || !o->getAI()->isAttacking() )
			continue;
		const Weapon *weapon = o->getCurrentWeapon();
		const ThingTemplate *shot = weapon != nullptr ? weapon->getTemplate()->getProjectileTemplate() : nullptr;
		if( shot != nullptr && shot->isKindOf( KINDOF_SMALL_MISSILE ) )
			return o;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) the unit's RadarHackSpecialPower for that power, if it has one */
static const RadarHackSpecialPower *findRadarHack( const Object *me, const SpecialPowerTemplate *power )
{
	static const NameKeyType key = NAMEKEY( "RadarHackSpecialPower" );
	for( BehaviorModule **m = me->getBehaviorModules(); *m != nullptr; ++m )
	{
		if( (*m)->getModuleNameKey() != key )
			continue;
		const RadarHackSpecialPower *hack = static_cast<const RadarHackSpecialPower *>( *m );
		if( hack->getSpecialPowerTemplate() == power )
			return hack;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) the unit's ReloadAmmoSpecialPower for that power, if it has one */
static const ReloadAmmoSpecialPower *findReload( const Object *me, const SpecialPowerTemplate *power )
{
	static const NameKeyType key = NAMEKEY( "ReloadAmmoSpecialPower" );
	for( BehaviorModule **m = me->getBehaviorModules(); *m != nullptr; ++m )
	{
		if( (*m)->getModuleNameKey() != key )
			continue;
		const ReloadAmmoSpecialPower *reload = static_cast<const ReloadAmmoSpecialPower *>( *m );
		if( reload->getSpecialPowerTemplate() == power )
			return reload;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) (the test's log) the unit's clips: the rounds in each, and when it fires next */
static AsciiString clipsOf( const Object *me )
{
	AsciiString all;
	for( Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot )
	{
		const Weapon *weapon = me->getWeaponInWeaponSlot( (WeaponSlotType)slot );
		if( weapon == nullptr || weapon->getClipSize() <= 0 )
			continue;
		AsciiString one;
		one.format( " %c %d/%d to fire at %u", 'A' + slot, (Int)weapon->getRemainingAmmo(), weapon->getClipSize(),
			weapon->getPossibleNextShotFrame() );
		all.concat( one );
	}
	return all;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) MANUAL_RELOAD: a clip the power reloads (its TriggeringWeapon's, else any) that is
	reloading slower than the power would, or out of rounds, or (out of a fight) not full */
static Bool wantsReload( const Object *me, Bool calm, const ReloadAmmoSpecialPower *reload )
{
	const UnsignedInt now = TheGameLogic->getFrame();
	for( Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot )
	{
		const Weapon *weapon = me->getWeaponInWeaponSlot( (WeaponSlotType)slot );
		if( weapon == nullptr || weapon->getClipSize() <= 0 || ( reload != nullptr && !reload->reloads( weapon ) ) )
			continue;
		const WeaponStatus status = weapon->getStatus();
		if( status == RELOADING_CLIP )
		{
			// (a reload due no later than the power's would be is left to finish)
			if( reload == nullptr || weapon->getPossibleNextShotFrame() > now + reload->getWeaponReloadTime() )
				return TRUE;
		}
		else if( status == OUT_OF_AMMO || ( calm && (Int)weapon->getRemainingAmmo() < weapon->getClipSize() ) )
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) AREA: one the power is for: an ally of the unit's in a fight (attacking, or hurt in
	the last 3 s), else an enemy's unit (or, with Structures, an enemy's built structure) */
static Bool areaCounts( const Object *me, const Object *o, const AIAbilityUseUpdateModuleData::Power &power, UnsignedInt now )
{
	if( o == me || o->isEffectivelyDead() || o->isContained() )
		return FALSE;
	if( power.structures )
		return o->isKindOf( KINDOF_STRUCTURE ) && !o->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION );
	if( o->isKindOf( KINDOF_STRUCTURE ) || !( o->isKindOf( KINDOF_INFANTRY ) || o->isKindOf( KINDOF_VEHICLE ) || o->isKindOf( KINDOF_AIRCRAFT ) ) )
		return FALSE;
	if( !power.allies )
		return TRUE;
	const AIUpdateInterface *ai = o->getAI();
	if( ai != nullptr && ai->isAttacking() )
		return TRUE;
	const BodyModuleInterface *body = o->getBodyModule();
	const UnsignedInt *hurt = body != nullptr ? body->getLastDamageTimestamp() : nullptr;
	return hurt != nullptr && *hurt > 0 && now - *hurt < 3 * LOGICFRAMES_PER_SECOND;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) AREA: the spot within the unit's sight with most of those the power is for within its
	radius (the power's cursor's, at least 50), and how many; a power aimed at nothing, about the unit itself */
static Int findAreaSpot( const Object *me, const AIAbilityUseUpdateModuleData::Power &power, Coord3D *spot, Object **target )
{
	const UnsignedInt now = TheGameLogic->getFrame();
	Real radius = power.power->getRadiusCursorRadius();
	if( radius < 50.0f )
		radius = 50.0f;
	const Real reach = max( me->getVisionRange(), radius );
	PartitionFilterRelationship rel( me, power.allies ? PartitionFilterRelationship::ALLOW_ALLIES : PartitionFilterRelationship::ALLOW_ENEMIES );
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilterStealthedAndUndetected seen( me, FALSE );
	PartitionFilter *filters[] = { &rel, &alive, &sameMap, &seen, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	std::vector<Object *> found;
	for( Object *o = iter->first(); o != nullptr && found.size() < 64; o = iter->next() )
		if( areaCounts( me, o, power, now ) )
			found.push_back( o );
	const SpecialPowerType type = power.power->getSpecialPowerType();
	const Real r2 = radius * radius;
	*target = nullptr;
	*spot = *me->getPosition();
	Int best = 0;
	if( type != SPECIAL_ABILITY_AT_LOCATION && type != SPECIAL_ABILITY_AT_OBJECT )
	{
		for( size_t i = 0; i < found.size(); ++i )
		{
			const Real dx = found[i]->getPosition()->x - spot->x, dy = found[i]->getPosition()->y - spot->y;
			if( dx * dx + dy * dy <= r2 )
				++best;
		}
		return best;
	}
	for( size_t i = 0; i < found.size(); ++i )
	{
		Int n = 0;
		for( size_t j = 0; j < found.size(); ++j )
		{
			const Real dx = found[i]->getPosition()->x - found[j]->getPosition()->x, dy = found[i]->getPosition()->y - found[j]->getPosition()->y;
			if( dx * dx + dy * dy <= r2 )
				++n;
		}
		if( n > best )
		{
			best = n;
			*spot = *found[i]->getPosition();
			*target = found[i];
		}
	}
	return best;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) an object of the AI's in a fight: attacking, or hurt within that many frames */
static Bool inFight( const Object *obj, UnsignedInt now, UnsignedInt within )
{
	const AIUpdateInterface *ai = obj->getAI();
	if( ai != nullptr && ai->isAttacking() )
		return TRUE;
	const BodyModuleInterface *body = obj->getBodyModule();
	const UnsignedInt *hurt = body != nullptr ? body->getLastDamageTimestamp() : nullptr;
	return hurt != nullptr && *hurt > 0 && now - *hurt < within;
}

struct SpotterSearch
{
	const FireWeaponAbilityUpdate *fire;
	std::vector<Object *> found;
};

static void collectSpotter( Object *obj, void *data )
{
	SpotterSearch *search = (SpotterSearch *)data;
	if( search->found.size() < 16 && !obj->isEffectivelyDead() && search->fire->isSpotter( obj ) )
		search->found.push_back( obj );
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) SPOTTER: the enemy worth most within Radius of a spotter of the unit's own that the unit
	does not see itself (what it sees is for its own weapons), one the ability takes there (its spotter's or reflector's
	reach); a spot is worth what stands within the power's radius of it, an object what it costs */
static Object *findSpottedTarget( Object *me, const AIAbilityUseUpdateModuleData::Power &power, const FireWeaponAbilityUpdate *fire, Coord3D *spot )
{
	Player *owner = me->getControllingPlayer();
	if( owner == nullptr )
		return nullptr;
	SpotterSearch search;
	search.fire = fire;
	owner->iterateObjects( collectSpotter, &search );
	const Real radius = power.radius > 0.0f ? min( power.radius, fire->getSpotterReach() ) : fire->getSpotterReach();
	const SpecialPowerType type = power.power->getSpecialPowerType();
	Real area = power.power->getRadiusCursorRadius();
	if( area < 50.0f )
		area = 50.0f;
	const Real sight = me->getVisionRange();
	Object *best = nullptr;
	Int bestWorth = 0;
	for( size_t s = 0; s < search.found.size(); ++s )
	{
		PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
		PartitionFilterAlive alive;
		PartitionFilterSameMapStatus sameMap( me );
		PartitionFilterStealthedAndUndetected seen( me, FALSE );
		PartitionFilter *filters[] = { &enemies, &alive, &sameMap, &seen, nullptr };
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( search.found[s], radius, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
		MemoryPoolObjectHolder hold( iter );
		for( Object *o = iter->first(); o != nullptr; o = iter->next() )
		{
			if( !( o->isKindOf( KINDOF_INFANTRY ) || o->isKindOf( KINDOF_VEHICLE ) || o->isKindOf( KINDOF_STRUCTURE ) )
					|| o->isKindOf( KINDOF_UNATTACKABLE ) || o->isAirborneTarget() || o->isContained() || o->isEffectivelyDead() )
				continue;
			if( ThePartitionManager->getDistanceSquared( me, o, FROM_CENTER_2D ) <= sight * sight )
				continue;
			Int worth = o->getTemplate()->calcCostToBuild( o->getControllingPlayer() );
			if( type == SPECIAL_ABILITY_AT_LOCATION )
			{
				// (what the shot's blast would take in about it, itself too: about its position, not about it)
				PartitionFilterRelationship enemies2( me, PartitionFilterRelationship::ALLOW_ENEMIES );
				PartitionFilterAlive alive2;
				PartitionFilter *filters2[] = { &enemies2, &alive2, nullptr };
				ObjectIterator *around = ThePartitionManager->iterateObjectsInRange( o->getPosition(), area, FROM_CENTER_2D, filters2 );
				MemoryPoolObjectHolder holdAround( around );
				worth = 0;
				for( Object *n = around->first(); n != nullptr; n = around->next() )
					if( ( n->isKindOf( KINDOF_INFANTRY ) || n->isKindOf( KINDOF_VEHICLE ) || n->isKindOf( KINDOF_STRUCTURE ) ) && !n->isAirborneTarget() )
						worth += n->getTemplate()->calcCostToBuild( n->getControllingPlayer() );
			}
			if( worth <= bestWorth )
				continue;
			if( fire->refusesSpecialPower( power.power, type == SPECIAL_ABILITY_AT_OBJECT ? o : nullptr,
					type == SPECIAL_ABILITY_AT_LOCATION ? o->getPosition() : nullptr ) )
				continue;
			best = o;
			bestWorth = worth;
		}
	}
	if( best != nullptr )
		*spot = *best->getPosition();
	return best;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) CHARGE: a defence of the unit's own the ability may be aimed at (AllowedTarget), in a
	fight, within reach (from the unit's edge to its): the nearest */
static Object *findChargeTarget( Object *me, const AIAbilityUseUpdateModuleData::Power &power, const FireWeaponAbilityUpdate *fire, UnsignedInt now,
	Real reach )
{
	PartitionFilterRelationship allies( me, PartitionFilterRelationship::ALLOW_ALLIES );
	PartitionFilterAlive alive;
	PartitionFilter *filters[] = { &allies, &alive, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_BOUNDINGSPHERE_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( o == me || o->getControllingPlayer() != me->getControllingPlayer() || o->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			continue;
		if( !fire->allowsTarget( o ) || !inFight( o, now, 3 * LOGICFRAMES_PER_SECOND ) )
			continue;
		if( fire->refusesSpecialPower( power.power, o, nullptr ) )
			continue;
		return o;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) COMMANDEER: the nearest of the unit's own vehicles within its sight that the ability
	takes over (its TargetUpgrade: one whose upgrade the unit lacks), not one in a fight */
static Object *findCommandeerTarget( Object *me, const AIAbilityUseUpdateModuleData::Power &power, const FireWeaponAbilityUpdate *fire, UnsignedInt now )
{
	PartitionFilterRelationship allies( me, PartitionFilterRelationship::ALLOW_ALLIES );
	PartitionFilterAlive alive;
	PartitionFilter *filters[] = { &allies, &alive, nullptr };
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, me->getVisionRange(), FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( o == me || o->getControllingPlayer() != me->getControllingPlayer() || o->isContained() || o->isEffectivelyDead()
				|| o->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || inFight( o, now, 3 * LOGICFRAMES_PER_SECOND ) )
			continue;
		if( fire->refusesSpecialPower( power.power, o, nullptr ) )
			continue;
		return o;
	}
	return nullptr;
}

// Tiberium Project (12.02) TRAP: how far a saboteur looks for a building to trap, without a Range of its own; and how near an
// enemy may be to it (custom: Kane's Wrath's AI names the trap SPECIAL_POWER_CAPTURE_BUILDING, its choice of building is not in
// its data)
static const Real TRAP_RANGE = 1500.0f;
static const Real TRAP_SAFE = 600.0f;

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) TRAP: the nearest building within reach that no side of its own holds (nobody's or an
	enemy's), that the trap takes (a tech building, or a building one may garrison) and none has trapped yet, with no enemy
	within TRAP_SAFE of it, not one it went to before and could not trap (refused); never a bridge or a husk */
static Object *findTrapTarget( Object *me, const AIAbilityUseUpdateModuleData::Power &power, const FireWeaponAbilityUpdate *fire,
	const ObjectID *refused, Int refusedCount )
{
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilter *filters[] = { &alive, &sameMap, nullptr };
	const Real reach = power.range > 0.0f ? power.range : TRAP_RANGE;
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( !o->isKindOf( KINDOF_STRUCTURE ) || o->isKindOf( KINDOF_BRIDGE ) || o->isKindOf( KINDOF_BRIDGE_TOWER )
				|| o->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || o->testStatus( OBJECT_STATUS_BOOBY_TRAPPED ) )
			continue;
		if( me->getRelationship( o ) == ALLIES )
			continue;
		Bool before = FALSE;
		for( Int i = 0; i < refusedCount && !before; ++i )
			before = refused[i] == o->getID();
		if( before )
			continue;
		const ContainModuleInterface *contain = o->getContain();
		if( !o->isKindOf( KINDOF_TECH_BUILDING ) && ( contain == nullptr || !contain->isGarrisonable() ) )
			continue;
		if( fire->refusesSpecialPower( power.power, o, nullptr ) )
			continue;
		// (an enemy near it: a trap there would be a walk into a fight)
		PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
		PartitionFilterAlive alive2;
		PartitionFilter *filters2[] = { &enemies, &alive2, nullptr };
		ObjectIterator *around = ThePartitionManager->iterateObjectsInRange( o, TRAP_SAFE, FROM_CENTER_2D, filters2 );
		MemoryPoolObjectHolder hold2( around );
		Bool danger = FALSE;
		for( Object *e = around->first(); e != nullptr && !danger; e = around->next() )
			danger = e != o && !e->isKindOf( KINDOF_STRUCTURE ) && e->isAbleToAttack();
		if( danger )
			continue;
		return o;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) TOGGLE's Passengers (C&C4's CONTAINED_UNIT_RANGE deploy, the Reckoner): whether the unit's
	riders fight, one of them at a victim or an enemy within percent of their weapons' widest reach of the unit; any: whether
	it holds any */
static Bool ridersFight( const Object *me, Int percent, Bool *any )
{
	const ContainModuleInterface *contain = me->getContain();
	const ContainedItemsList *items = contain != nullptr ? contain->getContainedItemsList() : nullptr;
	*any = items != nullptr && contain->getContainCount() > 0;
	if( !*any )
		return FALSE;
	Real reach = 0.0f;
	for( ContainedItemsList::const_iterator it = items->begin(); it != items->end(); ++it )
	{
		const Object *rider = *it;
		if( rider == nullptr || rider->isEffectivelyDead() )
			continue;
		const AIUpdateInterface *riderAI = rider->getAI();
		const Object *riderVictim = riderAI != nullptr && riderAI->isAttacking() ? riderAI->getCurrentVictim() : nullptr;
		if( riderVictim != nullptr && !riderVictim->isEffectivelyDead() )
			return TRUE;
		const Weapon *weapon = rider->getCurrentWeapon();
		if( weapon != nullptr )
			reach = max( reach, weapon->getAttackRange( rider ) );
	}
	return enemyWithin( me, reach * (Real)percent / 100.0f, 0 );
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) whether the unit has an errand of its own (an engineer's CAPTURE, a saboteur's TRAP):
	not one a transport calls in */
static Bool hasOwnErrand( const Object *obj )
{
	static const NameKeyType abilityKey = NAMEKEY( "AIAbilityUseUpdate" );
	const AIAbilityUseUpdate *abilities = (const AIAbilityUseUpdate *)obj->findUpdateModule( abilityKey );
	return abilities != nullptr && abilities->hasErrand();
}

// Tiberium Project (12.02) REPAIR: below this share of its health a vehicle is worth the repair, and the one under repair keeps it
// until it is back above the second (custom: Kane's Wrath's data gives the repair APC no hint; without the second the drone
// went back and forth between two vehicles as hurt as each other)
static const Real REPAIR_BELOW = 0.75f;
static const Real REPAIR_UNTIL = 0.95f;

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) REPAIR: the vehicle under repair (current) while it is within reach (Range, else its sight)
	and below REPAIR_UNTIL of its health; else the most hurt of the unit's side's vehicles within reach, below REPAIR_BELOW of its
	health, the nearest of those as hurt; not the unit itself, not one inside something */
static Object *findRepairTarget( Object *me, const AIAbilityUseUpdateModuleData::Power &power, ObjectID current )
{
	PartitionFilterRelationship allies( me, PartitionFilterRelationship::ALLOW_ALLIES );
	PartitionFilterAlive alive;
	PartitionFilter *filters[] = { &allies, &alive, nullptr };
	const Real reach = power.range > 0.0f ? power.range : me->getVisionRange();
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	Object *best = nullptr;
	Real bestShare = REPAIR_BELOW;
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( o == me || o->getControllingPlayer() != me->getControllingPlayer() || !o->isKindOf( KINDOF_VEHICLE ) || o->isContained()
				|| o->isAirborneTarget() )
			continue;
		const BodyModuleInterface *body = o->getBodyModule();
		if( body == nullptr || body->getMaxHealth() <= 0.0f )
			continue;
		const Real share = body->getHealth() / body->getMaxHealth();
		if( o->getID() == current && share < REPAIR_UNTIL )
			return o;
		if( share < bestShare )
		{
			bestShare = share;
			best = o;
		}
	}
	return best;
}

// Tiberium Project (12.02) LOAD: how near a transport's riders must be, without a Range of its own (custom: C&C4's AI fills
// transports for its attacks, its rules are in its binary)
static const Real LOAD_RANGE = 300.0f;

// Tiberium Project (12.02) CAPTURE: how far an engineer looks, without a Range of its own; how near an armed enemy may be to
// what it takes (custom: C&C4's and Kane's Wrath's AI name the capture, their choice of what is not in their data)
static const Real CAPTURE_RANGE = 1500.0f;
static const Real CAPTURE_SAFE = 450.0f;

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) CAPTURE: the nearest within reach that an engineer's way in (EngineerContain) lets the
	unit into now: a husk, anyone's (Husks), a building no side of its own holds (Structures), with no armed enemy within
	CAPTURE_SAFE of it (it among them), not one it went to before and could not reach (refused) */
static Object *findCaptureTarget( Object *me, const AIAbilityUseUpdateModuleData::Power &power, const ObjectID *refused,
	Int refusedCount )
{
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilter *filters[] = { &alive, &sameMap, nullptr };
	const Real reach = power.range > 0.0f ? power.range : CAPTURE_RANGE;
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( o == me || o->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			continue;
		// (a husk anyone's, its side's own raised anew too; a building an enemy's or no one's)
		const Bool husk = o->isKindOf( KINDOF_HULK );
		if( husk ? !power.husks : ( !power.structures || !o->isKindOf( KINDOF_STRUCTURE ) || me->getRelationship( o ) == ALLIES ) )
			continue;
		ContainModuleInterface *contain = o->getContain();
		if( contain == nullptr || !contain->isEngineerContain() || !contain->isValidContainerFor( me, TRUE ) )
			continue;
		Bool before = FALSE;
		for( Int i = 0; i < refusedCount && !before; ++i )
			before = refused[i] == o->getID();
		if( before )
			continue;
		// (an armed enemy near it, it too: the engineer would walk into a fight)
		PartitionFilterRelationship enemies( me, PartitionFilterRelationship::ALLOW_ENEMIES );
		PartitionFilterAlive alive2;
		PartitionFilter *filters2[] = { &enemies, &alive2, nullptr };
		ObjectIterator *around = ThePartitionManager->iterateObjectsInRange( o, CAPTURE_SAFE, FROM_CENTER_2D, filters2 );
		MemoryPoolObjectHolder hold2( around );
		Bool danger = FALSE;
		for( Object *e = around->first(); e != nullptr && !danger; e = around->next() )
			danger = !e->isKindOf( KINDOF_HULK ) && e->isAbleToAttack() && !e->isDisabled();
		if( danger )
			continue;
		return o;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Power = SpecialPowerTemplate Heuristic [MinCharge:<percent>] [MinValue:<cost>]
	(Tiberium Project, 12.16: MINEFIELD's [Inner:<distance>] [Outer:<distance>] [AtCaster:<yes|no>]) */
void AIAbilityUseUpdateModuleData::parsePower( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	AIAbilityUseUpdateModuleData *self = (AIAbilityUseUpdateModuleData *)instance;
	Power power;
	power.power = nullptr;
	power.minCharge = 0;
	power.minValue = 0;
	power.innerDistance = 0.0f;
	power.outerDistance = 0.0f;
	power.atCaster = FALSE;
	power.reach = 0.0f;
	power.victim = TRUE;
	power.hurt = 0.0f;
	power.allies = FALSE;
	power.structures = FALSE;
	power.minTargets = 1;
	power.minDistance = 0.0f;
	power.range = 0.0f;
	power.radius = 0.0f;
	power.husks = TRUE;
	power.passengers = 0;
	INI::parseSpecialPowerTemplate( ini, nullptr, &power.power, nullptr );
	power.heuristic = (AIAbilityHeuristic)INI::scanIndexList( ini->getNextToken(), TheAIAbilityHeuristicNames );
	// Tiberium Project @feature its charge and worth
	for( const char *key = ini->getNextTokenOrNull( ini->getSepsColon() ); key != nullptr;
			key = ini->getNextTokenOrNull( ini->getSepsColon() ) )
	{
		const char *value = ini->getNextToken( ini->getSepsColon() );
		if( stricmp( key, "MinCharge" ) == 0 )
			power.minCharge = INI::scanInt( value );
		else if( stricmp( key, "MinValue" ) == 0 )
			power.minValue = INI::scanInt( value );
		else if( stricmp( key, "Inner" ) == 0 )		// Tiberium Project (12.16) MINEFIELD's
			power.innerDistance = INI::scanReal( value );
		else if( stricmp( key, "Outer" ) == 0 )
			power.outerDistance = INI::scanReal( value );
		else if( stricmp( key, "AtCaster" ) == 0 )
			power.atCaster = INI::scanBool( value );
		else if( stricmp( key, "Reach" ) == 0 )		// Tiberium Project (12.02) TOGGLE's
			power.reach = INI::scanReal( value );
		else if( stricmp( key, "MinimumCutoff" ) == 0 )		// Tiberium Project (12.02) MOVEMENT's, GLIDE's
			power.minDistance = INI::scanReal( value );
		else if( stricmp( key, "Range" ) == 0 )
			power.range = INI::scanReal( value );
		else if( stricmp( key, "Victim" ) == 0 )
			power.victim = INI::scanBool( value );
		else if( stricmp( key, "SelfDefense" ) == 0 )
			power.hurt = INI::scanReal( value );
		else if( stricmp( key, "Allies" ) == 0 )		// Tiberium Project (12.02) AREA's
			power.allies = INI::scanBool( value );
		else if( stricmp( key, "Structures" ) == 0 )
			power.structures = INI::scanBool( value );
		else if( stricmp( key, "MinTargets" ) == 0 )
			power.minTargets = INI::scanInt( value );
		else if( stricmp( key, "Radius" ) == 0 )		// Tiberium Project (12.02) SPOTTER's
			power.radius = INI::scanReal( value );
		else if( stricmp( key, "Husks" ) == 0 )		// Tiberium Project (12.02) CAPTURE's
			power.husks = INI::scanBool( value );
		else if( stricmp( key, "Passengers" ) == 0 )		// Tiberium Project (12.02) TOGGLE's
			power.passengers = INI::scanInt( value );
		else
		{
			DEBUG_CRASH(( "AIAbilityUseUpdate: unknown Power field %s", key ));
			throw INI_INVALID_DATA;
		}
	}
	// (Tiberium Project, 12.02: CAPTURE and LOAD have no power, Power = None: a way in is a container's)
	if( ( power.power != nullptr || power.heuristic == AI_ABILITY_CAPTURE || power.heuristic == AI_ABILITY_LOAD )
			&& self->m_powers.size() < 32 )
		self->m_powers.push_back( power );
}

//-------------------------------------------------------------------------------------------------
void AIAbilityUseUpdateModuleData::buildFieldParse( MultiIniFieldParse& p )
{
	UpdateModuleData::buildFieldParse( p );
	static const FieldParse dataFieldParse[] =
	{
		{ "Power",			parsePower,											nullptr, 0 },
		{ "ScanDelay",	INI::parseDurationUnsignedInt,	nullptr, offsetof( AIAbilityUseUpdateModuleData, m_scanDelay ) },
		{ "CalmTime",		INI::parseDurationUnsignedInt,	nullptr, offsetof( AIAbilityUseUpdateModuleData, m_calmTime ) },
		{ nullptr, nullptr, nullptr, 0 }
	};
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
AIAbilityUseUpdate::AIAbilityUseUpdate( Thing *thing, const ModuleData* moduleData ) : UpdateModule( thing, moduleData )
{
	m_lastFightFrame = 0;
	m_toggledMask = 0;
	m_hurtFrom = 0;
	m_hurtHealth = 0.0f;
	m_hurtLost = 0.0f;
	m_dugFrame = 0;
	m_dugInto = INVALID_ID;
	m_chargeFightFrame = 0;
	m_glideGoal.zero();
	m_hasGlideGoal = FALSE;
	m_trapTarget = INVALID_ID;
	m_captureTarget = INVALID_ID;
	for( Int i = 0; i < (Int)ARRAY_SIZE( m_refused ); ++i )
		m_refused[i] = INVALID_ID;
	m_refusedNext = 0;
	m_repairTarget = INVALID_ID;
	setWakeFrame( getObject(), UPDATE_SLEEP( getAIAbilityUseUpdateModuleData()->m_scanDelay ) );
}

//-------------------------------------------------------------------------------------------------
AIAbilityUseUpdate::~AIAbilityUseUpdate()
{
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (07.37) whether the unit's ability for the power is under way (on its way to its target, or
	* using it): the two abilities that start their power themselves where it waits for them */
//-------------------------------------------------------------------------------------------------
static Bool abilityUnderWay( Object *me, const SpecialPowerTemplate *power )
{
	const FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power );
	if( fire != nullptr && fire->isActive() )
		return TRUE;
	const ModifierAbilityUpdate *modifier = ModifierAbilityUpdate::findFor( me, power );
	return modifier != nullptr && modifier->isActive();
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime AIAbilityUseUpdate::update()
{
	const AIAbilityUseUpdateModuleData *data = getAIAbilityUseUpdateModuleData();
	const UnsignedInt delay = data->m_scanDelay > 0 ? data->m_scanDelay : 1;
	Object *me = getObject();
	const Player *owner = me->getControllingPlayer();
	AIUpdateInterface *ai = me->getAI();
	if( owner == nullptr || owner->getPlayerType() != PLAYER_COMPUTER || ai == nullptr || me->isEffectivelyDead() )
		return UPDATE_SLEEP( delay * 5 );	// (it may change hands)
	if( me->isDisabled() || me->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
		return UPDATE_SLEEP( delay );

	// fighting: attacking something alive within reach of a weapon
	const UnsignedInt now = TheGameLogic->getFrame();
	Object *victim = ai->isAttacking() ? ai->getCurrentVictim() : nullptr;
	if( victim != nullptr && victim->isEffectivelyDead() )
		victim = nullptr;
	if( victim != nullptr )
	{
		const Weapon *weapon = me->getCurrentWeapon();
		const Real reach = weapon != nullptr ? weapon->getAttackRange( me ) + me->getGeometryInfo().getBoundingCircleRadius() : 0.0f;
		const Coord3D *a = me->getPosition();
		const Coord3D *b = victim->getPosition();
		const Real dx = a->x - b->x, dy = a->y - b->y;
		if( weapon == nullptr || dx * dx + dy * dy > sqr( reach + victim->getGeometryInfo().getBoundingCircleRadius() ) )
			victim = nullptr;
	}
	// Tiberium Project @feature (12.02) TOGGLE's Reach (a unit with no weapons of its own): an enemy that near is a fight
	Bool enemyNear = FALSE;
	for( size_t i = 0; i < data->m_powers.size() && !enemyNear; ++i )
		if( data->m_powers[i].heuristic == AI_ABILITY_TOGGLE && data->m_powers[i].reach > 0.0f )
			enemyNear = enemyWithin( me, data->m_powers[i].reach, 0 );
	// Tiberium Project @feature (12.02) ANTI_MISSILE's Reach: an enemy missile flying that near, or an enemy there firing them
	Object *missile = nullptr;
	for( size_t i = 0; i < data->m_powers.size() && missile == nullptr; ++i )
		if( data->m_powers[i].heuristic == AI_ABILITY_ANTI_MISSILE )
			missile = enemyMissileWithin( me, data->m_powers[i].reach );
	// Tiberium Project @feature (12.02) TOGGLE's Passengers: its riders' fight (the Reckoner's)
	Bool ridersFighting = FALSE;
	Bool ridersIn = FALSE;
	for( size_t i = 0; i < data->m_powers.size() && !ridersFighting; ++i )
		if( data->m_powers[i].heuristic == AI_ABILITY_TOGGLE && data->m_powers[i].passengers > 0 )
			ridersFighting = ridersFight( me, data->m_powers[i].passengers, &ridersIn );
	if( victim != nullptr || enemyNear || missile != nullptr || ridersFighting )
		m_lastFightFrame = now;
	const Bool calm = victim == nullptr && !enemyNear && missile == nullptr && !ridersFighting && now - m_lastFightFrame > data->m_calmTime;
	// Tiberium Project @feature (12.02) TOGGLE's SelfDefense: the share of its health it lost over the last 2 s (C&C4's self-defence
	// look-behind and look-ahead, both 2 s on the Kodiak)
	for( size_t i = 0; i < data->m_powers.size(); ++i )
	{
		const BodyModuleInterface *body = me->getBodyModule();
		if( data->m_powers[i].heuristic != AI_ABILITY_TOGGLE || data->m_powers[i].hurt <= 0.0f || body == nullptr || body->getMaxHealth() <= 0.0f )
			continue;
		if( m_hurtFrom == 0 || now < m_hurtFrom )
		{
			m_hurtFrom = now;
			m_hurtHealth = body->getHealth();
		}
		else if( now - m_hurtFrom >= 2 * LOGICFRAMES_PER_SECOND )
		{
			m_hurtLost = max( 0.0f, m_hurtHealth - body->getHealth() ) / body->getMaxHealth();
			m_hurtFrom = now;
			m_hurtHealth = body->getHealth();
		}
		break;
	}

	for( size_t i = 0; i < data->m_powers.size(); ++i )
	{
		const AIAbilityUseUpdateModuleData::Power &power = data->m_powers[i];
		SpecialPowerModuleInterface *module = me->getSpecialPowerModule( power.power );
		// Tiberium Project @feature (12.02) DIG_IN: a dig-in that came to nothing forgotten (out again, the skirmish AI's
		// checkFoxhole takes it out: a unit inside a building is not updated)
		if( power.heuristic == AI_ABILITY_DIG_IN && m_dugFrame != 0 && me->getContainedBy() == nullptr
				&& now - m_dugFrame > DIG_IN_WAIT )
		{
			m_dugFrame = 0;
			m_dugInto = INVALID_ID;
		}
		// Tiberium Project @feature (12.02) CHARGE: a charge under way given up once the defence's fight has been over for
		// CalmTime (its power is recharging meanwhile)
		if( power.heuristic == AI_ABILITY_CHARGE )
		{
			FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power.power );
			Object *charged = fire != nullptr ? TheGameLogic->findObjectByID( fire->getCurrentTargetID() ) : nullptr;
			if( charged != nullptr )
			{
				if( inFight( charged, now, 3 * LOGICFRAMES_PER_SECOND ) || m_chargeFightFrame == 0 )
					m_chargeFightFrame = now;
				else if( now - m_chargeFightFrame > data->m_calmTime )
				{
					if( TiberiumTest::isActive() )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s stops charging its %s, its fight over %u s", now,
							(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), charged->getTemplate()->getName().str(),
							( now - m_chargeFightFrame ) / LOGICFRAMES_PER_SECOND );
					fire->cancel();
					m_chargeFightFrame = 0;
				}
				continue;
			}
			m_chargeFightFrame = 0;
		}
		// Tiberium Project @feature (12.02) CAPTURE: an engineer's way in, no power of its own (Power = None)
		if( power.heuristic == AI_ABILITY_CAPTURE )
		{
			capture( power, ai, victim != nullptr || now - m_lastFightFrame <= data->m_calmTime, now );
			continue;
		}
		// Tiberium Project @feature (12.02) LOAD: a transport's riders called in, no power of its own (Power = None)
		if( power.heuristic == AI_ABILITY_LOAD )
		{
			load( power, ai, victim != nullptr || ridersFighting || now - m_lastFightFrame <= data->m_calmTime, now );
			continue;
		}
		// Tiberium Project @feature (12.02) TRAP: the building it went to, once its trap is placed or given up on: one it could
		// not trap (kept off it: walls, a cliff) is not chosen again, else the power would go on it every reload
		if( power.heuristic == AI_ABILITY_TRAP && m_trapTarget != INVALID_ID )
		{
			const Object *went = TheGameLogic->findObjectByID( m_trapTarget );
			const FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power.power );
			if( went == nullptr || went->isEffectivelyDead() || went->testStatus( OBJECT_STATUS_BOOBY_TRAPPED ) )
				m_trapTarget = INVALID_ID;
			else if( fire == nullptr || !fire->isActive() )
			{
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s could not booby-trap the %s at %.0f %.0f; not again", now,
						(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), went->getTemplate()->getName().str(),
						went->getPosition()->x, went->getPosition()->y );
				refuse( m_trapTarget );
				m_trapTarget = INVALID_ID;
			}
		}
		if( module == nullptr || !module->isReady() )
			continue;
		// Tiberium Project @feature (07.37) a power that waits for its ability to start it (UpdateModuleStartsAttack) stays ready
		// while the unit goes to its target: not ordered again while the unit's ability for it is under way
		if( module->updateModuleStartsAttack() && abilityUnderWay( me, power.power ) )
			continue;
		// Tiberium Project @feature not before its charge is at MinCharge percent (SAGE's UseWhenChargeIsAtLeast)
		if( power.minCharge > 0 )
		{
			const StoredResourceUpdate *store = StoredResourceUpdate::find( me );
			if( store != nullptr && store->getFillRatio() * 100.0f + 0.001f < (Real)power.minCharge )
				continue;
		}
		const UnsignedInt bit = 1u << i;
		switch( power.heuristic )
		{
			case AI_ABILITY_IN_COMBAT:
				if( victim != nullptr )
					module->doSpecialPower( 0 );
				break;
			case AI_ABILITY_AT_VICTIM:
				if( victim != nullptr )
				{
					const SpecialPowerType type = power.power->getSpecialPowerType();
					if( type == SPECIAL_ABILITY_AT_LOCATION )
						module->doSpecialPowerAtLocation( victim->getPosition(), INVALID_ANGLE, 0 );
					else if( type == SPECIAL_ABILITY_AT_OBJECT )
						module->doSpecialPowerAtObject( victim, 0 );
					else
						module->doSpecialPower( 0 );
				}
				break;
			case AI_ABILITY_TOGGLE:
			{
				// (Tiberium Project @feature (12.02) the toggle's state read from it, where there is one: one that turns itself
				// back, or is forced back, is seen as it is)
				const ToggleAbilityUpdate *toggle = findToggle( me, power.power );
				if( toggle != nullptr && toggle->isSwitching() )
					break;
				const Bool on = toggle != nullptr ? toggle->isToggledOrGoing() : ( m_toggledMask & bit ) != 0;
				// (Tiberium Project @feature (12.02) SelfDefense: by what it loses, not by its fights; Victim:No: an enemy within reach
				// alone is a fight, the toggled state's guns being off)
				// (Tiberium Project @feature (12.02) Passengers: by its riders' fight, never empty: the Reckoner deployed for them)
				const Bool want = power.hurt > 0.0f ? m_hurtLost >= power.hurt
					: power.passengers > 0 ? ridersFighting
					: ( ( power.victim && victim != nullptr ) || ( power.reach > 0.0f && enemyNear ) );
				const Bool done = power.hurt > 0.0f ? m_hurtLost < power.hurt * 0.5f : calm || ( power.passengers > 0 && !ridersIn );
				if( want && !on )
				{
					module->doSpecialPower( 0 );
					m_toggledMask |= bit;
					if( TiberiumTest::isActive() && power.passengers > 0 )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s deploys for its riders' fight", now,
							(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str() );
				}
				else if( done && on )
				{
					module->doSpecialPower( 0 );
					m_toggledMask &= ~bit;
					if( TiberiumTest::isActive() && power.passengers > 0 )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s packs up, %s", now, (Int)owner->getPlayerIndex(),
							me->getTemplate()->getName().str(), ridersIn ? "its riders' fight over" : "no riders" );
				}
				break;
			}
			case AI_ABILITY_ANTI_MISSILE:
			{
				// Tiberium Project @feature (12.02) C&C4's TOGGLE_WEAPON on a state that shoots missiles down (the Paladin's
				// anti-rocket mode, its main laser off): on while an enemy missile flies within reach or an enemy there fires
				// them, off once neither has for CalmTime (custom: C&C4's own rule is in its binary)
				const ToggleAbilityUpdate *toggle = findToggle( me, power.power );
				if( toggle != nullptr && toggle->isSwitching() )
					break;
				const Bool on = toggle != nullptr ? toggle->isToggledOrGoing() : ( m_toggledMask & bit ) != 0;
				if( missile != nullptr && !on )
				{
					module->doSpecialPower( 0 );
					m_toggledMask |= bit;
					if( TiberiumTest::isActive() )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s turns its missile defence on, its enemy's %s near",
							now, (Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), missile->getTemplate()->getName().str() );
				}
				else if( calm && on )
				{
					module->doSpecialPower( 0 );
					m_toggledMask &= ~bit;
					if( TiberiumTest::isActive() )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s turns its missile defence off, no missile or missile fire "
							"near for %u s", now, (Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(),
							data->m_calmTime / LOGICFRAMES_PER_SECOND );
				}
				break;
			}
			case AI_ABILITY_TRANSFORM:
				// (in a fight its weapons already hit what it fights)
				if( victim == nullptr && otherStateSuits( me ) )
					module->doSpecialPower( 0 );
				break;
			case AI_ABILITY_SUPER_WEAPON:
			{
				// Tiberium Project @feature the spot worth most among its enemies' things
				Coord3D target;
				if( findSuperweaponTarget( me, power, &target ) )
					module->doSpecialPowerAtLocation( &target, INVALID_ANGLE, 0 );
				break;
			}
			case AI_ABILITY_MINEFIELD:
			{
				// Tiberium Project @feature (12.16) mines before an enemy that comes (not while a builder has work: the
				// power's order would take it off its building)
				DozerAIInterface *dozer = ai->getDozerAIInterface();
				if( dozer != nullptr && dozer->isAnyTaskPending() )
					break;
				Object *enemy = findMineTarget( me, power );
				if( enemy == nullptr )
					break;
				if( TiberiumTest::isActive() )
				{
					const Real dx = me->getPosition()->x - enemy->getPosition()->x, dy = me->getPosition()->y - enemy->getPosition()->y;
					TiberiumTest::log( "frame %u: AI ability: player %d's %s lays mines %s, its enemy's %s %.0f off", now,
						(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), power.atCaster ? "where it stands" : "at the enemy",
						enemy->getTemplate()->getName().str(), WWMath::Sqrt( dx * dx + dy * dy ) );
				}
				const SpecialPowerType type = power.power->getSpecialPowerType();
				if( type == SPECIAL_ABILITY_AT_LOCATION )
					module->doSpecialPowerAtLocation( power.atCaster ? me->getPosition() : enemy->getPosition(), INVALID_ANGLE, 0 );
				else if( type == SPECIAL_ABILITY_AT_OBJECT )
				{
					if( !power.atCaster )
						module->doSpecialPowerAtObject( enemy, 0 );
				}
				else
					module->doSpecialPower( 0 );
				break;
			}
			case AI_ABILITY_SPEED_BOOST:
			{
				// Tiberium Project @feature (12.02) a boost switched on as the AI sent the unit back (fallBack): switched back
				// once the unit stops or fights
				if( ( m_toggledMask & bit ) == 0 )
					break;
				const ToggleAbilityUpdate *toggle = findToggle( me, power.power );
				if( toggle == nullptr || !toggle->isToggledOrGoing() )
					m_toggledMask &= ~bit;
				else if( !toggle->isSwitching() && ( victim != nullptr || ai->isIdle() ) )
				{
					module->doSpecialPower( 0 );
					m_toggledMask &= ~bit;
				}
				break;
			}
			case AI_ABILITY_MANUAL_RELOAD:
			{
				// Tiberium Project @feature (12.02) a clip the power reloads, reloading slower than it would, out of rounds, or
				// (out of a fight) not full
				const ReloadAmmoSpecialPower *reload = findReload( me, power.power );
				if( !wantsReload( me, calm, reload ) )
					break;
				const AsciiString before = TiberiumTest::isActive() ? clipsOf( me ) : AsciiString::TheEmptyString;
				module->doSpecialPower( 0 );
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s reloads%s (from%s)", now, (Int)owner->getPlayerIndex(),
						me->getTemplate()->getName().str(), clipsOf( me ).str(), before.str() );
				break;
			}
			case AI_ABILITY_BURROW:
			{
				// Tiberium Project @feature (12.02) under the ground while it waits out of a fight; back up once an enemy its
				// own weapons (its first state's) can hit comes within their reach
				const ToggleAbilityUpdate *toggle = findToggle( me, power.power );
				if( toggle == nullptr || toggle->isSwitching() )
					break;
				WeaponSetFlags own = me->getWeaponSetFlags();
				own.set( WEAPONSET_ABILITY_TOGGLED, 0 );
				Real reach = 0.0f;
				const Int mask = weaponSetAntiMask( me->getTemplate()->findWeaponTemplateSet( own ), reach );
				const Bool threat = victim != nullptr
					|| ( mask != 0 && enemyWithin( me, reach + me->getGeometryInfo().getBoundingCircleRadius(), mask ) );
				const Bool under = toggle->isToggledOrGoing();
				if( under ? threat : ( calm && !threat && ai->isIdle() ) )
				{
					if( TiberiumTest::isActive() )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s %s", now, (Int)owner->getPlayerIndex(),
							me->getTemplate()->getName().str(), under ? "comes up to fight" : "burrows as it waits" );
					module->doSpecialPower( 0 );
				}
				break;
			}
			case AI_ABILITY_MOVEMENT:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's MOVEMENT: on its way somewhere farther than MinimumCutoff,
				// out of a fight: at the spot toward where it goes, at most Range away
				const Coord3D *goal = ai->isMoving() ? ai->getGoalPosition() : nullptr;
				if( victim != nullptr || goal == nullptr || power.power->getSpecialPowerType() != SPECIAL_ABILITY_AT_LOCATION )
					break;
				const Coord3D *at = me->getPosition();
				const Real dx = goal->x - at->x, dy = goal->y - at->y;
				const Real dist = WWMath::Sqrt( dx * dx + dy * dy );
				if( dist <= power.minDistance || dist < 1.0f )
					break;
				Coord3D spot = *goal;
				if( power.range > 0.0f && dist > power.range )
				{
					spot.x = at->x + dx * power.range / dist;
					spot.y = at->y + dy * power.range / dist;
					spot.z = TheTerrainLogic->getGroundHeight( spot.x, spot.y );
				}
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s uses %s on its way, %.0f to go, to %.0f %.0f", now,
						(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), power.power->getName().str(), dist, spot.x, spot.y );
				module->doSpecialPowerAtLocation( &spot, INVALID_ANGLE, 0 );
				break;
			}
			case AI_ABILITY_DIG_IN:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's dig-in: in a fight it holds (guard or hold position, the skirmish
				// AI's defenders and node takers; not a wave's aggressive), not on the move; its squad's soldiers all at once, so
				// they share one foxhole (CreateAndEnterObjectSpecialPower's squad-mates told on one frame)
				const StanceType stance = ai->getStance();
				if( victim == nullptr || ai->isMoving() || ( stance != STANCE_GUARD && stance != STANCE_HOLD_POSITION ) )
					break;
				std::vector<Object *> mates;
				Object *squadObj = SquadUpdate::getSquadOf( me );
				SquadUpdate *squad = squadObj != nullptr ? SquadUpdate::getSquadUpdate( squadObj ) : nullptr;
				if( squad != nullptr )
					squad->getSoldiers( mates );
				if( std::find( mates.begin(), mates.end(), me ) == mates.end() )
					mates.push_back( me );
				static const NameKeyType abilityKey = NAMEKEY( "AIAbilityUseUpdate" );
				Int told = 0;
				for( size_t m = 0; m < mates.size(); ++m )
				{
					SpecialPowerModuleInterface *mateModule = mates[m]->getSpecialPowerModule( power.power );
					if( mateModule == nullptr || !mateModule->isReady() )
						continue;
					mateModule->doSpecialPower( 0 );
					AIAbilityUseUpdate *mateAbilities = (AIAbilityUseUpdate *)mates[m]->findUpdateModule( abilityKey );
					if( mateAbilities != nullptr )
						mateAbilities->noteDugIn( now );
					++told;
				}
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s digs in with %d of its squad (its stance %d), fighting %s",
						now, (Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), told, (Int)stance,
						victim->getTemplate()->getName().str() );
				break;
			}
			case AI_ABILITY_SPOTTER:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's SPECIFIC_UNIT: at an enemy a spotter of its own sees (a sniper
				// team for the Juggernaut, a Shadow team's beacon for the mobile artillery, a Venom for the Beam Cannon's beam),
				// not while it fights
				FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power.power );
				if( victim != nullptr || fire == nullptr || !fire->hasSpotters() || fire->isActive() )
					break;
				Coord3D spot;
				Object *target = findSpottedTarget( me, power, fire, &spot );
				if( target == nullptr )
					break;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s uses %s at its enemy's %s at %.0f %.0f, %.0f off, through a spotter",
						now, (Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), power.power->getName().str(),
						target->getTemplate()->getName().str(), spot.x, spot.y,
						WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, target, FROM_CENTER_2D ) ) );
				if( power.power->getSpecialPowerType() == SPECIAL_ABILITY_AT_LOCATION )
					module->doSpecialPowerAtLocation( &spot, INVALID_ANGLE, 0 );
				else
					module->doSpecialPowerAtObject( target, 0 );
				break;
			}
			case AI_ABILITY_CHARGE:
			{
				// Tiberium Project @feature (12.02) the Beam Cannon's charge: a defence of its own in a fight within the ability's
				// reach, rather than fight itself (an Obelisk of Light's shot does 3000: a tenth more of them, each Beam Cannon,
				// up to four); one farther, within its sight, only while it neither fights nor goes anywhere
				FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power.power );
				if( fire == nullptr || fire->isActive() )
					break;
				Object *defence = findChargeTarget( me, power, fire, now, fire->getStartAbilityRange() );
				if( defence == nullptr && victim == nullptr && !ai->isMoving() )
					defence = findChargeTarget( me, power, fire, now, me->getVisionRange() );
				if( defence == nullptr )
					break;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s charges its %s, in a fight %.0f off", now,
						(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), defence->getTemplate()->getName().str(),
						WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, defence, FROM_CENTER_2D ) ) );
				m_chargeFightFrame = now;
				module->doSpecialPowerAtObject( defence, 0 );
				break;
			}
			case AI_ABILITY_COMMANDEER:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's Avatar takes a vehicle of its own over for its weapon (a Beam
				// Cannon's laser, a Flame Tank's flamer, a Stealth Tank's stealth, an Attack Bike's detector), out of a fight
				FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power.power );
				if( victim != nullptr || fire == nullptr || fire->isActive() )
					break;
				Object *taken = findCommandeerTarget( me, power, fire, now );
				if( taken == nullptr )
					break;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s takes over its %s, %.0f off", now, (Int)owner->getPlayerIndex(),
						me->getTemplate()->getName().str(), taken->getTemplate()->getName().str(),
						WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, taken, FROM_CENTER_2D ) ) );
				module->doSpecialPowerAtObject( taken, 0 );
				break;
			}
			case AI_ABILITY_DECOY:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's Venom's signature generator: false returns on its enemies' radar
				// about it as it attacks (custom: Kane's Wrath's data gives it no hint), not again while they last
				const RadarHackSpecialPower *hack = findRadarHack( me, power.power );
				if( hack == nullptr || hack->isHacking() || !ai->isAttacking() )
					break;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s puts false returns on the radar as it attacks", now,
						(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str() );
				module->doSpecialPower( 0 );
				break;
			}
			case AI_ABILITY_TRAP:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's saboteur's booby trap (its AI's CAPTURE_BUILDING hint; where, the
				// project's own rule): out of a fight and idle, the nearest building no side of its own holds and no enemy is near
				FireWeaponAbilityUpdate *fire = FireWeaponAbilityUpdate::findFor( me, power.power );
				if( victim != nullptr || fire == nullptr || fire->isActive() || !ai->isIdle() || me->getContainedBy() != nullptr )
					break;
				if( m_trapTarget != INVALID_ID || m_captureTarget != INVALID_ID )
					break;	// (one errand at a time: a saboteur both traps and takes)
				Object *trapped = findTrapTarget( me, power, fire, m_refused, (Int)ARRAY_SIZE( m_refused ) );
				if( trapped == nullptr )
					break;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s booby-traps the %s %s at %.0f %.0f, %.0f off", now,
						(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(),
						trapped->getControllingPlayer() == nullptr || me->getRelationship( trapped ) == NEUTRAL ? "nobody's" : "enemy's",
						trapped->getTemplate()->getName().str(), trapped->getPosition()->x, trapped->getPosition()->y,
						WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, trapped, FROM_CENTER_2D ) ) );
				module->doSpecialPowerAtObject( trapped, 0 );
				m_trapTarget = trapped->getID();
				break;
			}
			case AI_ABILITY_REPAIR:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's Steel Talons repair APC: its drone sent to the most hurt of its side's
				// vehicles near it, fight or not (custom: Kane's Wrath's data gives it no hint)
				Object *hurt = findRepairTarget( me, power, m_repairTarget );
				if( hurt == nullptr )
				{
					m_repairTarget = INVALID_ID;
					break;
				}
				if( hurt->getID() != m_repairTarget && TiberiumTest::isActive() )
				{
					const BodyModuleInterface *body = hurt->getBodyModule();
					TiberiumTest::log( "frame %u: AI ability: player %d's %s sends its repair to its %s, at %.0f of %.0f health, %.0f off",
						now, (Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), hurt->getTemplate()->getName().str(),
						body->getHealth(), body->getMaxHealth(), WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, hurt, FROM_CENTER_2D ) ) );
				}
				m_repairTarget = hurt->getID();
				module->doSpecialPowerAtObject( hurt, 0 );
				break;
			}
			case AI_ABILITY_GLIDE:
			{
				// Tiberium Project @feature (12.02) Kane's Wrath's Shadows' gliders (custom: Kane's Wrath's AI names only the landing,
				// SPECIAL_POWER_MOVEMENT at its goal from any distance; how its engine gets a squad up is not in its data)
				ToggleAbilityUpdate *toggle = findToggle( me, power.power );
				if( toggle == nullptr || toggle->isSwitching() || me->getContainedBy() != nullptr )
					break;
				const Real sight = me->getVisionRange();
				const Coord3D *at = me->getPosition();
				if( !toggle->isToggledOrGoing() )
				{
					// on the ground: up, its whole squad together, for a trip farther than MinimumCutoff, out of a fight with no
					// enemy in sight
					m_hasGlideGoal = FALSE;
					const Coord3D *goal = ai->isMoving() ? ai->getGoalPosition() : nullptr;
					if( goal == nullptr || !calm )
						break;
					const Real gx = goal->x - at->x, gy = goal->y - at->y;
					const Real dist = WWMath::Sqrt( gx * gx + gy * gy );
					if( dist <= power.minDistance || enemyWithin( me, sight, 0 ) )
						break;
					std::vector<Object *> mates;
					Object *squadObj = SquadUpdate::getSquadOf( me );
					SquadUpdate *squad = squadObj != nullptr ? SquadUpdate::getSquadUpdate( squadObj ) : nullptr;
					if( squad != nullptr )
						squad->getSoldiers( mates );
					if( std::find( mates.begin(), mates.end(), me ) == mates.end() )
						mates.push_back( me );
					static const NameKeyType abilityKey = NAMEKEY( "AIAbilityUseUpdate" );
					Int told = 0;
					for( size_t m = 0; m < mates.size(); ++m )
					{
						SpecialPowerModuleInterface *mateModule = mates[m]->getSpecialPowerModule( power.power );
						const ToggleAbilityUpdate *mateToggle = findToggle( mates[m], power.power );
						AIUpdateInterface *mateAI = mates[m]->getAI();
						if( mateModule == nullptr || !mateModule->isReady() || mateToggle == nullptr || mateToggle->isToggledOrGoing()
								|| mateAI == nullptr )
							continue;
						// (each to its own goal, its place at the squad's: the take-off ends its move)
						AIAbilityUseUpdate *mateAbilities = (AIAbilityUseUpdate *)mates[m]->findUpdateModule( abilityKey );
						const Coord3D *mateGoal = mateAI->isMoving() && mateAI->getGoalPosition() != nullptr ? mateAI->getGoalPosition() : goal;
						if( mateAbilities != nullptr )
							mateAbilities->noteGlideGoal( *mateGoal );
						mateModule->doSpecialPower( 0 );
						++told;
					}
					if( TiberiumTest::isActive() )
						TiberiumTest::log( "frame %u: AI ability: player %d's %s takes off with %d of its squad, %.0f to go", now,
							(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), told, dist );
					break;
				}
				// up: down at its goal (it flies there and lands); at once where it is when an enemy comes into sight (a fight:
				// no take-off again until it has been over for CalmTime) or when it and its squad have stopped
				const SpecialPowerTemplate *land = toggle->friend_getOffSpecialPowerTemplate();
				SpecialPowerModuleInterface *landModule = land != nullptr ? me->getSpecialPowerModule( land ) : nullptr;
				if( landModule == nullptr || !landModule->isReady() )
					break;
				const Coord3D *heading = toggle->getApproachTarget();
				Coord3D spot = *at;
				const char *why = nullptr;
				if( enemyWithin( me, sight, 0 ) )
				{
					m_lastFightFrame = now;
					const Real hx = heading != nullptr ? heading->x - at->x : 0.0f, hy = heading != nullptr ? heading->y - at->y : 0.0f;
					if( heading == nullptr || hx * hx + hy * hy > sight * sight * 0.0625f )
						why = "an enemy in sight";
				}
				else if( heading == nullptr && ai->isMoving() && ai->getGoalPosition() != nullptr )
				{
					spot = *ai->getGoalPosition();
					why = "at its goal";
				}
				else if( heading == nullptr && m_hasGlideGoal )
				{
					spot = m_glideGoal;
					why = "where it took off for";
				}
				else if( heading == nullptr && ai->isIdle() )
				{
					const Object *squadObj = SquadUpdate::getSquadOf( me );
					const AIUpdateInterface *squadAI = squadObj != nullptr ? squadObj->getAI() : nullptr;
					if( squadAI == nullptr || !squadAI->isMoving() )
						why = "stopped";
				}
				if( why == nullptr )
					break;
				m_hasGlideGoal = FALSE;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s lands at %.0f %.0f, %s", now, (Int)owner->getPlayerIndex(),
						me->getTemplate()->getName().str(), spot.x, spot.y, why );
				landModule->doSpecialPowerAtLocation( &spot, INVALID_ANGLE, 0 );
				break;
			}
			case AI_ABILITY_AREA:
			{
				// Tiberium Project @feature (12.02) a unit with no weapons: where most of those it is for are
				Coord3D spot;
				Object *target = nullptr;
				const Int n = findAreaSpot( me, power, &spot, &target );
				if( n < max( 1, power.minTargets ) )
					break;
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI ability: player %d's %s uses %s for %d %s at %.0f %.0f", now, (Int)owner->getPlayerIndex(),
						me->getTemplate()->getName().str(), power.power->getName().str(), n,
						power.structures ? "structures" : power.allies ? "allies in a fight" : "enemies", spot.x, spot.y );
				const SpecialPowerType type = power.power->getSpecialPowerType();
				if( type == SPECIAL_ABILITY_AT_LOCATION )
					module->doSpecialPowerAtLocation( &spot, INVALID_ANGLE, 0 );
				else if( type == SPECIAL_ABILITY_AT_OBJECT )
				{
					if( target != nullptr )
						module->doSpecialPowerAtObject( target, 0 );
				}
				else
					module->doSpecialPower( 0 );
				break;
			}
			default:
				break;
		}
	}
	return UPDATE_SLEEP( delay );
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) the skirmish AI sends the object back from a fight (one it is losing, or its injured
	to what mends them): its SPEED_BOOST powers (those aimed at nothing) used */
void AIAbilityUseUpdate::fallBack( Object *obj )
{
	static const NameKeyType key = NAMEKEY( "AIAbilityUseUpdate" );
	if( obj == nullptr || obj->isEffectivelyDead() )
		return;
	for( BehaviorModule **m = obj->getBehaviorModules(); *m != nullptr; ++m )
		if( (*m)->getModuleNameKey() == key )
			static_cast<AIAbilityUseUpdate *>( *m )->boost();
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) DIG_IN's way out, asked by the skirmish AI of each of its buildings with someone
	inside (a unit inside a building is not updated): where those inside are its units that dug in and got into it
	within a few seconds of it, all out once no enemy has been within their weapons' reach for a while */
//-------------------------------------------------------------------------------------------------
void AIAbilityUseUpdate::checkFoxhole( Object *hole )
{
	ContainModuleInterface *contain = hole != nullptr ? hole->getContain() : nullptr;
	if( contain == nullptr || contain->getContainCount() == 0 )
		return;
	static const NameKeyType abilityKey = NAMEKEY( "AIAbilityUseUpdate" );
	const UnsignedInt now = TheGameLogic->getFrame();
	std::vector<AIAbilityUseUpdate *> dug;
	Real reach = 0.0f;
	const ContainedItemsList *items = contain->getContainedItemsList();
	for( ContainedItemsList::const_iterator it = items->begin(); it != items->end(); ++it )
	{
		Object *rider = *it;
		AIAbilityUseUpdate *abilities = rider != nullptr ? (AIAbilityUseUpdate *)rider->findUpdateModule( abilityKey ) : nullptr;
		if( abilities == nullptr || abilities->m_dugFrame == 0 )
			return;	// (someone inside that did not dig in: not its foxhole)
		if( abilities->m_dugInto == INVALID_ID && now - abilities->m_dugFrame <= DIG_IN_WAIT )
			abilities->m_dugInto = hole->getID();
		if( abilities->m_dugInto != hole->getID() )
			return;
		const Weapon *weapon = rider->getCurrentWeapon();
		if( weapon != nullptr )
			reach = max( reach, weapon->getAttackRange( rider ) );
		dug.push_back( abilities );
	}
	if( dug.empty() )
		return;
	if( enemyWithin( hole, reach + hole->getGeometryInfo().getBoundingCircleRadius(), 0 ) )
	{
		for( size_t i = 0; i < dug.size(); ++i )
			dug[i]->m_lastFightFrame = now;
		return;
	}
	UnsignedInt lastFight = 0;
	for( size_t i = 0; i < dug.size(); ++i )
		lastFight = max( lastFight, dug[i]->m_lastFightFrame );
	if( now - lastFight < DIG_OUT_CALM )
		return;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI ability: player %d's %d in its %s climb out, their fight over %u s", now,
			hole->getControllingPlayer() != nullptr ? (Int)hole->getControllingPlayer()->getPlayerIndex() : -1, (Int)dug.size(),
			hole->getTemplate()->getName().str(), ( now - lastFight ) / LOGICFRAMES_PER_SECOND );
	for( size_t i = 0; i < dug.size(); ++i )
	{
		dug[i]->m_dugFrame = 0;
		dug[i]->m_dugInto = INVALID_ID;
	}
	contain->orderAllPassengersToExit( CMD_FROM_AI, FALSE );
}

//-------------------------------------------------------------------------------------------------
void AIAbilityUseUpdate::boost()
{
	const AIAbilityUseUpdateModuleData *data = getAIAbilityUseUpdateModuleData();
	Object *me = getObject();
	const Player *owner = me->getControllingPlayer();
	if( owner == nullptr || owner->getPlayerType() != PLAYER_COMPUTER || me->isDisabled()
			|| me->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
		return;
	for( size_t i = 0; i < data->m_powers.size() && i < 32; ++i )
	{
		const AIAbilityUseUpdateModuleData::Power &power = data->m_powers[i];
		if( power.heuristic != AI_ABILITY_SPEED_BOOST )
			continue;
		const SpecialPowerType type = power.power->getSpecialPowerType();
		SpecialPowerModuleInterface *module = me->getSpecialPowerModule( power.power );
		const ToggleAbilityUpdate *toggle = findToggle( me, power.power );
		if( module == nullptr || !module->isReady() || type == SPECIAL_ABILITY_AT_LOCATION || type == SPECIAL_ABILITY_AT_OBJECT
				|| ( toggle != nullptr && ( toggle->isSwitching() || toggle->isToggledOrGoing() ) ) )
		{
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI ability: player %d's %s falls back, its %s not ready", TheGameLogic->getFrame(),
					(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), power.power->getName().str() );
			continue;
		}
		if( TiberiumTest::isActive() )
			TiberiumTest::log( "frame %u: AI ability: player %d's %s speeds up as it falls back", TheGameLogic->getFrame(),
				(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str() );
		module->doSpecialPower( 0 );
		if( toggle != nullptr )
			m_toggledMask |= 1u << i;
	}
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) TRAP, CAPTURE: what the unit went to and could not reach is not chosen again (the oldest
	of four forgotten) */
void AIAbilityUseUpdate::refuse( ObjectID id )
{
	m_refused[m_refusedNext] = id;
	m_refusedNext = ( m_refusedNext + 1 ) % (Int)ARRAY_SIZE( m_refused );
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) CAPTURE: C&C4's and Kane's Wrath's engineers (their AI's CAPTURE hint; what and when, the
	project's own rule): idle and out of a fight, into the nearest it may take (findCaptureTarget), as a player's right-click
	sends it; one it went to and is idle short of is not chosen again */
void AIAbilityUseUpdate::capture( const AIAbilityUseUpdateModuleData::Power &power, AIUpdateInterface *ai, Bool fighting, UnsignedInt now )
{
	Object *me = getObject();
	const Player *owner = me->getControllingPlayer();
	if( m_captureTarget != INVALID_ID )
	{
		const Object *went = TheGameLogic->findObjectByID( m_captureTarget );
		if( went == nullptr || went->isEffectivelyDead() || ( !went->isKindOf( KINDOF_HULK ) && me->getRelationship( went ) == ALLIES ) )
			m_captureTarget = INVALID_ID;	// (a husk raised anew, gone, or a building its side's now)
		else if( ai->isIdle() && me->getContainedBy() == nullptr )
		{
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI ability: player %d's %s could not get into the %s at %.0f %.0f; not again", now,
					(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(), went->getTemplate()->getName().str(),
					went->getPosition()->x, went->getPosition()->y );
			refuse( m_captureTarget );
			m_captureTarget = INVALID_ID;
		}
		else
			return;	// (on its way)
	}
	if( fighting || !ai->isIdle() || me->getContainedBy() != nullptr || m_trapTarget != INVALID_ID )
		return;	// (one errand at a time: a saboteur both traps and takes)
	Object *target = findCaptureTarget( me, power, m_refused, (Int)ARRAY_SIZE( m_refused ) );
	if( target == nullptr )
		return;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI ability: player %d's %s goes to take the %s %s at %.0f %.0f, %.0f off", now,
			(Int)owner->getPlayerIndex(), me->getTemplate()->getName().str(),
			target->getControllingPlayer() == nullptr || me->getRelationship( target ) == NEUTRAL ? "nobody's"
				: me->getRelationship( target ) == ALLIES ? "its side's" : "enemy's",
			target->getTemplate()->getName().str(), target->getPosition()->x, target->getPosition()->y,
			WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, target, FROM_CENTER_2D ) ) );
	ai->aiEnter( target, CMD_FROM_AI );
	m_captureTarget = target->getID();
}

//-------------------------------------------------------------------------------------------------
Bool AIAbilityUseUpdate::hasErrand() const
{
	const AIAbilityUseUpdateModuleData *d = getAIAbilityUseUpdateModuleData();
	for( size_t i = 0; i < d->m_powers.size(); ++i )
		if( d->m_powers[i].heuristic == AI_ABILITY_CAPTURE || d->m_powers[i].heuristic == AI_ABILITY_TRAP )
			return TRUE;
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) LOAD: a transport its riders fire from (C&C4's Reckoner; C&C4's AI fills its transports,
	the project's own rule here): idle, out of a fight, not deployed, its side's idle infantry within Range called in, the
	nearest first, as many as it has room for (those already on their way counted), not one with an errand of its own */
void AIAbilityUseUpdate::load( const AIAbilityUseUpdateModuleData::Power &power, AIUpdateInterface *ai, Bool fighting, UnsignedInt now )
{
	Object *me = getObject();
	ContainModuleInterface *contain = me->getContain();
	if( contain == nullptr || fighting || !ai->isIdle() || me->isContained() || me->testStatus( OBJECT_STATUS_DEPLOYED ) )
		return;
	Int room = contain->getContainMax() - (Int)contain->getContainCount();
	if( room <= 0 )
		return;
	const Player *owner = me->getControllingPlayer();
	const Real reach = power.range > 0.0f ? power.range : LOAD_RANGE;
	PartitionFilterAlive alive;
	PartitionFilterSameMapStatus sameMap( me );
	PartitionFilter *filters[] = { &alive, &sameMap, nullptr };
	std::vector<Object *> callable;
	ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( me, reach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *o = iter->first(); o != nullptr; o = iter->next() )
	{
		if( o == me || o->getControllingPlayer() != owner || !o->isKindOf( KINDOF_INFANTRY ) || o->isContained() )
			continue;
		AIUpdateInterface *riderAI = o->getAI();
		if( riderAI == nullptr )
			continue;
		if( riderAI->getGoalObject() == me )
		{
			--room;	// (on its way in already)
			continue;
		}
		if( !riderAI->isIdle() || hasOwnErrand( o ) || !contain->isValidContainerFor( o, TRUE ) )
			continue;
		callable.push_back( o );
	}
	for( size_t i = 0; i < callable.size() && room > 0; ++i, --room )
	{
		if( TiberiumTest::isActive() )
			TiberiumTest::log( "frame %u: AI ability: player %d's %s calls its %s in, %.0f off", now, (Int)owner->getPlayerIndex(),
				me->getTemplate()->getName().str(), callable[i]->getTemplate()->getName().str(),
				WWMath::Sqrt( ThePartitionManager->getDistanceSquared( me, callable[i], FROM_CENTER_2D ) ) );
		callable[i]->getAI()->aiEnter( me, CMD_FROM_AI );
	}
}

//-------------------------------------------------------------------------------------------------
void AIAbilityUseUpdate::crc( Xfer *xfer )
{
	UpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version
// 2: Tiberium Project (12.02) TOGGLE's SelfDefense: the 2 s of its health measured
// 3: Tiberium Project (12.02) DIG_IN: when it dug in, and into what
// 4: Tiberium Project (12.02) CHARGE: when the defence it charges last fought
// 5: Tiberium Project (12.02) GLIDE: where it took off for
//-------------------------------------------------------------------------------------------------
void AIAbilityUseUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 6;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	UpdateModule::xfer( xfer );

	xfer->xferUnsignedInt( &m_lastFightFrame );
	xfer->xferUnsignedInt( &m_toggledMask );
	if( version >= 2 )
	{
		xfer->xferUnsignedInt( &m_hurtFrom );
		xfer->xferReal( &m_hurtHealth );
		xfer->xferReal( &m_hurtLost );
	}
	if( version >= 3 )
	{
		xfer->xferUnsignedInt( &m_dugFrame );
		xfer->xferObjectID( &m_dugInto );
	}
	if( version >= 4 )
		xfer->xferUnsignedInt( &m_chargeFightFrame );
	if( version >= 5 )
	{
		xfer->xferCoord3D( &m_glideGoal );
		xfer->xferBool( &m_hasGlideGoal );
	}
	// Tiberium Project (12.02) TRAP, CAPTURE: what is under way and what it could not reach; REPAIR: what it repairs
	if( version >= 6 )
	{
		xfer->xferObjectID( &m_trapTarget );
		xfer->xferObjectID( &m_captureTarget );
		for( Int i = 0; i < (Int)ARRAY_SIZE( m_refused ); ++i )
			xfer->xferObjectID( &m_refused[i] );
		xfer->xferInt( &m_refusedNext );
		xfer->xferObjectID( &m_repairTarget );
	}
}

//-------------------------------------------------------------------------------------------------
void AIAbilityUseUpdate::loadPostProcess()
{
	UpdateModule::loadPostProcess();
}
