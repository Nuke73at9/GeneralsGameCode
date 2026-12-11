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

// FILE: AISkirmishCommander.cpp //////////////////////////////////////////////////////////////////
// Tiberium Project @feature The skirmish AI's own command of its army and factories, beside its
// scripts. Zero Hour's skirmish AI does what SkirmishScripts.scb tells it: it builds the teams the
// scripts name and sends them along the map's approach paths. A unit no script uses stands where it
// was made, a factory no team needs stands idle, and C&C4's sides (their Crawlers build, nothing else
// does) do nothing at all. Every two seconds the AI now:
//   - defends: an enemy at one of its buildings draws the idle units near its base;
//   - attacks: the units its scripts have left idle gather strength at home, and once there is enough
//     (more for each wave, less on a harder AI) they attack-move on its enemy's nearest building;
//   - pushes: a unit idle out in the field attack-moves on the enemy building nearest it;
//   - fights (a side with a Tiberium start, by C&C4's unit managers' rules): its units in a fight afield fall back
//     when their side's power is too far under the enemy's, its injured go back to a structure that mends them, and
//     one that would die before long is decommissioned, so it gives no kill away;
// and every three seconds it keeps a factory that has had no work for a while building fighting units
// it can afford, picked by their worth against its enemy's army (leaving money for its scripts; at once,
// and with more factories, while its money piles
// up, a side with a Tiberium start), buying first a tier its units wait on (C&C4's tech ranks),
// and deploys a Crawler that is not deployed. Units its
// scripts are still gathering into a team are left alone, but for meeting a danger at its base. The
// AI's units use their own abilities (AIAbilityUseUpdate).
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/BuildAssistant.h"
#include "Common/Money.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/ProductionPrerequisite.h"
#include "Common/SpecialPower.h"
#include "Common/TiberiumTest.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/ControlBar.h"
#include "GameClient/TerrainVisual.h"
#include "GameLogic/AI.h"
#include "GameLogic/AISkirmishPlayer.h"
#include "GameLogic/AIStateMachine.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/LogicRandomValue.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/SidesList.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/SquadReinforceUpdate.h"
#include "GameLogic/Module/SquadUpdate.h"
#include "GameLogic/Module/TiberiumZoneNodeUpdate.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/ReplaceSelfUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SpawnBehavior.h"
#include "GameLogic/Module/ActiveBody.h"
#include "GameLogic/Module/AutoHealBehavior.h"
#include "GameLogic/Module/AIAbilityUseUpdate.h"
#include "GameLogic/Module/FireWeaponAbilityUpdate.h"
#include "GameLogic/Module/BaseConstructionUpdate.h"
#include "GameLogic/Armor.h"
#include "GameLogic/ArmorSet.h"
#include "GameLogic/WeaponSet.h"
#include "GameLogic/TiberiumStart.h"	// Tiberium Project

#include <algorithm>
#include <set>
#include <vector>

namespace
{
	const UnsignedInt ARMY_PERIOD = 2 * LOGICFRAMES_PER_SECOND;			///< how often it looks over its army
	const UnsignedInt PRODUCTION_PERIOD = 3 * LOGICFRAMES_PER_SECOND;	///< and its factories
	const UnsignedInt FREE_AFTER = 8 * LOGICFRAMES_PER_SECOND;			///< idle this long: its scripts have no use for it
	const UnsignedInt STALE_AFTER = 180 * LOGICFRAMES_PER_SECOND;		///< an army idle this long goes with less
	const UnsignedInt FACTORY_IDLE = 6 * LOGICFRAMES_PER_SECOND;		///< a factory idle this long builds on its own
	const Real HOME = 1500.0f;			///< within this of its base, a unit is at home
	const Real GUARD = 450.0f;			///< an enemy this near one of its buildings is in its base
	const Real DEFENDERS = 2500.0f;	///< the idle units this near its base can come to defend it ...
	const Real NEAR_THREAT = 1200.0f;	///< ... those this near the danger (else the nearest four)
	const Int RESERVE = 300;			///< money its own building leaves for its scripts' teams
	// Tiberium Project (12.16) the control nodes (C&C4's hubs and Uplink Towers): taken by standing by them
	const UnsignedInt NODE_GIVE_UP = 120 * LOGICFRAMES_PER_SECOND;	///< takers who have not taken their node by now come home
	const Int NODE_TAKERS = 2;			///< sent to a node nobody holds
	const Int NODE_RETAKERS = 4;		///< sent to an enemy's (it is held, and likely guarded)
	const Int NODE_MOST_TAKERS = 8;	///< the most sent to one node (more each time its takers die there)
	const UnsignedInt NODE_RETRY = 60 * LOGICFRAMES_PER_SECOND;	///< after its takers die at a node, it waits this long (more each time)
	// Tiberium Project (12.02) its garrisons (Kane's Wrath's AI's Garrison state)
	const Int GARRISONS_HELD = 2;			///< buildings it holds at once (Kane's Wrath's Optimal personalities' Garrison targets; easy: 1)
	const Real GARRISON_RANGE = 1600.0f;	///< a building this near its base (custom: Kane's Wrath's NeutralGarrison heuristic is in its engine)
	const Real GARRISON_SAFE = 600.0f;	///< with no enemy this near it (its CaptureTech state's EnemyNearby)
	const UnsignedInt GARRISON_GIVE_UP = 60 * LOGICFRAMES_PER_SECOND;	///< a unit not inside by now goes back to its duties
	// Tiberium Project (12.16) its base, where its scripts stop building it
	const UnsignedInt BASE_PERIOD = 5 * LOGICFRAMES_PER_SECOND;	///< how often it looks over its base
	const UnsignedInt BASE_STALL = 20 * LOGICFRAMES_PER_SECOND;	///< nothing begun for this long: its scripts have stalled
	const UnsignedInt SUPERWEAPON_AFTER = 8 * 60 * LOGICFRAMES_PER_SECOND;	///< its superweapon not before this far into a match
	const UnsignedInt FIGHTING = 3 * LOGICFRAMES_PER_SECOND;	///< Tiberium Project (12.16) a squad whose soldiers fired or were hurt this lately fights
	// Tiberium Project (12.16) its squads' refills (Kane's Wrath's)
	const UnsignedInt REFILL_GIVE_UP = 120 * LOGICFRAMES_PER_SECOND;	///< a squad not full again by now goes back to its duties ...
	const UnsignedInt REFILL_RETRY = 45 * LOGICFRAMES_PER_SECOND;	///< ... and is not sent again before this
	const Int REFILL_SQUADS = 3;		///< squads it has before it builds a structure to refill them
	// Tiberium Project (12.16) its money left unspent (a side with a Tiberium start)
	const Int SURPLUS = 5000;			///< money it holds over this is more than it spends: its factories build at once ...
	const UnsignedInt SURPLUS_TIME = 20 * LOGICFRAMES_PER_SECOND;	///< ... and held this long, it builds another factory
	// Tiberium Project (12.16) its factories' picks
	const Real SUFFERED_LEAST = 0.01f;		///< the least damage a second for each of the enemy's dollars a unit is reckoned to take
	// Tiberium Project (12.16) its fights afield, by C&C4's unit managers (AIMicroManagerLibrary.xml; R38)
	const Real FIGHT_REACH = 750.0f;		///< what stands this near a unit of its in a fight is in that fight (custom)
	const Real INJURED = 0.35f;			///< PullbackInjuredHealthPct: an injured unit comes back to be mended (hard and medium)
	const Real MENDED = 0.7f;			///< an injured unit is mended at this share of its health (custom)
	const UnsignedInt MEND_MOST = 90 * LOGICFRAMES_PER_SECOND;	///< nor kept from the fight longer than this (custom)
	// Tiberium Project (12.16) its construction yards (Kane's Wrath's build-then-place base)
	const UnsignedInt YARD_RETRY = 2 * LOGICFRAMES_PER_SECOND;		///< a ready structure with nowhere to go: looked at again after this ...
	const UnsignedInt YARD_GIVE_UP = 30 * LOGICFRAMES_PER_SECOND;	///< ... and given back (refunded) after this
	const Real YARD_STEP = 25.0f;		///< its place sought on rings this far apart round the build list's spot ...
	const Int YARD_RINGS = 12;			///< ... this many
	const Real YARD_FAR_STEP = 50.0f;	///< then farther out, on rings this far apart (and their spots this far apart) ...
	const Real YARD_FAR = 1000.0f;		///< ... as far as this from the spot, wherever its build areas reach
	const UnsignedInt YARD_NO_ROOM_WAIT = 30 * LOGICFRAMES_PER_SECOND;	///< a spot it found no room about is its dozers' this long

	/// an enemy that is a danger: what has a weapon and can fire it (not a builder, a harvester, or a building
	/// without a gun: Object::isAbleToAttack alone takes a dozer for one)
	class PartitionFilterDangerous : public PartitionFilter
	{
	public:
		virtual Bool allow( Object *other ) override
		{
			if( other->isKindOf( KINDOF_DOZER ) || other->isKindOf( KINDOF_HARVESTER ) || !other->isAbleToAttack() )
				return FALSE;
			if( other->isKindOf( KINDOF_CAN_ATTACK ) || other->testStatus( OBJECT_STATUS_CAN_ATTACK ) )
				return TRUE;
			for( Int i = 0; i < WEAPONSLOT_COUNT; ++i )
				if( other->getWeaponInWeaponSlot( (WeaponSlotType)i ) != nullptr )
					return TRUE;
			return FALSE;
		}
#if defined(RTS_DEBUG)
		virtual const char* debugGetName() override { return "PartitionFilterDangerous"; }
#endif
	};

	/// a unit that fights for it: alive, out (not inside something), built, armed, and not a worker, a
	/// factory, a drone or a part of something else
	Bool isSoldier( Object *obj )
	{
		if( obj->isEffectivelyDead() || obj->isContained() || obj->getAIUpdateInterface() == nullptr )
			return FALSE;
		if( obj->isKindOf( KINDOF_STRUCTURE ) || obj->isKindOf( KINDOF_PROJECTILE ) || obj->isKindOf( KINDOF_DOZER )
			|| obj->isKindOf( KINDOF_HARVESTER ) || obj->isKindOf( KINDOF_DRONE ) || obj->isKindOf( KINDOF_IGNORED_IN_GUI )
			|| obj->isKindOf( KINDOF_IMMOBILE ) )
			return FALSE;
		if( obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || obj->getProductionUpdateInterface() != nullptr )
			return FALSE;
		// Tiberium Project @bugfix (12.16) a squad (Kane's Wrath's) fights for it as one, armed through its soldiers though
		// it has no weapon of its own; its soldiers take their orders from it (ordered one by one, they left its formation)
		if( SquadUpdate::getSquadUpdate( obj ) != nullptr )
			return TRUE;
		if( SquadUpdate::getSquadOf( obj ) != nullptr )
			return FALSE;
		if( !obj->isSelectable() || !obj->isAbleToAttack() )
			return FALSE;
		return TRUE;
	}

	/// whether a kind has a behavior module of that name
	Bool hasBehavior( const ThingTemplate *tmpl, NameKeyType module )
	{
		const ModuleInfo &modules = tmpl->getBehaviorModuleInfo();
		for( Int i = 0; i < modules.getCount(); ++i )
			if( NAMEKEY( modules.getNthName( i ) ) == module )
				return TRUE;
		return FALSE;
	}

	/// Tiberium Project @bugfix (12.16) a squad's kind (Kane's Wrath's: SquadUpdate), armed through its soldiers
	Bool isSquadTemplate( const ThingTemplate *tmpl )
	{
		static const NameKeyType squad = NAMEKEY( "SquadUpdate" );
		return hasBehavior( tmpl, squad );
	}

	/// Tiberium Project @bugfix (12.16) a squad whose soldiers fight, on their own or at the squad's target, while the squad
	/// itself stands idle (measured: a worn squad fighting at home was taken for idle, sent off, and lost on the way)
	Bool isSquadFighting( Object *unit )
	{
		SquadUpdate *su = SquadUpdate::getSquadUpdate( unit );
		if( su == nullptr )
			return FALSE;
		if( su->isInCombat( FIGHTING ) )
			return TRUE;
		std::vector<Object *> soldiers;
		su->getSoldiers( soldiers );
		for( size_t i = 0; i < soldiers.size(); ++i )
		{
			AIUpdateInterface *ai = soldiers[i]->getAIUpdateInterface();
			if( ai != nullptr && ai->isAttacking() )
				return TRUE;
		}
		return FALSE;
	}

	/// Tiberium Project @bugfix (12.02) a unit busy with an ability of its own (a Beam Cannon charging an Obelisk, a bombard
	/// setting up): idle to its AI, but not free for a wave, a push or a defence, which would end the ability
	Bool usingAbility( Object *unit )
	{
		if( unit->testStatus( OBJECT_STATUS_IS_USING_ABILITY ) )
			return TRUE;
		static const NameKeyType fire = NAMEKEY( "FireWeaponAbilityUpdate" );
		for( BehaviorModule **m = unit->getBehaviorModules(); *m != nullptr; ++m )
			if( (*m)->getModuleNameKey() == fire && static_cast<FireWeaponAbilityUpdate *>( *m )->isActive() )
				return TRUE;
		return FALSE;
	}

	/// Tiberium Project @feature (12.16) a kind of structure that brings squads' dead back (SquadReinforceUpdate)
	Bool refillsSquads( const ThingTemplate *tmpl )
	{
		static const NameKeyType refill = NAMEKEY( "SquadReinforceUpdate" );
		return hasBehavior( tmpl, refill );
	}

	/// Tiberium Project @feature (12.16) whether a squad stands by the structure that refills it (its middle well within
	/// the structure's reach of its edge: its soldiers' middle moves as they stand)
	Bool standsBy( const Object *squad, const Object *structure, const SquadReinforceUpdate *refiller )
	{
		const Real reach = refiller->getReinforceRadius() * 0.8f;
		return ThePartitionManager->getDistanceSquared( structure, squad, FROM_BOUNDINGSPHERE_2D ) <= reach * reach;
	}

	/// Tiberium Project @feature (12.16) a squad sent to stand by the structure that refills it: halfway into its reach,
	/// on the squad's side of it
	void goRefill( Object *squad, const Object *structure, const SquadReinforceUpdate *refiller )
	{
		const Coord3D *from = structure->getPosition();
		Real dx = squad->getPosition()->x - from->x;
		Real dy = squad->getPosition()->y - from->y;
		const Real len = WWMath::Sqrt( dx * dx + dy * dy );
		if( len > 0.0f )
		{
			dx /= len;
			dy /= len;
		}
		else
		{
			dx = 1.0f;
			dy = 0.0f;
		}
		const Real out = structure->getGeometryInfo().getBoundingCircleRadius() + refiller->getReinforceRadius() * 0.5f;
		Coord3D to;
		to.x = from->x + dx * out;
		to.y = from->y + dy * out;
		to.z = TheTerrainLogic->getGroundHeight( to.x, to.y );
		AIUpdateInterface *ai = squad->getAIUpdateInterface();
		if( ai != nullptr )
			ai->aiMoveToPosition( &to, CMD_FROM_AI );
	}

	/// Tiberium Project @bugfix (12.16) whether a unit of the AI's could fight a victim, after moving if need be; a squad
	/// fights through its soldiers, and is fought through them
	Bool canFight( Object *unit, Object *victim )
	{
		std::vector<Object *> shooters, targets;
		if( SquadUpdate *squad = SquadUpdate::getSquadUpdate( unit ) )
			squad->getSoldiers( shooters );
		else
			shooters.push_back( unit );
		if( SquadUpdate *squad = SquadUpdate::getSquadUpdate( victim ) )
			squad->getSoldiers( targets );
		else
			targets.push_back( victim );
		for( size_t i = 0; i < shooters.size(); ++i )
		{
			// (getAbleToAttackSpecificObject wants isAbleToAttack asked first)
			if( !shooters[i]->isAbleToAttack() )
				continue;
			for( size_t k = 0; k < targets.size(); ++k )
				if( shooters[i]->getAbleToAttackSpecificObject( ATTACK_NEW_TARGET, targets[k], CMD_FROM_AI ) != ATTACKRESULT_NOT_POSSIBLE )
					return TRUE;
		}
		return FALSE;
	}

	/// Tiberium Project @bugfix (12.16) a danger its defence can meet: one at least of its units could fight it; not a
	/// squad's own object, whose soldiers stand for it (a Nod Shadow squad's soldiers are always stealthed, its object is
	/// not: up to 21 of GDI's units were sent after it every 2 seconds for a minute and more, none able to fire at it)
	class PartitionFilterFightable : public PartitionFilter
	{
	public:
		PartitionFilterFightable( const std::vector<Object *> &units ) : m_units( units ) { }
		virtual Bool allow( Object *other ) override
		{
			if( SquadUpdate::getSquadUpdate( other ) != nullptr )
				return FALSE;
			for( size_t i = 0; i < m_units.size(); ++i )
				if( canFight( m_units[i], other ) )
					return TRUE;
			return FALSE;
		}
#if defined(RTS_DEBUG)
		virtual const char* debugGetName() override { return "PartitionFilterFightable"; }
#endif
	private:
		const std::vector<Object *> &m_units;
	};

	/// what the player has, looked over once
	struct Muster
	{
		std::vector<Object *> soldiers;
		std::vector<Object *> structures;
		std::vector<Object *> base;				///< Tiberium Project (12.02) its structures that are part of its base (partOfBase)
		std::vector<Object *> producers;	///< its factories (and deployed Crawlers)
		std::vector<Object *> deployers;	///< what deploys into a factory (C&C4's Crawlers, packed up)
		Int dozers = 0;										///< its builders
	};

	/// whether a unit button on these pages waits for the upgrade (a tech tier: it opens up more units)
	Bool opensUnits( const CommandSet *const *pages, Int pageCount, const UpgradeTemplate *up )
	{
		for( Int u = 0; u < MAX_COMMANDS_PER_SET * pageCount; ++u )
		{
			const CommandButton *other = pages[ u / MAX_COMMANDS_PER_SET ]->getCommandButton( u % MAX_COMMANDS_PER_SET );
			if( other != nullptr && other->getCommandType() == GUI_COMMAND_UNIT_BUILD && ( other->getOptions() & NEED_UPGRADE )
					&& other->getUpgradeTemplate() == up )
				return TRUE;
		}
		return FALSE;
	}

	/// the ReplaceSelfUpdate that turns obj into a factory, if it has one
	ReplaceSelfUpdate *deploysIntoFactory( Object *obj )
	{
		static const NameKeyType key = NAMEKEY( "ReplaceSelfUpdate" );
		ReplaceSelfUpdate *replace = (ReplaceSelfUpdate *)obj->findUpdateModule( key );
		if( replace == nullptr || replace->getReplacePower() == nullptr )
			return nullptr;
		const ThingTemplate *into = TheThingFactory->findTemplate( replace->getReplacementName() );
		if( into == nullptr )
			return nullptr;
		static const NameKeyType production = NAMEKEY( "ProductionUpdate" );
		const ModuleInfo &modules = into->getBehaviorModuleInfo();
		for( Int i = 0; i < modules.getCount(); ++i )
		{
			if( NAMEKEY( modules.getNthName( i ) ) == production )
				return replace;
		}
		return nullptr;
	}

	/// Tiberium Project @bugfix (12.02) whether a structure is part of a base: not one of Zero Hour's conservative buildings,
	/// which its own AI leaves out of a base's bounds (its captured tech buildings out in the field; the converter's Kane's
	/// Wrath foxholes, which a rifle squad digs where it fights and anyone may use after). Measured: four in ten of the
	/// defences in the AI games on Golden Oasis went to foxholes, some as far as 1500 from the base
	Bool partOfBase( const Object *obj )
	{
		return obj->isKindOf( KINDOF_STRUCTURE ) && !obj->isKindOf( KINDOF_CONSERVATIVE_BUILDING );
	}

	void musterOne( Object *obj, void *data )
	{
		Muster *muster = (Muster *)data;
		if( obj->isEffectivelyDead() || obj->isKindOf( KINDOF_PROJECTILE ) )
			return;
		if( obj->isKindOf( KINDOF_STRUCTURE ) && !obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
		{
			muster->structures.push_back( obj );
			if( partOfBase( obj ) )
				muster->base.push_back( obj );
		}
		// (a vehicle that deploys into a factory is a deployer first, even with production of its own: an MCV that
		// buys its upgrades itself)
		if( !obj->isKindOf( KINDOF_STRUCTURE ) && !obj->isContained() && deploysIntoFactory( obj ) != nullptr )
			muster->deployers.push_back( obj );
		else if( obj->getProductionUpdateInterface() != nullptr && !obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			muster->producers.push_back( obj );
		if( isSoldier( obj ) )
			muster->soldiers.push_back( obj );
		if( obj->isKindOf( KINDOF_DOZER ) )
			++muster->dozers;
	}

	/// Tiberium Project (12.16) its factories by kind (a war factory, a barracks, an airfield), those being built too, and
	/// whether a factory or a power plant is being built
	const KindOfType FACTORY_KINDS[] = { KINDOF_FS_WARFACTORY, KINDOF_FS_BARRACKS, KINDOF_FS_AIRFIELD };
	const Int FACTORY_KIND_COUNT = (Int)( sizeof( FACTORY_KINDS ) / sizeof( FACTORY_KINDS[0] ) );
	struct Factories
	{
		Int have[ 3 ];
		Bool building;
	};

	void countFactory( Object *obj, void *data )
	{
		Factories *f = (Factories *)data;
		if( obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_STRUCTURE ) )
			return;
		Bool factory = FALSE;
		for( Int k = 0; k < FACTORY_KIND_COUNT; ++k )
			if( obj->isKindOf( FACTORY_KINDS[k] ) )
			{
				++f->have[k];
				factory = TRUE;
			}
		if( ( factory || obj->isKindOf( KINDOF_FS_POWER ) ) && obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			f->building = TRUE;
	}

	/// Tiberium Project (12.16) a weapon's damage a shot against an armour, its further damage (FollowUp) with it; none of
	/// a weapon's own that kills its firer (a Fanatic's: its damage is its own death), nor any that takes no health
	Real shotDamage( const WeaponTemplate *weapon, const ArmorTemplate *armor, Int depth = 0 )
	{
		const WeaponBonus bonus;
		Real damage = 0.0f;
		// (only what takes health: not a flamethrower's killing of a building's garrison, a subdual, a heal)
		const DamageType type = weapon->getDamageType();
		if( ( weapon->getAffectsMask() & WEAPON_KILLS_SELF ) == 0 && IsHealthDamagingDamage( type ) && type != DAMAGE_HEALING )
			damage = armor != nullptr ? armor->adjustDamage( type, weapon->getPrimaryDamage( bonus ) ) : weapon->getPrimaryDamage( bonus );
		const std::vector<WeaponFollowUp> &followUps = weapon->getFollowUps();
		for( size_t i = 0; i < followUps.size() && depth < 2 && TheWeaponStore != nullptr; ++i )
		{
			const WeaponTemplate *then = TheWeaponStore->findWeaponTemplate( followUps[i].m_weaponName );
			if( then != nullptr && then != weapon )
				damage += (Real)max( followUps[i].m_count, 1 ) * shotDamage( then, armor, depth + 1 );
		}
		return damage;
	}

	/// a weapon's damage a second against an armour, its clip's reload counted and the middle of its delays taken (no
	/// random number drawn); none where it cannot fire at such a target, on the ground or in the air
	Real weaponDps( const WeaponTemplate *weapon, const ArmorTemplate *armor, Bool airborne )
	{
		if( weapon == nullptr )
			return 0.0f;
		const Int anti = weapon->getAntiMask();
		if( airborne ? ( anti & ( WEAPON_ANTI_AIRBORNE_VEHICLE | WEAPON_ANTI_AIRBORNE_INFANTRY ) ) == 0 : ( anti & WEAPON_ANTI_GROUND ) == 0 )
			return 0.0f;
		const WeaponBonus bonus;
		const Real damage = shotDamage( weapon, armor );
		Real frames = 0.5f * (Real)( weapon->getMinDelayBetweenShots() + weapon->getMaxDelayBetweenShots() );
		const Int clip = weapon->getClipSize();
		// (a clip reloaded only at its airfield, or never: half a minute a clip, the trip there and back)
		if( clip > 0 )
			frames += ( weapon->getReloadType() == AUTO_RELOAD ? (Real)weapon->getClipReloadTime( bonus )
				: (Real)( 30 * LOGICFRAMES_PER_SECOND ) ) / (Real)clip;
		return damage * (Real)LOGICFRAMES_PER_SECOND / max( frames, 1.0f );
	}

	/// a squad kind's soldiers, as its SpawnBehavior makes them (none for any other kind)
	void squadSoldiers( const ThingTemplate *kind, std::vector<const ThingTemplate *> &soldiers )
	{
		soldiers.clear();
		if( !isSquadTemplate( kind ) )
			return;
		static const NameKeyType spawn = NAMEKEY( "SpawnBehavior" );
		const ModuleInfo &modules = kind->getBehaviorModuleInfo();
		for( Int i = 0; i < modules.getCount(); ++i )
		{
			if( NAMEKEY( modules.getNthName( i ) ) != spawn )
				continue;
			const SpawnBehaviorModuleData *data = (const SpawnBehaviorModuleData *)modules.getNthData( i );
			const Int names = (Int)data->m_spawnTemplateNameData.size();
			for( Int n = 0; n < data->m_spawnNumberData && names > 0; ++n )
			{
				const ThingTemplate *soldier = TheThingFactory->findTemplate( data->m_spawnTemplateNameData[ n % names ] );
				if( soldier != nullptr )
					soldiers.push_back( soldier );
			}
		}
	}

	/// a kind's damage a second against an armour: its best weapon's (of its usual set, one it takes up by itself: not a
	/// commando's charges, used only when ordered), a squad's with its soldiers'; its data's own where it gives one
	/// (AIWorthDamagePerSecond, from SAGE's ConquerMetricsOverrideDPS)
	Real kindDps( const ThingTemplate *kind, const ArmorTemplate *armor, Bool airborne )
	{
		// (its data's own worth where its weapons would misstate it: SAGE's conquer metrics overrides)
		if( kind->getAIWorthDamagePerSecond() > 0.0f )
		{
			if( airborne && !kind->getAIWorthAntiAir() )
				return 0.0f;
			return armor != nullptr ? armor->adjustDamage( kind->getAIWorthDamageType(), kind->getAIWorthDamagePerSecond() )
				: kind->getAIWorthDamagePerSecond();
		}
		Real dps = 0.0f;
		const WeaponTemplateSet *set = kind->findWeaponTemplateSet( WeaponSetFlags() );
		for( Int slot = 0; set != nullptr && slot < WEAPONSLOT_COUNT; ++slot )
			if( set->getNthCommandSourceMask( (WeaponSlotType)slot ) != 0 )
				dps = max( dps, weaponDps( set->getNth( (WeaponSlotType)slot ), armor, airborne ) );
		std::vector<const ThingTemplate *> soldiers;
		squadSoldiers( kind, soldiers );
		for( size_t i = 0; i < soldiers.size(); ++i )
			if( soldiers[i] != kind )
				dps += kindDps( soldiers[i], armor, airborne );
		return dps;
	}

	/// a kind's health as its body gives it (a body built on the active body's), a squad's its soldiers' together; and
	/// its armour, a squad's its first soldier's
	Real kindHealth( const ThingTemplate *kind, const ArmorTemplate **armor )
	{
		std::vector<const ThingTemplate *> soldiers;
		squadSoldiers( kind, soldiers );
		if( !soldiers.empty() )
		{
			Real health = 0.0f;
			const ArmorTemplate *first = nullptr;
			for( size_t i = 0; i < soldiers.size(); ++i )
			{
				const ArmorTemplate *one = nullptr;
				health += soldiers[i] != kind ? kindHealth( soldiers[i], &one ) : 0.0f;
				if( i == 0 )
					first = one;
			}
			*armor = first;
			return health;
		}
		const ArmorTemplateSet *set = kind->findArmorTemplateSet( ArmorSetFlags() );
		*armor = set != nullptr ? set->getArmorTemplate() : nullptr;
		static const NameKeyType active = NAMEKEY( "ActiveBody" ), highlander = NAMEKEY( "HighlanderBody" ),
			undead = NAMEKEY( "UndeadBody" ), structure = NAMEKEY( "StructureBody" );
		const ModuleInfo &modules = kind->getBehaviorModuleInfo();
		for( Int i = 0; i < modules.getCount(); ++i )
		{
			const NameKeyType name = NAMEKEY( modules.getNthName( i ) );
			if( name == active || name == highlander || name == undead || name == structure )
				return ( (const ActiveBodyModuleData *)modules.getNthData( i ) )->m_maxHealth;
		}
		return 0.0f;
	}

	/// the enemy's army as its production weighs it: each kind of unit with its armour, whether it flies, its health and
	/// how much of it there is (its price, counted for every one), in the order first met
	struct EnemyKind
	{
		const ThingTemplate *kind;
		const ArmorTemplate *armor;
		Bool airborne;
		Real health;
		Real worth;
		Real count;
	};
	struct EnemyArmy
	{
		std::vector<EnemyKind> kinds;
		Real worth;
	};

	void weighEnemy( Object *obj, void *data )
	{
		EnemyArmy *army = (EnemyArmy *)data;
		if( obj->isEffectivelyDead() || obj->isContained() || obj->isKindOf( KINDOF_STRUCTURE ) || obj->isKindOf( KINDOF_PROJECTILE )
				|| obj->isKindOf( KINDOF_DOZER ) || obj->isKindOf( KINDOF_HARVESTER ) || obj->getBodyModule() == nullptr
				|| SquadUpdate::getSquadUpdate( obj ) != nullptr || !obj->getTemplate()->canPossiblyHaveAnyWeapon() )
			return;
		const ThingTemplate *kind = obj->getTemplate();
		// (a squad's soldier is worth his share of the squad)
		Object *squad = SquadUpdate::getSquadOf( obj );
		Real worth = (Real)kind->calcCostToBuild( obj->getControllingPlayer() );
		if( squad != nullptr )
		{
			SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
			std::vector<Object *> soldiers;
			if( su != nullptr )
				su->getSoldiers( soldiers );
			worth = (Real)squad->getTemplate()->calcCostToBuild( obj->getControllingPlayer() ) / (Real)max( (Int)soldiers.size(), 1 );
		}
		const Bool airborne = obj->isKindOf( KINDOF_AIRCRAFT );
		for( size_t i = 0; i < army->kinds.size(); ++i )
			if( army->kinds[i].kind == kind && army->kinds[i].airborne == airborne )
			{
				army->kinds[i].worth += worth;
				army->kinds[i].count += 1.0f;
				army->worth += worth;
				return;
			}
		EnemyKind entry;
		entry.kind = kind;
		const ArmorTemplateSet *armor = kind->findArmorTemplateSet( ArmorSetFlags() );
		entry.armor = armor != nullptr ? armor->getArmorTemplate() : nullptr;
		entry.airborne = airborne;
		entry.health = max( obj->getBodyModule()->getMaxHealth(), 1.0f );
		entry.worth = worth;
		entry.count = 1.0f;
		army->kinds.push_back( entry );
		army->worth += worth;
	}

	/// a kind's worth against that army (Kane's Wrath's AI picks its units by such a measure, its conquer metrics: damage
	/// a second by damage type against the enemy's armour, by what it can hit): what it destroys, the share of the army
	/// it would kill a second, its kinds in their shares of its worth; what it suffers, the damage a second the army deals
	/// it for each of the army's dollars; its health. As Lanchester has an army's strength, its damage times its health,
	/// for its price squared (as many again for the same money); what the army cannot hurt at all is reckoned as hurt a
	/// little (SUFFERED_LEAST)
	Real worthAgainst( const ThingTemplate *kind, const EnemyArmy &army, const Player *player )
	{
		if( army.worth <= 0.0f )
			return 0.0f;
		const ArmorTemplate *armor = nullptr;
		const Real health = max( kindHealth( kind, &armor ), 1.0f );
		const Bool flies = kind->isKindOf( KINDOF_AIRCRAFT );
		Real destroyed = 0.0f, suffered = 0.0f;
		for( size_t i = 0; i < army.kinds.size(); ++i )
		{
			const EnemyKind &e = army.kinds[i];
			const Real share = e.worth / army.worth;
			destroyed += share * kindDps( kind, e.armor, e.airborne ) / e.health;
			if( e.worth > 0.0f )
				suffered += share * kindDps( e.kind, armor, flies ) * e.count / e.worth;
		}
		const Real cost = (Real)max( kind->calcCostToBuild( player ), 1 );
		return destroyed * health / max( suffered, SUFFERED_LEAST ) / ( cost * cost );
	}

	/// the enemy army its production weighs: its chosen enemy's, else every enemy's
	void weighEnemyArmy( const Player *player, const Player *enemy, EnemyArmy *army )
	{
		army->kinds.clear();
		army->worth = 0.0f;
		for( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
		{
			Player *other = ThePlayerList->getNthPlayer( i );
			if( other == nullptr || other == player || ( enemy != nullptr && other != enemy ) )
				continue;
			if( player->getRelationship( other->getDefaultTeam() ) != ENEMIES || other->isPlayerObserver() )
				continue;
			other->iterateObjects( weighEnemy, army );
		}
	}

	/// Tiberium Project @feature (12.16) a factory's pick by its worth against the enemy's army, as Kane's Wrath's AI picks
	/// (its personalities' unit builder: a hard AI the best, give or take a spread of 0.25 of the range between the worst
	/// and the best; a normal one among the better half, an easy one among the worse half); without an enemy army to
	/// weigh, or with every pick worth the same, any of them, as before. Sets *rank to the pick's place in that range.
	const ThingTemplate *pickUnit( const std::vector<const ThingTemplate *> &choices, const EnemyArmy &army,
		const Player *player, GameDifficulty difficulty, Real *rank )
	{
		*rank = -1.0f;
		std::vector<Real> worth( choices.size(), 0.0f );
		Real lo = 0.0f, hi = 0.0f;
		for( size_t i = 0; i < choices.size(); ++i )
		{
			worth[i] = worthAgainst( choices[i], army, player );
			lo = i == 0 ? worth[i] : min( lo, worth[i] );
			hi = i == 0 ? worth[i] : max( hi, worth[i] );
		}
		if( army.worth <= 0.0f || hi <= lo || hi - lo <= 0.001f * hi )
			return choices[ GameLogicRandomValue( 0, (Int)choices.size() - 1 ) ];
		Real target;
		if( difficulty == DIFFICULTY_HARD )
		{
			// (four even draws summed: near enough a normal spread, its deviation made 0.25)
			Real sum = 0.0f;
			for( Int d = 0; d < 4; ++d )
				sum += GameLogicRandomValueReal( 0.0f, 1.0f );
			target = 1.0f - WWMath::Fabs( ( sum - 2.0f ) * 0.433f );
		}
		else if( difficulty == DIFFICULTY_EASY )
			target = GameLogicRandomValueReal( 0.0f, 0.5f );
		else
			target = GameLogicRandomValueReal( 0.5f, 1.0f );
		size_t best = 0;
		Real bestGap = 2.0f;
		for( size_t i = 0; i < choices.size(); ++i )
		{
			const Real r = ( worth[i] - lo ) / ( hi - lo );
			const Real gap = WWMath::Fabs( r - target );
			if( gap < bestGap )
			{
				best = i;
				bestGap = gap;
				*rank = r;
			}
		}
		return choices[ best ];
	}

	/// Tiberium Project @feature (12.16) a unit's health (a squad's soldiers' together), its share of its full health (a
	/// squad's of its full strength: its missing soldiers count), and whether it fights: it, or one of its soldiers, is
	/// attacking or was hurt lately
	struct UnitHealth
	{
		Real health;
		Real share;
		Bool fighting;
	};
	UnitHealth unitHealth( Object *unit, UnsignedInt now )
	{
		UnitHealth h;
		h.health = 0.0f;
		h.share = 1.0f;
		h.fighting = FALSE;
		std::vector<Object *> parts;
		SquadUpdate *squad = SquadUpdate::getSquadUpdate( unit );
		if( squad != nullptr )
			squad->getSoldiers( parts );
		else
			parts.push_back( unit );
		Real most = 0.0f;
		for( size_t i = 0; i < parts.size(); ++i )
		{
			const BodyModuleInterface *body = parts[i]->getBodyModule();
			if( body == nullptr )
				continue;
			h.health += body->getHealth();
			most += body->getMaxHealth();
			const UnsignedInt *hurt = body->getLastDamageTimestamp();
			if( hurt != nullptr && *hurt <= now && now - *hurt <= FIGHTING )
				h.fighting = TRUE;
			const AIUpdateInterface *ai = parts[i]->getAIUpdateInterface();
			if( ai != nullptr && ai->isAttacking() )
				h.fighting = TRUE;
		}
		if( squad != nullptr )
		{
			const ArmorTemplate *armor = nullptr;
			most = max( most, kindHealth( unit->getTemplate(), &armor ) );
			if( squad->isInCombat( FIGHTING ) )
				h.fighting = TRUE;
		}
		const AIUpdateInterface *ai = unit->getAIUpdateInterface();
		if( ai != nullptr && ai->isAttacking() )
			h.fighting = TRUE;
		h.share = most > 0.0f ? h.health / most : 1.0f;
		return h;
	}

	/// Tiberium Project @feature (12.16) how far a structure mends a unit standing by it: an AutoHealBehavior that starts
	/// active and heals round it what the unit is (C&C4's deployed Crawlers' repair: 240); for a squad, a structure that
	/// refills it and is working (Kane's Wrath's barracks, Armory, Secret Shrine); 0 where it mends none
	Real mendingReach( Object *structure, Object *unit )
	{
		if( SquadUpdate::getSquadUpdate( unit ) != nullptr )
		{
			SquadReinforceUpdate *refiller = SquadReinforceUpdate::find( structure );
			if( refiller != nullptr && refiller->getHold() == REINFORCE_WORKING && refiller->serves( unit ) )
				return refiller->getReinforceRadius();
		}
		static const NameKeyType key = NAMEKEY( "AutoHealBehavior" );
		const ModuleInfo &modules = structure->getTemplate()->getBehaviorModuleInfo();
		for( Int i = 0; i < modules.getCount(); ++i )
		{
			if( NAMEKEY( modules.getNthName( i ) ) != key )
				continue;
			const AutoHealBehaviorModuleData *d = (const AutoHealBehaviorModuleData *)modules.getNthData( i );
			if( d != nullptr && d->m_initiallyActive && d->m_radius > 0.0f && d->m_healingAmount > 0
					&& unit->isAnyKindOf( d->m_kindOf ) && !unit->isAnyKindOf( d->m_forbiddenKindOf ) )
				return d->m_radius;
		}
		return 0.0f;
	}

	/// Tiberium Project @feature (12.16) whether a unit is being decommissioned (a squad: one of its soldiers)
	Bool beingDecommissioned( Object *unit )
	{
		if( TiberiumStart::isBeingDecommissioned( unit ) )
			return TRUE;
		SquadUpdate *squad = SquadUpdate::getSquadUpdate( unit );
		if( squad == nullptr )
			return FALSE;
		std::vector<Object *> soldiers;
		squad->getSoldiers( soldiers );
		for( size_t i = 0; i < soldiers.size(); ++i )
			if( TiberiumStart::isBeingDecommissioned( soldiers[i] ) )
				return TRUE;
		return FALSE;
	}

	/// Tiberium Project @feature (12.16) one of a fight's fighters: its kind, armour, whether it flies, its health
	struct Fighter
	{
		const ThingTemplate *kind;
		const ArmorTemplate *armor;
		Bool airborne;
		Real health;
	};
	typedef std::map<std::pair<std::pair<const ThingTemplate *, const ArmorTemplate *>, Int>, Real> DpsCache;

	/// what fights within reach of an object that the filters let through (soldiers, not their squads' objects; armed
	/// units and structures, by the filters)
	void gatherFighters( Object *at, Real reach, PartitionFilter **filters, std::vector<Fighter> &out )
	{
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( at, reach, FROM_CENTER_2D, filters );
		MemoryPoolObjectHolder hold( iter );
		for( Object *obj = iter->first(); obj != nullptr; obj = iter->next() )
		{
			if( SquadUpdate::getSquadUpdate( obj ) != nullptr || obj->isContained() )
				continue;
			const BodyModuleInterface *body = obj->getBodyModule();
			if( body == nullptr || body->getHealth() <= 0.0f )
				continue;
			Fighter f;
			f.kind = obj->getTemplate();
			f.armor = nullptr;
			kindHealth( f.kind, &f.armor );
			f.airborne = obj->isAirborneTarget();
			f.health = body->getHealth();
			out.push_back( f );
		}
	}

	/// a side's damage a second against the other: each of its fighters' against the other's armours, in the shares of
	/// the other's health
	Real sideDps( const std::vector<Fighter> &side, const std::vector<Fighter> &other, DpsCache &cache )
	{
		Real total = 0.0f;
		for( size_t j = 0; j < other.size(); ++j )
			total += other[j].health;
		if( total <= 0.0f )
			return 0.0f;
		Real dps = 0.0f;
		for( size_t i = 0; i < side.size(); ++i )
		{
			for( size_t j = 0; j < other.size(); ++j )
			{
				const DpsCache::key_type key( std::make_pair( side[i].kind, other[j].armor ), other[j].airborne ? 1 : 0 );
				DpsCache::const_iterator it = cache.find( key );
				const Real d = it != cache.end() ? it->second
					: ( cache[key] = kindDps( side[i].kind, other[j].armor, other[j].airborne ) );
				dps += d * other[j].health / total;
			}
		}
		return dps;
	}

	/// Tiberium Project @feature (12.16) the fight about a unit of player's: its side's power (its own and its allies')
	/// over the enemy's within reach, Lanchester's: a side's damage a second against the other times its health (C&C4's
	/// unit managers retreat below their RetreatPowerAdvantage of it); a great number where the enemy has none
	Real fightPower( Player *player, Object *at, DpsCache &cache )
	{
		PartitionFilterPlayerAffiliation friendly( player, ALLOW_ALLIES, true );
		PartitionFilterPlayerAffiliation hostile( player, ALLOW_ALLIES | ALLOW_NEUTRAL, false );
		PartitionFilterAlive alive;
		PartitionFilterRejectByObjectStatus hidden( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_STEALTHED ),
			MAKE_OBJECT_STATUS_MASK2( OBJECT_STATUS_DETECTED, OBJECT_STATUS_DISGUISED ) );
		PartitionFilterDangerous dangerous;
		PartitionFilter *ours[] = { &friendly, &alive, &dangerous, nullptr };
		PartitionFilter *theirs[] = { &hostile, &alive, &hidden, &dangerous, nullptr };
		std::vector<Fighter> us, them;
		gatherFighters( at, FIGHT_REACH, ours, us );
		gatherFighters( at, FIGHT_REACH, theirs, them );
		Real ourHealth = 0.0f, theirHealth = 0.0f;
		for( size_t i = 0; i < us.size(); ++i )
			ourHealth += us[i].health;
		for( size_t i = 0; i < them.size(); ++i )
			theirHealth += them[i].health;
		const Real theirPower = sideDps( them, us, cache ) * theirHealth;
		if( theirPower <= 0.0f )
			return 1000.0f;
		return sideDps( us, them, cache ) * ourHealth / theirPower;
	}

	/// the enemy building nearest pos: of enemy if it has one, else of any enemy of player; else the
	/// nearest enemy unit; FALSE when there is no enemy at all
	struct Nearest
	{
		const Player *player;
		const Player *only;
		Coord3D from;
		Bool structuresOnly;
		Real best;
		Coord3D at;
		Bool found;
		const Object *what;		///< Tiberium Project (12.02) what is there (the test's log)
	};

	void nearestOne( Object *obj, void *data )
	{
		Nearest *n = (Nearest *)data;
		if( obj->isEffectivelyDead() || obj->isKindOf( KINDOF_PROJECTILE ) || obj->isContained() || !obj->isSelectable() )
			return;
		// (Tiberium Project @bugfix (12.02) a building that is part of the enemy's base: its waves and pushes went for its empty
		// foxholes out in the field)
		if( n->structuresOnly ? !partOfBase( obj ) : obj->isKindOf( KINDOF_STRUCTURE ) )
			return;
		if( obj->testStatus( OBJECT_STATUS_STEALTHED ) && !obj->testStatus( OBJECT_STATUS_DETECTED ) )
			return;
		const Coord3D *pos = obj->getPosition();
		const Real d = ( pos->x - n->from.x ) * ( pos->x - n->from.x ) + ( pos->y - n->from.y ) * ( pos->y - n->from.y );
		if( d < n->best )
		{
			n->best = d;
			n->at = *pos;
			n->found = TRUE;
			n->what = obj;
		}
	}

	Bool nearestEnemy( const Player *player, const Player *enemy, const Coord3D &from, Coord3D *at, const Object **what = nullptr )
	{
		for( Int pass = 0; pass < 3; ++pass )
		{
			Nearest n;
			n.player = player;
			n.only = pass == 0 ? enemy : nullptr;
			n.from = from;
			n.structuresOnly = pass < 2;
			n.best = HUGE_DIST * HUGE_DIST;
			n.found = FALSE;
			n.what = nullptr;
			if( pass == 0 && enemy == nullptr )
				continue;
			for( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
			{
				Player *other = ThePlayerList->getNthPlayer( i );
				if( other == nullptr || other == player || ( n.only != nullptr && other != n.only ) )
					continue;
				if( player->getRelationship( other->getDefaultTeam() ) != ENEMIES || other->isPlayerObserver() )
					continue;
				other->iterateObjects( nearestOne, &n );
			}
			if( n.found )
			{
				*at = n.at;
				if( what != nullptr )
					*what = n.what;
				return TRUE;
			}
		}
		return FALSE;
	}

	Real distanceSquared( const Coord3D &a, const Coord3D *b )
	{
		return ( a.x - b->x ) * ( a.x - b->x ) + ( a.y - b->y ) * ( a.y - b->y );
	}

	/// Tiberium Project @feature (12.16) with the stance its task wants, for a unit that has stances (Kane's Wrath's and
	/// C&C4's; Zero Hour's have none, and keep their behaviour): an attack goes after what it meets (aggressive), a
	/// defence or a node held goes a way and comes back (guard)
	void attackMove( const std::vector<Object *> &units, const Coord3D &to, StanceType stance )
	{
		if( units.empty() )
			return;
		for( size_t i = 0; i < units.size(); ++i )
		{
			AIUpdateInterface *ai = units[i]->getAIUpdateInterface();
			if( ai != nullptr && ai->canTakeStance( stance ) && ai->getStance() != stance )
				ai->setStance( stance );
		}
		AIGroupPtr group = TheAI->createGroup();
		if( !group )
			return;
		for( size_t i = 0; i < units.size(); ++i )
			group->add( units[i] );
		Coord3D at = to;
		at.z = TheTerrainLogic->getGroundHeight( at.x, at.y );
		group->groupAttackMoveToPosition( &at, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI );
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature where its base is: its build list's middle, else its buildings', else its start */
//----------------------------------------------------------------------------------------------------------
Bool AISkirmishPlayer::getCommandBase( Coord3D *pos ) const
{
	if( m_baseCenterSet )
	{
		*pos = m_baseCenter;
		return TRUE;
	}
	AsciiString name;
	name.format( "Player_%d_Start", m_player->getMpStartIndex() + 1 );
	Waypoint *start = TheTerrainLogic != nullptr ? TheTerrainLogic->getWaypointByName( name ) : nullptr;
	if( start != nullptr )
	{
		*pos = *start->getLocation();
		return TRUE;
	}
	return FALSE;
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature its army: defend, attack in waves, push (see the top of this file) */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::commandArmy()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if( now < m_nextArmyFrame || m_player == nullptr || !m_player->isPlayerActive() )
		return;
	m_nextArmyFrame = now + ARMY_PERIOD;

	Muster muster;
	m_player->iterateObjects( musterOne, &muster );

	// (Tiberium Project @bugfix (12.02) its base's buildings: partOfBase)
	Coord3D base;
	if( !getCommandBase( &base ) )
	{
		if( muster.base.empty() && muster.soldiers.empty() )
			return;
		base = muster.base.empty() ? *muster.soldiers.front()->getPosition() : *muster.base.front()->getPosition();
	}
	// (a base the build list placed, but whose buildings are gone or were never built: its buildings', if any)
	if( !muster.base.empty() && !m_baseCenterSet )
	{
		Real sx = 0, sy = 0;
		for( size_t i = 0; i < muster.base.size(); ++i )
		{
			sx += muster.base[i]->getPosition()->x;
			sy += muster.base[i]->getPosition()->y;
		}
		base.x = sx / muster.base.size();
		base.y = sy / muster.base.size();
	}

	// the teams its scripts are still gathering: their members are theirs
	std::set<const Team *> gathering;
	for( DLINK_ITERATOR<TeamInQueue> iter = iterate_TeamBuildQueue(); !iter.done(); iter.advance() )
		if( iter.cur()->m_team != nullptr )
			gathering.insert( iter.cur()->m_team );
	for( DLINK_ITERATOR<TeamInQueue> iter = iterate_TeamReadyQueue(); !iter.done(); iter.advance() )
		if( iter.cur()->m_team != nullptr )
			gathering.insert( iter.cur()->m_team );

	// Tiberium Project (12.02) its units dug in (DIG_IN: Kane's Wrath's rifle squads' foxholes) out again once calm: a unit
	// inside a building is not updated, so its own module cannot see it
	for( size_t i = 0; i < muster.structures.size(); ++i )
		AIAbilityUseUpdate::checkFoxhole( muster.structures[i] );

	// Tiberium Project (12.16) its fights afield, by C&C4's unit managers' rules (a side with a Tiberium start): what is
	// losing falls back, its injured come home, and what would die before long is decommissioned; the injured are kept
	// from its waves and pushes
	std::set<ObjectID> injured;
	const PlayerTemplate *sideTemplate = m_player->getPlayerTemplate();
	if( sideTemplate != nullptr && sideTemplate->getStartArrivalCount() > 0 )
		commandFights( base, muster.soldiers, muster.structures, muster.producers, muster.deployers, gathering, injured, now );

	// who is idle, and since when
	std::vector<Object *> idleHome, freeHome, freeAfield, waitingHome;
	std::set<ObjectID> seen;
	UnsignedInt oldestFree = now;
	for( size_t i = 0; i < muster.soldiers.size(); ++i )
	{
		Object *unit = muster.soldiers[i];
		seen.insert( unit->getID() );
		AIUpdateInterface *ai = unit->getAIUpdateInterface();
		const Bool home = distanceSquared( base, unit->getPosition() ) <= HOME * HOME;
		// idle, or standing guard at home (where its scripts' teams wait between their orders): its to command
		const StateID state = ai->getCurrentStateID();
		const Bool guarding = home && ( state == AI_GUARD || state == AI_GUARD_RETALIATE ) && !ai->isAttacking();
		if( !( ai->isIdle() || guarding ) || isSquadFighting( unit ) || gathering.count( unit->getTeam() ) > 0 || usingAbility( unit ) )
		{
			// Tiberium Project @feature (12.16) its scripts' units waiting near home for their team to fill: theirs, but
			// they meet a danger at its base too (measured: dangers went unanswered while such units stood idle at home);
			// their team is not changed, and starts once they are idle again, or after its minute
			if( gathering.count( unit->getTeam() ) > 0 && ( ai->isIdle() || guarding ) && !isSquadFighting( unit ) && !usingAbility( unit )
					&& distanceSquared( base, unit->getPosition() ) <= DEFENDERS * DEFENDERS )
				waitingHome.push_back( unit );
			m_idleSince.erase( unit->getID() );
			continue;
		}
		std::map<ObjectID, UnsignedInt>::iterator it = m_idleSince.find( unit->getID() );
		if( it == m_idleSince.end() )
			it = m_idleSince.insert( std::make_pair( unit->getID(), now ) ).first;
		if( distanceSquared( base, unit->getPosition() ) <= DEFENDERS * DEFENDERS )
			idleHome.push_back( unit );
		if( now - it->second >= FREE_AFTER )
		{
			( home ? freeHome : freeAfield ).push_back( unit );
			if( home )
				oldestFree = min( oldestFree, it->second );
		}
	}
	for( std::map<ObjectID, UnsignedInt>::iterator it = m_idleSince.begin(); it != m_idleSince.end(); )
	{
		if( seen.count( it->first ) == 0 )
			m_idleSince.erase( it++ );
		else
			++it;
	}

	// Tiberium Project (12.16) its squads short of soldiers: to a structure that refills them (no longer free for the rest)
	refillSquads( base, muster.structures, freeHome, freeAfield, idleHome, now );

	// Tiberium Project (12.16) its injured stay at home (they still defend it) until they are mended
	if( !injured.empty() )
	{
		std::vector<Object *> *lists[2] = { &freeHome, &freeAfield };
		for( Int l = 0; l < 2; ++l )
			lists[l]->erase( std::remove_if( lists[l]->begin(), lists[l]->end(), [&injured]( Object *o )
				{ return injured.count( o->getID() ) > 0; } ), lists[l]->end() );
	}

	// the control nodes: its takers kept at their nodes, and new takers sent (they are no longer free for the rest)
	takeNodes( base, freeHome, freeAfield, idleHome, now );

	// Tiberium Project (12.02) its garrisons (a side with a Tiberium start): those holding one are no longer free either
	if( sideTemplate != nullptr && sideTemplate->getStartArrivalCount() > 0 )
		garrisonBuildings( base, freeHome, freeAfield, idleHome, now );

	// defend: an enemy that is a danger at one of its buildings
	// (enemies only: rejecting allies, the neutral and its own, as isLocationSafe does; the filter matches its own
	// player's objects too, so ALLOW_ENEMIES with a match took the AI's own units for intruders)
	PartitionFilterPlayerAffiliation filterEnemy( m_player, ALLOW_ALLIES | ALLOW_NEUTRAL, false );
	PartitionFilterAlive filterAlive;
	PartitionFilterRejectByObjectStatus filterStealth( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_STEALTHED ),
		MAKE_OBJECT_STATUS_MASK2( OBJECT_STATUS_DETECTED, OBJECT_STATUS_DISGUISED ) );
	PartitionFilterDangerous filterDangerous;
	std::vector<Object *> guards = idleHome;
	guards.insert( guards.end(), waitingHome.begin(), waitingHome.end() );
	PartitionFilterFightable filterFightable( guards );
	PartitionFilter *filters[] = { &filterEnemy, &filterAlive, &filterStealth, &filterDangerous, &filterFightable, nullptr };
	Object *threat = nullptr;
	const Object *threatened = nullptr;
	// (Tiberium Project @bugfix (12.02) at a building of its base: partOfBase)
	for( size_t i = 0; i < muster.base.size() && i < 48 && threat == nullptr && !guards.empty(); ++i )
	{
		Object *building = muster.base[i];
		threat = ThePartitionManager->getClosestObject( building, GUARD + building->getGeometryInfo().getBoundingCircleRadius(),
			FROM_BOUNDINGSPHERE_2D, filters );
		threatened = building;
	}
	std::set<ObjectID> defending;
	if( threat != nullptr )
	{
		// the idle units near the danger (else the nearest few) meet it; the rest stay for a wave
		// (Tiberium Project @bugfix (12.16) of those that can fight it)
		const Coord3D at = *threat->getPosition();
		std::vector<Object *> able, defenders;
		for( size_t i = 0; i < guards.size(); ++i )
			if( canFight( guards[i], threat ) )
				able.push_back( guards[i] );
		for( size_t i = 0; i < able.size(); ++i )
			if( distanceSquared( at, able[i]->getPosition() ) <= NEAR_THREAT * NEAR_THREAT )
				defenders.push_back( able[i] );
		if( defenders.empty() )
		{
			// (ties by id: every machine's sort then picks the same units)
			std::vector<Object *> byDistance = able;
			std::sort( byDistance.begin(), byDistance.end(), [&at]( Object *a, Object *b )
				{
					const Real da = distanceSquared( at, a->getPosition() ), db = distanceSquared( at, b->getPosition() );
					return da != db ? da < db : a->getID() < b->getID();
				} );
			for( size_t i = 0; i < byDistance.size() && i < 4; ++i )
				defenders.push_back( byDistance[i] );
		}
		if( TiberiumTest::isActive() && !defenders.empty() )
			TiberiumTest::log( "frame %u: AI player %d defends with %d units (%d waiting for its scripts) against %s at %.0f %.0f (player %d's, team %s, relationship %d), by its %s %.0f from its base", now, (Int)m_player->getPlayerIndex(),
				(Int)defenders.size(), (Int)std::count_if( defenders.begin(), defenders.end(), [&waitingHome]( Object *o )
					{ return std::find( waitingHome.begin(), waitingHome.end(), o ) != waitingHome.end(); } ),
				threat->getTemplate()->getName().str(), at.x, at.y,
				threat->getControllingPlayer() != nullptr ? (Int)threat->getControllingPlayer()->getPlayerIndex() : -1,
				threat->getTeam() != nullptr ? threat->getTeam()->getName().str() : "none", (Int)m_player->getRelationship( threat->getTeam() ),
				threatened->getTemplate()->getName().str(), WWMath::Sqrt( distanceSquared( base, threatened->getPosition() ) ) );
		attackMove( defenders, at, STANCE_GUARD );
		for( size_t i = 0; i < defenders.size(); ++i )
		{
			m_idleSince.erase( defenders[i]->getID() );
			defending.insert( defenders[i]->getID() );
		}
		// (those out in the field push on as before; a wave still goes from what the defence leaves)
	}

	// push: an idle unit out in the field goes on to the enemy building nearest it
	Player *enemy = getAiEnemy();
	if( !freeAfield.empty() )
	{
		Coord3D middle;
		middle.zero();
		for( size_t i = 0; i < freeAfield.size(); ++i )
		{
			middle.x += freeAfield[i]->getPosition()->x;
			middle.y += freeAfield[i]->getPosition()->y;
		}
		middle.x /= freeAfield.size();
		middle.y /= freeAfield.size();
		Coord3D to;
		const Object *goal = nullptr;
		if( nearestEnemy( m_player, enemy, middle, &to, &goal ) )
		{
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d pushes on with %d units to %.0f %.0f (%s)", now, (Int)m_player->getPlayerIndex(),
					(Int)freeAfield.size(), to.x, to.y, goal != nullptr ? goal->getTemplate()->getName().str() : "?" );
			attackMove( freeAfield, to, STANCE_AGGRESSIVE );
			for( size_t i = 0; i < freeAfield.size(); ++i )
				m_idleSince.erase( freeAfield[i]->getID() );
		}
	}

	// attack: a wave from home, once there is strength enough (what the defence took stays)
	std::vector<Object *> wave;
	for( size_t i = 0; i < freeHome.size(); ++i )
		if( defending.count( freeHome[i]->getID() ) == 0 )
			wave.push_back( freeHome[i] );
	freeHome.swap( wave );
	const GameDifficulty difficulty = getAIDifficulty();
	Real wanted = difficulty == DIFFICULTY_EASY ? 3000.0f : difficulty == DIFFICULTY_HARD ? 1500.0f : 2000.0f;
	wanted *= 1.0f + 0.2f * min( m_wavesSent, 10 );
	Real strength = 0.0f;
	for( size_t i = 0; i < freeHome.size(); ++i )
		strength += (Real)freeHome[i]->getTemplate()->calcCostToBuild( m_player );
	const Bool stale = !freeHome.empty() && now - oldestFree >= STALE_AFTER;
	if( TiberiumTest::isActive() && ( now / ARMY_PERIOD ) % 15 == 0 )
	{
		// (and what its soldiers are doing: their AI states, how many in each, and how many in teams being gathered)
		std::map<Int, Int> states;
		Int inGathering = 0;
		for( size_t i = 0; i < muster.soldiers.size(); ++i )
		{
			++states[ (Int)muster.soldiers[i]->getAIUpdateInterface()->getCurrentStateID() ];
			if( gathering.count( muster.soldiers[i]->getTeam() ) > 0 )
				++inGathering;
		}
		AsciiString list;
		for( std::map<Int, Int>::const_iterator it = states.begin(); it != states.end(); ++it )
		{
			AsciiString one;
			one.format( " %d:%d", it->first, it->second );
			list.concat( one );
		}
		TiberiumTest::log( "frame %u: AI player %d: %d soldiers (states%s; %d in teams being gathered), %d idle near home, %d free at home, %d afield, %d defending; strength %.0f of %.0f%s",
			now, (Int)m_player->getPlayerIndex(), (Int)muster.soldiers.size(), list.str(), inGathering, (Int)idleHome.size(), (Int)freeHome.size(),
			(Int)freeAfield.size(), (Int)defending.size(), strength, wanted, stale ? " (stale)" : "" );
	}
	if( freeHome.empty() )
		return;
	const UnsignedInt between = ( difficulty == DIFFICULTY_EASY ? 90 : difficulty == DIFFICULTY_HARD ? 40 : 60 ) * LOGICFRAMES_PER_SECOND;
	if( now - m_lastWaveFrame < between )
		return;
	if( strength < wanted && !( stale && strength >= wanted * 0.4f ) )
		return;
	if( freeHome.size() < 3 && strength < wanted * 1.5f )
		return;
	Coord3D to;
	const Object *goal = nullptr;
	if( !nearestEnemy( m_player, enemy, base, &to, &goal ) )
		return;
	attackMove( freeHome, to, STANCE_AGGRESSIVE );
	for( size_t i = 0; i < freeHome.size(); ++i )
		m_idleSince.erase( freeHome[i]->getID() );
	m_lastWaveFrame = now;
	++m_wavesSent;
	AsciiString msg;
	msg.format( "%s sends wave %d: %d units", TheNameKeyGenerator->keyToName( m_player->getPlayerNameKey() ).str(), m_wavesSent, (Int)freeHome.size() );
	TheScriptEngine->AppendDebugMessage( msg, false );
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI player %d sends wave %d: %d units, strength %.0f of %.0f, at %.0f %.0f (%s)", now,
			(Int)m_player->getPlayerIndex(), m_wavesSent, (Int)freeHome.size(), strength, wanted, to.x, to.y,
			goal != nullptr ? goal->getTemplate()->getName().str() : "?" );
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature its factories: an idle one builds a fighting unit it can afford; a Crawler that is
	not deployed deploys (see the top of this file) */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::commandProduction()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if( now < m_nextProductionFrame || m_player == nullptr || !m_player->isPlayerActive() )
		return;
	m_nextProductionFrame = now + PRODUCTION_PERIOD;

	Muster muster;
	m_player->iterateObjects( musterOne, &muster );

	// Tiberium Project @feature C&C4's match start: a player that started without a builder (its MCV became its command
	// center) has one built, as Zero Hour's start would have given it one; its scripts build its base with it
	if( muster.dozers == 0 && !muster.producers.empty() && TiberiumStart::startsByArrival( m_player ) && !dozerInQueue() )
	{
		queueDozer();
		// (said only when one of its factories took it: one without a factory for it asks again each look, unheard)
		if( TiberiumTest::isActive() && dozerInQueue() )
			TiberiumTest::log( "frame %u: AI player %d has no builder: one is queued", now, (Int)m_player->getPlayerIndex() );
	}

	// a Crawler that is not deployed, standing still, deploys where it stands
	for( size_t i = 0; i < muster.deployers.size(); ++i )
	{
		Object *crawler = muster.deployers[i];
		AIUpdateInterface *ai = crawler->getAIUpdateInterface();
		if( ai == nullptr || !ai->isIdle() || crawler->isDisabled() )
			continue;
		ReplaceSelfUpdate *replace = deploysIntoFactory( crawler );
		if( replace == nullptr || replace->isActive() )
			continue;
		SpecialPowerModuleInterface *power = crawler->getSpecialPowerModule( replace->getReplacePower() );
		if( power != nullptr && power->isReady() )
		{
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d deploys its %s", now, (Int)m_player->getPlayerIndex(), crawler->getTemplate()->getName().str() );
			power->doSpecialPower( 0 );
		}
	}

	// Tiberium Project @feature (12.16) C&C4's opening, a side with a Tiberium start (Zero Hour's sides have none)
	if( !m_openingDone )
	{
		const PlayerTemplate *startSide = m_player->getPlayerTemplate();
		if( startSide != nullptr && startSide->getStartArrivalCount() > 0 )
			runOpening( muster.producers, now );
		else
			m_openingDone = TRUE;
	}

	// Tiberium Project @feature the player upgrades its army's abilities wait for (their powers' RequiredUpgrade), in the
	// order its units come
	std::vector<const UpgradeTemplate *> awaited;
	for( size_t i = 0; i < muster.soldiers.size() && TheUpgradeCenter != nullptr; ++i )
	{
		for( BehaviorModule **m = muster.soldiers[i]->getBehaviorModules(); *m != nullptr; ++m )
		{
			const SpecialPowerModuleInterface *sp = (*m)->getSpecialPower();
			const SpecialPowerTemplate *spt = sp != nullptr ? sp->getSpecialPowerTemplate() : nullptr;
			if( spt == nullptr || spt->getRequiredUpgradeName().isEmpty() )
				continue;
			const UpgradeTemplate *up = TheUpgradeCenter->findUpgrade( spt->getRequiredUpgradeName() );
			if( up != nullptr && up->getUpgradeType() == UPGRADE_TYPE_PLAYER && !m_player->hasUpgradeComplete( up )
					&& std::find( awaited.begin(), awaited.end(), up ) == awaited.end() )
				awaited.push_back( up );
		}
	}

	// an idle factory builds
	std::set<ObjectID> seen;
	Money *money = m_player->getMoney();
	EnemyArmy army;
	Bool weighed = FALSE;
	// Tiberium Project @feature (12.16) at once, while its money piles up (a side with a Tiberium start: measured, Kane's
	// Wrath's Nod AI held $21000 to $39000 with its one barracks idle 6 s between its units)
	const PlayerTemplate *side = m_player->getPlayerTemplate();
	const Bool rich = side != nullptr && side->getStartArrivalCount() > 0 && (Int)money->countMoney() >= SURPLUS;
	for( size_t i = 0; i < muster.producers.size(); ++i )
	{
		Object *factory = muster.producers[i];
		seen.insert( factory->getID() );
		ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
		// (Tiberium Project (12.16) the factory of its opening builds the opening's units alone while it lasts: no tech, no
		// others; C&C4's OpeningMoveBudget gives its production nothing till then)
		if( pu == nullptr || pu->getProductionCount() > 0 || factory->isDisabled()
			|| ( !m_openingDone && factory->getID() == m_openingFactory ) )
		{
			m_factoryIdleSince.erase( factory->getID() );
			continue;
		}
		std::map<ObjectID, UnsignedInt>::iterator it = m_factoryIdleSince.find( factory->getID() );
		if( it == m_factoryIdleSince.end() )
			it = m_factoryIdleSince.insert( std::make_pair( factory->getID(), now ) ).first;
		if( now - it->second < ( rich ? 0 : FACTORY_IDLE ) )
			continue;
		const CommandSet *set = TheControlBar != nullptr ? TheControlBar->findCommandSet( factory->getCommandSetString() ) : nullptr;
		if( set == nullptr )
			continue;
		const CommandSet *pages[ ControlBar::MAX_COMMAND_SET_PAGES ];
		const Int pageCount = TheControlBar->getCommandSetPages( set, pages, ControlBar::MAX_COMMAND_SET_PAGES );

		// Tiberium Project @feature a tier the factory's units wait on (C&C4's tech ranks, bought at a Crawler: its units, and
		// its Crawlers' weapons, follow them): bought once the money allows, before more units
		const UpgradeTemplate *tier = nullptr;
		for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount && tier == nullptr; ++b )
		{
			const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
			if( button == nullptr || button->getCommandType() != GUI_COMMAND_PLAYER_UPGRADE || button->getUpgradeTemplate() == nullptr )
				continue;
			const UpgradeTemplate *up = button->getUpgradeTemplate();
			if( m_player->hasUpgradeComplete( up ) || m_player->hasUpgradeInProduction( up ) )
				continue;
			const UpgradeTemplate *before = up->getNeededUpgradeName().isEmpty() ? nullptr : TheUpgradeCenter->findUpgrade( up->getNeededUpgradeName() );
			if( before != nullptr && !m_player->hasUpgradeComplete( before ) )
				continue;
			// (only what opens up more of the factory's units)
			if( !opensUnits( pages, pageCount, up ) || (Int)money->countMoney() - up->calcCostToBuild( m_player ) < RESERVE
					|| pu->canQueueUpgrade( up ) != CANMAKE_OK )
				continue;
			tier = up;
		}

		// Tiberium Project @feature an upgrade an ability of its army waits for (its power's RequiredUpgrade: C&C4's class
		// upgrades, Kane's Wrath's EMP grenades), sold here, the money allowing twice the reserve over the price; the
		// games' AIs buy them too
		for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount && tier == nullptr && !awaited.empty(); ++b )
		{
			const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
			if( button == nullptr || button->getCommandType() != GUI_COMMAND_PLAYER_UPGRADE || button->getUpgradeTemplate() == nullptr )
				continue;
			const UpgradeTemplate *up = button->getUpgradeTemplate();
			if( std::find( awaited.begin(), awaited.end(), up ) == awaited.end() || m_player->hasUpgradeInProduction( up ) )
				continue;
			const UpgradeTemplate *before = up->getNeededUpgradeName().isEmpty() ? nullptr : TheUpgradeCenter->findUpgrade( up->getNeededUpgradeName() );
			if( before != nullptr && !m_player->hasUpgradeComplete( before ) )
				continue;
			if( (Int)money->countMoney() - up->calcCostToBuild( m_player ) < 2 * RESERVE || pu->canQueueUpgrade( up ) != CANMAKE_OK )
				continue;
			tier = up;
		}
		if( tier != nullptr && pu->queueUpgrade( tier ) )
		{
			m_factoryIdleSince.erase( factory->getID() );
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d's %s buys %s", now, (Int)m_player->getPlayerIndex(),
					factory->getTemplate()->getName().str(), tier->getUpgradeName().str() );
			continue;
		}

		std::vector<const ThingTemplate *> choices;
		Bool buildsUnits = FALSE;	// (Tiberium Project (12.02) a factory of units: its army's upgrades are bought at those)
		for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount; ++b )
		{
			const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
			if( button == nullptr || button->getCommandType() != GUI_COMMAND_UNIT_BUILD || button->getThingTemplate() == nullptr )
				continue;
			buildsUnits = TRUE;
			// (Tiberium Project: not one whose tier it has yet to buy)
			if( ( button->getOptions() & NEED_UPGRADE ) && button->getUpgradeTemplate() != nullptr && !m_player->hasUpgradeComplete( button->getUpgradeTemplate() ) )
				continue;
			const ThingTemplate *unit = button->getThingTemplate();
			// Tiberium Project @bugfix (12.16) a squad too, armed through its soldiers (left out, a Kane's Wrath barracks built
			// its commando and nothing else)
			if( unit->isKindOf( KINDOF_DOZER ) || unit->isKindOf( KINDOF_HARVESTER ) || unit->isKindOf( KINDOF_STRUCTURE )
				|| ( !unit->canPossiblyHaveAnyWeapon() && !isSquadTemplate( unit ) ) )
				continue;
			if( (Int)money->countMoney() - unit->calcCostToBuild( m_player ) < RESERVE )
				continue;
			if( TheBuildAssistant->canMakeUnit( factory, unit ) != CANMAKE_OK )
				continue;
			Bool already = FALSE;
			for( size_t c = 0; c < choices.size() && !already; ++c )
				already = choices[c] == unit;
			if( !already )
				choices.push_back( unit );
		}
		// Tiberium Project @feature (12.02) its army's upgrades (a side with a Tiberium start), at a factory of units: when it
		// can build none (its army fills its command points, or it cannot pay), or every other time it is given work while
		// its money piles up, the next it sells of its kind's AIUpgrades (C&C4's class upgrades, in its AI's order) or,
		// without them, of the player upgrades on its pages (Kane's Wrath's: custom), that it can buy now and afford leaving
		// twice the reserve (C&C4's AI buys them with its upgrade points, apart from its units; here both cost money).
		// Measured: in 400-second games the AIs bought no upgrade but their tiers and those their abilities wait for
		if( side != nullptr && side->getStartArrivalCount() > 0 && buildsUnits
			&& ( choices.empty() || ( rich && m_upgradedLast.count( factory->getID() ) == 0 ) ) )
		{
			const UpgradeTemplate *armyUp = nextArmyUpgrade( factory, pu, pages, pageCount );
			if( armyUp != nullptr )
			{
				m_factoryIdleSince.erase( factory->getID() );
				m_upgradedLast.insert( factory->getID() );
				if( TiberiumTest::isActive() )
					TiberiumTest::log( "frame %u: AI player %d's %s buys its army's %s (%s)", now, (Int)m_player->getPlayerIndex(),
						factory->getTemplate()->getName().str(), armyUp->getUpgradeName().str(), choices.empty() ? "no unit to build" : "money to spare" );
				continue;
			}
		}
		if( choices.empty() )
			continue;
		// Tiberium Project @feature (12.16) by its worth against its enemy's army (measured: Kane's Wrath's AIs picked at
		// random from what the factory offers)
		if( !weighed && side != nullptr && side->getStartArrivalCount() > 0 )
		{
			weighEnemyArmy( m_player, m_currentEnemy, &army );
			weighed = TRUE;
		}
		// (the sides with a Tiberium start: Zero Hour's sides keep their pick at random)
		Real rank = -1.0f;
		const ThingTemplate *unit = side != nullptr && side->getStartArrivalCount() > 0
			? pickUnit( choices, army, m_player, getAIDifficulty(), &rank )
			: choices[ GameLogicRandomValue( 0, (Int)choices.size() - 1 ) ];
		if( pu->queueCreateUnit( unit, pu->requestUniqueUnitID() ) )
		{
			m_factoryIdleSince.erase( factory->getID() );
			m_upgradedLast.erase( factory->getID() );
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d's idle %s builds %s (of %d, its worth against the enemy %.2f between the worst and the best)",
					now, (Int)m_player->getPlayerIndex(), factory->getTemplate()->getName().str(), unit->getName().str(),
					(Int)choices.size(), rank );
		}
	}
	for( std::map<ObjectID, UnsignedInt>::iterator it = m_factoryIdleSince.begin(); it != m_factoryIdleSince.end(); )
	{
		if( seen.count( it->first ) == 0 )
			m_factoryIdleSince.erase( it++ );
		else
			++it;
	}
	for( std::set<ObjectID>::iterator it = m_upgradedLast.begin(); it != m_upgradedLast.end(); )
	{
		if( seen.count( *it ) == 0 )
			m_upgradedLast.erase( it++ );
		else
			++it;
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) the next upgrade of its army a factory sells that it can buy now (see commandProduction):
	its kind's AIUpgrades in their order, or without them its pages' player upgrades but the tiers (those its tier step
	buys); queued, or null where none can be */
//----------------------------------------------------------------------------------------------------------
const UpgradeTemplate *AISkirmishPlayer::nextArmyUpgrade( Object *factory, ProductionUpdateInterface *pu, const CommandSet *const *pages,
	Int pageCount )
{
	if( TheUpgradeCenter == nullptr )
		return nullptr;
	// what its pages sell
	std::vector<const UpgradeTemplate *> sold;
	for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount; ++b )
	{
		const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
		if( button == nullptr || button->getUpgradeTemplate() == nullptr
			|| ( button->getCommandType() != GUI_COMMAND_PLAYER_UPGRADE && button->getCommandType() != GUI_COMMAND_OBJECT_UPGRADE ) )
			continue;
		const UpgradeTemplate *up = button->getUpgradeTemplate();
		if( std::find( sold.begin(), sold.end(), up ) == sold.end() )
			sold.push_back( up );
	}
	// in its kind's order, else theirs (not the tiers)
	std::vector<const UpgradeTemplate *> wanted;
	const std::vector<AsciiString> &order = factory->getTemplate()->getAIUpgrades();
	for( size_t i = 0; i < order.size(); ++i )
	{
		const UpgradeTemplate *up = TheUpgradeCenter->findUpgrade( order[i] );
		if( up != nullptr && std::find( sold.begin(), sold.end(), up ) != sold.end() )
			wanted.push_back( up );
	}
	if( order.empty() )
	{
		// (the player's own: a structure's own upgrade, Zero Hour's mines on a building, is no army's)
		for( size_t i = 0; i < sold.size(); ++i )
			if( sold[i]->getUpgradeType() == UPGRADE_TYPE_PLAYER && !opensUnits( pages, pageCount, sold[i] ) )
				wanted.push_back( sold[i] );
	}
	const Int money = (Int)m_player->getMoney()->countMoney();
	for( size_t i = 0; i < wanted.size(); ++i )
	{
		const UpgradeTemplate *up = wanted[i];
		if( up->getUpgradeType() == UPGRADE_TYPE_PLAYER && ( m_player->hasUpgradeComplete( up ) || m_player->hasUpgradeInProduction( up ) ) )
			continue;
		if( up->getUpgradeType() == UPGRADE_TYPE_OBJECT && ( factory->hasUpgrade( up ) || pu->isUpgradeInQueue( up ) ) )
			continue;
		const UpgradeTemplate *before = up->getNeededUpgradeName().isEmpty() ? nullptr : TheUpgradeCenter->findUpgrade( up->getNeededUpgradeName() );
		if( before != nullptr && !m_player->hasUpgradeComplete( before ) )
			continue;
		if( money - up->calcCostToBuild( m_player ) < 2 * RESERVE || pu->canQueueUpgrade( up ) != CANMAKE_OK )
			continue;
		if( pu->queueUpgrade( up ) )
			return up;
	}
	return nullptr;
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) C&C4's opening (EA's SkirmishOpeningMove, by the class's personality and the AI's
	difficulty; the converter writes them on each Crawler as AIOpening lines). Measured: its Crawler, once deployed, bought
	its Tier 2 tech at once and then Tier 3 (30 s and 45 s of research), so it built no unit till about 98 s; C&C4's AI
	builds its opening's units first (OpeningMoveBudget: nothing else is paid for till the opening is over; its tech
	budgets wait for it), hard three or four of one kind at once, medium the same from 7 s, easy one at a time from 25 s,
	the opening over at 35 s of the match on hard, 45 s on medium and 51 to 85 s on easy. The first factory of the AI's whose kind has openings (its
	deployed Crawler) takes one for its difficulty at random by their weights (the logic's random numbers), and follows its
	orders in turn: a unit queued there where it can be (else passed over), a wait till that second of the match. Till it
	is over that factory builds nothing else, its tech included; the opening ends with its factory. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::runOpening( const std::vector<Object *> &producers, UnsignedInt now )
{
	Object *factory = m_openingFactory != INVALID_ID ? TheGameLogic->findObjectByID( m_openingFactory ) : nullptr;
	if( m_openingFactory == INVALID_ID )
	{
		for( size_t i = 0; i < producers.size() && factory == nullptr; ++i )
			if( !producers[i]->getTemplate()->getAIOpenings().empty() )
				factory = producers[i];
		if( factory == nullptr )
		{
			// (none of its factories has one, Kane's Wrath's sides: over; with none at all yet, its Crawler is on its way)
			if( !producers.empty() )
				m_openingDone = TRUE;
			return;
		}
		const std::vector<ThingTemplate::AIOpening> &openings = factory->getTemplate()->getAIOpenings();
		const GameDifficulty difficulty = getAIDifficulty();
		Int total = 0;
		for( size_t k = 0; k < openings.size(); ++k )
			if( openings[k].difficulty == difficulty && openings[k].weight > 0 )
				total += openings[k].weight;
		m_openingFactory = factory->getID();
		m_openingStep = 0;
		m_openingChoice = -1;
		if( total > 0 )
		{
			Int roll = GameLogicRandomValue( 1, total );
			for( size_t k = 0; k < openings.size() && m_openingChoice < 0; ++k )
			{
				if( openings[k].difficulty != difficulty || openings[k].weight <= 0 )
					continue;
				roll -= openings[k].weight;
				if( roll <= 0 )
					m_openingChoice = (Int)k;
			}
		}
		if( m_openingChoice < 0 )
		{
			m_openingDone = TRUE;
			return;
		}
		if( TiberiumTest::isActive() )
		{
			AsciiString orders;
			const std::vector<ThingTemplate::AIOpeningOrder> &list = openings[ m_openingChoice ].orders;
			for( size_t k = 0; k < list.size(); ++k )
			{
				AsciiString one;
				if( list[k].build.isEmpty() )
					one.format( "%still %u s", k > 0 ? ", " : "", list[k].until / LOGICFRAMES_PER_SECOND );
				else
					one.format( "%s%s", k > 0 ? ", " : "", list[k].build.str() );
				orders.concat( one );
			}
			TiberiumTest::log( "frame %u: AI player %d's %s opens with its opening %d (of its difficulty's, weight %d of %d): %s", now,
				(Int)m_player->getPlayerIndex(), factory->getTemplate()->getName().str(), m_openingChoice, openings[ m_openingChoice ].weight,
				total, orders.str() );
		}
	}
	const std::vector<ThingTemplate::AIOpening> *openings = factory != nullptr ? &factory->getTemplate()->getAIOpenings() : nullptr;
	if( factory == nullptr || factory->isEffectivelyDead() || factory->getControllingPlayer() != m_player
		|| m_openingChoice < 0 || m_openingChoice >= (Int)openings->size() )
	{
		m_openingDone = TRUE;
		if( TiberiumTest::isActive() )
			TiberiumTest::log( "frame %u: AI player %d's opening ends with its factory", now, (Int)m_player->getPlayerIndex() );
		return;
	}
	const std::vector<ThingTemplate::AIOpeningOrder> &orders = (*openings)[ m_openingChoice ].orders;
	ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
	while( m_openingStep < (Int)orders.size() )
	{
		const ThingTemplate::AIOpeningOrder &order = orders[ m_openingStep ];
		if( order.build.isEmpty() )
		{
			if( now < order.until )
				return;
			++m_openingStep;
			continue;
		}
		const ThingTemplate *unit = TheThingFactory->findTemplate( order.build );
		const Bool queued = unit != nullptr && pu != nullptr && TheBuildAssistant->canMakeUnit( factory, unit ) == CANMAKE_OK
			&& pu->queueCreateUnit( unit, pu->requestUniqueUnitID() );
		if( TiberiumTest::isActive() )
			TiberiumTest::log( "frame %u: AI player %d's opening: %s %s", now, (Int)m_player->getPlayerIndex(), order.build.str(),
				queued ? "queued" : "passed over (it cannot be built there now)" );
		++m_openingStep;
	}
	m_openingDone = TRUE;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI player %d's opening is over", now, (Int)m_player->getPlayerIndex() );
}

//----------------------------------------------------------------------------------------------------------
// Tiberium Project @feature its player powers: each power's AIUse (SpecialPower.h) says where it goes;
// Kane's Wrath's are its buildings' (AISpecialPowerUpdate), C&C4's the Support Crawler's
//----------------------------------------------------------------------------------------------------------
namespace
{
	const UnsignedInt POWER_PERIOD = 3 * LOGICFRAMES_PER_SECOND;	///< how often a hard AI looks at its powers
	const UnsignedInt LATELY = 3 * LOGICFRAMES_PER_SECOND;			///< hurt this recently: under attack
	const Real POWER_RADIUS = 150.0f;	///< a power with no cursor radius counts what is this near its spot
	const Real FIGHT_GROUP = 400.0f;	///< fighting units this near one another are one fight
	const Real STEALTH_NEAR = 450.0f;	///< a hidden enemy this near its units or buildings is worth a scan
	const Int POWER_RESERVE = 1000;		///< money a power leaves it, for its building and its army
	const Int MIN_WORTH = 600;			///< a strike is worth it on enemies worth this much (or the strike's price)
	const Int HEAL_WORTH = 400;			///< a heal is worth it where this much health is missing
	const Int BUFF_GROUP = 3;			///< a buff is worth it on this many fighting units

	/// what an object is worth to hit or to save: its price (a little for what has none)
	Int worthOf( const Object *obj )
	{
		const Int cost = obj->getTemplate()->friend_getBuildCost();
		return cost > 0 ? cost : 100;
	}

	Bool hurtLately( const Object *obj, UnsignedInt now )
	{
		const BodyModuleInterface *body = obj->getBodyModule();
		const UnsignedInt *last = body != nullptr ? body->getLastDamageTimestamp() : nullptr;
		return last != nullptr && *last <= now && now - *last <= LATELY;
	}

	/// in a fight: attacking something alive, or hurt lately
	Bool isFighting( Object *obj, UnsignedInt now )
	{
		AIUpdateInterface *ai = obj->getAI();
		if( ai != nullptr && ai->isAttacking() )
		{
			const Object *victim = ai->getCurrentVictim();
			if( victim != nullptr && !victim->isEffectivelyDead() )
				return TRUE;
		}
		return hurtLately( obj, now );
	}

	/// what a power can be aimed at: alive, out, on the ground (not flying), and a unit or a building
	Bool isPowerVictim( const Object *obj )
	{
		if( obj->isEffectivelyDead() || obj->isContained() || obj->isAirborneTarget() )
			return FALSE;
		if( obj->isKindOf( KINDOF_PROJECTILE ) || obj->isKindOf( KINDOF_INERT ) || obj->isKindOf( KINDOF_MINE ) )
			return FALSE;
		return obj->isKindOf( KINDOF_STRUCTURE ) || obj->isSelectable();
	}

	/// what a strike at `at` would do: the worth of the enemies within radius (ENEMY: units only; ENEMY_STRUCTURES:
	/// buildings, those of the kinds twice; SUPERWEAPON: all), less twice the worth of its own and its allies'
	Int strikeScore( const Player *me, const Coord3D *at, Real radius, SpecialPowerAIUse use, const KindOfMaskType &kinds )
	{
		PartitionFilterAlive alive;
		PartitionFilter *filters[] = { &alive, nullptr };
		SimpleObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( at, radius, FROM_BOUNDINGSPHERE_2D, filters, ITER_FASTEST );
		MemoryPoolObjectHolder hold( iter );
		Int score = 0;
		for( Object *other = iter->first(); other != nullptr; other = iter->next() )
		{
			if( !isPowerVictim( other ) || other->getTeam() == nullptr )
				continue;
			const Relationship r = me->getRelationship( other->getTeam() );
			const Bool structure = other->isKindOf( KINDOF_STRUCTURE );
			if( r == ENEMIES )
			{
				if( use == AI_USE_ENEMY && structure )
					continue;
				if( use == AI_USE_ENEMY_STRUCTURES && !structure )
					continue;
				Int worth = worthOf( other );
				if( use == AI_USE_ENEMY_STRUCTURES && ( !kinds.any() || other->isAnyKindOf( kinds ) ) )
					worth *= 2;
				score += worth;
			}
			else if( r == ALLIES || other->getControllingPlayer() == me )
				score -= 2 * worthOf( other );
		}
		return score;
	}

	Real distSq( const Coord3D *a, const Coord3D *b )
	{
		return ( a->x - b->x ) * ( a->x - b->x ) + ( a->y - b->y ) * ( a->y - b->y );
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature where a power of its goes (its AIUse); FALSE: nowhere worth it now */
//----------------------------------------------------------------------------------------------------------
Bool AISkirmishPlayer::findPowerTarget( const SpecialPowerTemplate *power, UnsignedInt options, Coord3D *pos, Object **target )
{
	*target = nullptr;
	const UnsignedInt now = TheGameLogic->getFrame();
	const SpecialPowerAIUse use = power->getAIUse();
	const Real radius = power->getRadiusCursorRadius() > 1.0f ? power->getRadiusCursorRadius() : POWER_RADIUS;
	const KindOfMaskType &kinds = power->getAIKinds();
	const KindOfMaskType &forbidden = power->getAIForbiddenKinds();
	Object *best = nullptr;
	Int bestScore = 0;

	if( use == AI_USE_ENEMY || use == AI_USE_ENEMY_STRUCTURES || use == AI_USE_SUPERWEAPON )
	{
		// the enemy unit or building whose surroundings a strike would hurt most (ENEMY_STRUCTURES: a building of
		// the kinds, else any: an enemy without power plants, as C&C4's sides, is still struck)
		const Int threshold = use == AI_USE_ENEMY ? max( MIN_WORTH, (Int)power->getCost() ) : 1;
		for( Int pass = 0; pass < 2 && best == nullptr; ++pass )
		{
			const Bool anyKind = pass == 1 || !kinds.any();
			if( pass == 1 && ( use != AI_USE_ENEMY_STRUCTURES || !kinds.any() ) )
				break;
			for( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
			{
				if( !isPowerVictim( obj ) || obj->getTeam() == nullptr || m_player->getRelationship( obj->getTeam() ) != ENEMIES )
					continue;
				const Bool structure = obj->isKindOf( KINDOF_STRUCTURE );
				if( ( use == AI_USE_ENEMY && structure ) || ( use != AI_USE_ENEMY && !structure ) )
					continue;
				if( use == AI_USE_ENEMY_STRUCTURES && !anyKind && !obj->isAnyKindOf( kinds ) )
					continue;
				const Int score = strikeScore( m_player, obj->getPosition(), radius, use, kinds );
				if( score >= threshold && score > bestScore )
				{
					bestScore = score;
					best = obj;
				}
			}
		}
		if( best == nullptr )
			return FALSE;
		*pos = *best->getPosition();
		*target = best;
		return TRUE;
	}

	if( use == AI_USE_STEALTH )
	{
		// a hidden enemy near its units or buildings (the AI knows where they are)
		for( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() || !obj->testStatus( OBJECT_STATUS_STEALTHED ) || obj->testStatus( OBJECT_STATUS_DETECTED ) )
				continue;
			if( obj->getTeam() == nullptr || m_player->getRelationship( obj->getTeam() ) != ENEMIES )
				continue;
			PartitionFilterAlive alive;
			PartitionFilter *filters[] = { &alive, nullptr };
			SimpleObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( obj->getPosition(), STEALTH_NEAR, FROM_BOUNDINGSPHERE_2D, filters, ITER_FASTEST );
			MemoryPoolObjectHolder hold( iter );
			Int mine = 0;	// (not "near": a Windows macro)
			for( Object *other = iter->first(); other != nullptr; other = iter->next() )
				if( other->getControllingPlayer() == m_player )
					++mine;
			if( mine > bestScore )
			{
				bestScore = mine;
				best = obj;
			}
		}
		if( best == nullptr )
			return FALSE;
		*pos = *best->getPosition();
		*target = best;
		return TRUE;
	}

	// its own: what fights, what is hurt
	Muster muster;
	m_player->iterateObjects( musterOne, &muster );
	std::vector<Object *> fighting;
	for( size_t i = 0; i < muster.soldiers.size(); ++i )
		if( isFighting( muster.soldiers[i], now ) )
			fighting.push_back( muster.soldiers[i] );

	if( use == AI_USE_REINFORCE || use == AI_USE_IN_COMBAT )
	{
		// the biggest fight: the fighting unit with the most fighting units near it
		for( size_t i = 0; i < fighting.size(); ++i )
		{
			Int count = 0;
			for( size_t j = 0; j < fighting.size(); ++j )
				if( distSq( fighting[i]->getPosition(), fighting[j]->getPosition() ) <= FIGHT_GROUP * FIGHT_GROUP )
					++count;
			if( count > bestScore )
			{
				bestScore = count;
				best = fighting[i];
			}
		}
		if( best != nullptr && bestScore >= ( use == AI_USE_IN_COMBAT ? BUFF_GROUP : 2 ) )
		{
			*pos = *best->getPosition();
			// (reinforcements come Distance back from it, toward its base)
			Coord3D base;
			if( use == AI_USE_REINFORCE && power->getAIDistance() > 0.0f && getCommandBase( &base ) )
			{
				const Real dx = base.x - pos->x, dy = base.y - pos->y;
				const Real len = WWMath::Sqrt( dx * dx + dy * dy );
				if( len > 1.0f )
				{
					const Real step = min( power->getAIDistance(), len );
					pos->x += dx / len * step;
					pos->y += dy / len * step;
				}
			}
			pos->z = TheTerrainLogic->getGroundHeight( pos->x, pos->y );
			return TRUE;
		}
		if( use == AI_USE_IN_COMBAT )
			return FALSE;
		// else its base under attack: a building of its hurt lately with an enemy near
		for( size_t i = 0; i < muster.structures.size(); ++i )
		{
			Object *building = muster.structures[i];
			if( !hurtLately( building, now ) )
				continue;
			*pos = *building->getPosition();
			pos->z = TheTerrainLogic->getGroundHeight( pos->x, pos->y );
			return TRUE;
		}
		return FALSE;
	}

	if( use == AI_USE_ALLY_BUFF || use == AI_USE_HEAL )
	{
		// what it would help: (ALLY_BUFF) its fighting units of the kinds, its buildings under attack when the kinds
		// name buildings; (HEAL) what of its is hurt, by the health missing
		std::vector<Object *> helped;
		std::vector<Int> worth;
		if( use == AI_USE_ALLY_BUFF )
		{
			for( size_t i = 0; i < fighting.size(); ++i )
			{
				Object *obj = fighting[i];
				if( ( kinds.any() && !obj->isAnyKindOf( kinds ) ) || ( forbidden.any() && obj->isAnyKindOf( forbidden ) ) )
					continue;
				helped.push_back( obj );
				worth.push_back( 1 );
			}
			if( kinds.test( KINDOF_STRUCTURE ) )
			{
				for( size_t i = 0; i < muster.structures.size(); ++i )
				{
					if( !hurtLately( muster.structures[i], now ) )
						continue;
					helped.push_back( muster.structures[i] );
					worth.push_back( BUFF_GROUP );
				}
			}
		}
		else
		{
			for( Int pass = 0; pass < 2; ++pass )
			{
				const std::vector<Object *> &list = pass == 0 ? muster.soldiers : muster.structures;
				for( size_t i = 0; i < list.size(); ++i )
				{
					const BodyModuleInterface *body = list[i]->getBodyModule();
					if( body == nullptr || body->getMaxHealth() <= 0.0f )
						continue;
					const Real missing = body->getMaxHealth() - body->getHealth();
					if( missing <= body->getMaxHealth() * 0.25f )
						continue;
					helped.push_back( list[i] );
					worth.push_back( REAL_TO_INT_FLOOR( missing ) );
				}
			}
		}
		for( size_t i = 0; i < helped.size(); ++i )
		{
			Int score = 0;
			for( size_t j = 0; j < helped.size(); ++j )
				if( distSq( helped[i]->getPosition(), helped[j]->getPosition() ) <= radius * radius )
					score += worth[j];
			if( score > bestScore )
			{
				bestScore = score;
				best = helped[i];
			}
		}
		if( best == nullptr || bestScore < ( use == AI_USE_HEAL ? HEAL_WORTH : BUFF_GROUP ) )
			return FALSE;
		*pos = *best->getPosition();
		*target = best;
		return TRUE;
	}
	return FALSE;
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature its player powers: every few seconds (less often on an easier AI) the first of
	its powers, in turn, that is ready, that it can pay for with money to spare, and that has somewhere worth it */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::commandPowers()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if( now < m_nextPowerFrame || m_player == nullptr || !m_player->isPlayerActive() )
		return;
	UnsignedInt period = POWER_PERIOD;
	if( m_player->getPlayerDifficulty() == DIFFICULTY_EASY )
		period *= 3;
	else if( m_player->getPlayerDifficulty() == DIFFICULTY_NORMAL )
		period *= 2;
	m_nextPowerFrame = now + period;

	const PlayerTemplate *pt = m_player->getPlayerTemplate();
	const CommandSet *set = pt != nullptr && TheControlBar != nullptr ? TheControlBar->findCommandSet( pt->getSpecialPowerShortcutCommandSet() ) : nullptr;
	if( set == nullptr )
		return;
	const Int money = (Int)m_player->getMoney()->countMoney();
	const Int first = (Int)( ( now / period ) % MAX_COMMANDS_PER_SET );
	for( Int k = 0; k < MAX_COMMANDS_PER_SET; ++k )
	{
		const CommandButton *button = set->getCommandButton( ( first + k ) % MAX_COMMANDS_PER_SET );
		const SpecialPowerTemplate *power = button != nullptr ? button->getSpecialPowerTemplate() : nullptr;
		if( power == nullptr || power->getAIUse() == AI_USE_NONE || !m_player->canAffordSpecialPower( power ) )
			continue;
		if( power->getCost() > 0 && money - (Int)power->getCost() < POWER_RESERVE )
			continue;
		Object *source = m_player->findMostReadyShortcutSpecialPowerOfType( power->getSpecialPowerType() );
		if( source == nullptr || source->isEffectivelyDead() || source->isDisabled() || source->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			continue;
		SpecialPowerModuleInterface *module = source->getSpecialPowerModule( power );
		if( module == nullptr || !module->isReady() )
			continue;
		const UnsignedInt options = button->getOptions();
		Coord3D pos;
		pos.zero();
		Object *target = nullptr;
		if( !findPowerTarget( power, options, &pos, &target ) )
			continue;
		const UnsignedInt fired = options | COMMAND_FIRED_BY_SCRIPT;
		if( ( options & NEED_TARGET_POS ) != 0 )
			module->doSpecialPowerAtLocation( &pos, INVALID_ANGLE, fired );
		else if( ( options & ( NEED_TARGET_ENEMY_OBJECT | NEED_TARGET_ALLY_OBJECT | NEED_TARGET_NEUTRAL_OBJECT ) ) != 0 )
		{
			if( target == nullptr )
				continue;
			module->doSpecialPowerAtObject( target, fired );
		}
		else
			module->doSpecialPower( fired );
		if( TiberiumTest::isActive() )
			TiberiumTest::log( "frame %u: AI player %d uses %s from %s at %.0f %.0f ($%d before, %d points)", now, (Int)m_player->getPlayerIndex(),
				power->getName().str(), source->getTemplate()->getName().str(), pos.x, pos.y, money, (Int)m_player->getSupportPoints() );
		break;	// (one a look)
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) the control nodes (C&C4's hubs and Uplink Towers, TiberiumZoneNodeUpdate): a
	node nobody holds or an enemy holds is taken by standing by it, so the AI sends a few of its free units to the
	nearest such nodes, more to an enemy's, and keeps them there until the node is its own or an ally's (its takers are
	then free again), they are gone, or they have not taken it in two minutes. How many nodes at once grows with the
	difficulty. A held node is one of its buildings, so its defence (commandArmy) answers an enemy at it. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::takeNodes( const Coord3D &base, std::vector<Object *> &freeHome, std::vector<Object *> &freeAfield,
	std::vector<Object *> &idleHome, UnsignedInt now )
{
	// the nodes, in the object list's order (the same on every machine)
	std::vector<Object *> nodes;
	for( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
		if( !obj->isEffectivelyDead() && TiberiumZoneNodeUpdate::isNode( obj ) )
			nodes.push_back( obj );

	// a node it (or an ally) holds needs no taking; one that nobody or an enemy holds does
	struct Wanted { Object *node; Bool enemy; };
	std::vector<Wanted> wanted;
	for( size_t i = 0; i < nodes.size(); ++i )
	{
		const Player *holder = nodes[i]->getControllingPlayer();
		const Bool nobody = holder == nullptr || holder == ThePlayerList->getNeutralPlayer() || !holder->isPlayableSide();
		if( !nobody && ( holder == m_player || m_player->getRelationship( holder->getDefaultTeam() ) == ALLIES ) )
			continue;
		if( !nobody && m_player->getRelationship( holder->getDefaultTeam() ) != ENEMIES )
			continue;
		Wanted w;
		w.node = nodes[i];
		w.enemy = !nobody;
		wanted.push_back( w );
	}

	// the takers under way: their node still wanted, they alive, and not out of time
	std::set<ObjectID> busy;
	for( std::map<ObjectID, NodeMission>::iterator it = m_nodeMissions.begin(); it != m_nodeMissions.end(); )
	{
		Object *node = TheGameLogic->findObjectByID( it->first );
		Bool still = FALSE;
		for( size_t w = 0; w < wanted.size() && !still; ++w )
			still = wanted[w].node == node;
		std::vector<ObjectID> alive;
		for( size_t u = 0; u < it->second.units.size(); ++u )
		{
			Object *unit = TheGameLogic->findObjectByID( it->second.units[u] );
			if( unit != nullptr && !unit->isEffectivelyDead() && unit->getControllingPlayer() == m_player )
				alive.push_back( unit->getID() );
		}
		it->second.units.swap( alive );
		const Bool timedOut = now - it->second.started >= NODE_GIVE_UP;
		if( !still || it->second.units.empty() || timedOut )
		{
			// (takers that died there: that node waits, and gets more next time; one taken: it starts afresh)
			if( it->second.units.empty() && still )
			{
				NodeLosses &losses = m_nodeLosses[ it->first ];
				losses.count = min( losses.count + 1, 3 );
				losses.retry = now + NODE_RETRY * losses.count;
			}
			else if( !still )
				m_nodeLosses.erase( it->first );
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d's takers of node %u: %s", now, (Int)m_player->getPlayerIndex(), (UnsignedInt)it->first,
					node == nullptr ? "the node is gone" : !still ? "it is held now" : it->second.units.empty() ? "all lost" : "out of time" );
			m_nodeMissions.erase( it++ );
			continue;
		}
		for( size_t u = 0; u < it->second.units.size(); ++u )
			busy.insert( it->second.units[u] );
		// (a taker that stopped short of its node, its attack-move over, goes on to it)
		const Real radius = TiberiumZoneNodeUpdate::getCaptureRadius( node );
		for( size_t u = 0; u < it->second.units.size(); ++u )
		{
			Object *unit = TheGameLogic->findObjectByID( it->second.units[u] );
			AIUpdateInterface *ai = unit->getAIUpdateInterface();
			if( ai != nullptr && ai->isIdle() && !isSquadFighting( unit )
					&& distanceSquared( *node->getPosition(), unit->getPosition() ) > radius * radius * 0.49f )
			{
				std::vector<Object *> one( 1, unit );
				attackMove( one, *node->getPosition(), STANCE_GUARD );
			}
		}
		++it;
	}

	// its takers are no longer free for its waves, pushes or defence
	std::vector<Object *> *pools[] = { &freeHome, &freeAfield, &idleHome };
	for( Int p = 0; p < 3; ++p )
	{
		std::vector<Object *> kept;
		for( size_t i = 0; i < pools[p]->size(); ++i )
			if( busy.count( (*pools[p])[i]->getID() ) == 0 )
				kept.push_back( (*pools[p])[i] );
		pools[p]->swap( kept );
	}

	// new takers: the wanted nodes nearest its base first, a few at once by its difficulty
	const GameDifficulty difficulty = getAIDifficulty();
	const Int most = difficulty == DIFFICULTY_EASY ? 1 : difficulty == DIFFICULTY_HARD ? 3 : 2;
	std::sort( wanted.begin(), wanted.end(), [&base]( const Wanted &a, const Wanted &b )
		{
			const Real da = distanceSquared( base, a.node->getPosition() ), db = distanceSquared( base, b.node->getPosition() );
			return da != db ? da < db : a.node->getID() < b.node->getID();
		} );
	for( size_t w = 0; w < wanted.size() && (Int)m_nodeMissions.size() < most; ++w )
	{
		Object *node = wanted[w].node;
		if( m_nodeMissions.count( node->getID() ) > 0 )
			continue;
		std::map<ObjectID, NodeLosses>::const_iterator lost = m_nodeLosses.find( node->getID() );
		if( lost != m_nodeLosses.end() && now < lost->second.retry )
			continue;
		const Int needed = min( NODE_MOST_TAKERS, ( wanted[w].enemy ? NODE_RETAKERS : NODE_TAKERS )
			+ 2 * ( lost != m_nodeLosses.end() ? lost->second.count : 0 ) );
		// its free units nearest the node (at home first: those afield are pushing on), ties by id
		std::vector<Object *> candidates = freeHome;
		candidates.insert( candidates.end(), freeAfield.begin(), freeAfield.end() );
		if( (Int)candidates.size() < needed )
			break;
		const Coord3D at = *node->getPosition();
		std::sort( candidates.begin(), candidates.end(), [&at]( Object *a, Object *b )
			{
				const Real da = distanceSquared( at, a->getPosition() ), db = distanceSquared( at, b->getPosition() );
				return da != db ? da < db : a->getID() < b->getID();
			} );
		candidates.resize( needed );
		NodeMission mission;
		mission.started = now;
		std::set<ObjectID> taken;
		for( size_t c = 0; c < candidates.size(); ++c )
		{
			mission.units.push_back( candidates[c]->getID() );
			taken.insert( candidates[c]->getID() );
			m_idleSince.erase( candidates[c]->getID() );
		}
		m_nodeMissions[ node->getID() ] = mission;
		attackMove( candidates, at, STANCE_GUARD );
		for( Int p = 0; p < 3; ++p )
		{
			std::vector<Object *> kept;
			for( size_t i = 0; i < pools[p]->size(); ++i )
				if( taken.count( (*pools[p])[i]->getID() ) == 0 )
					kept.push_back( (*pools[p])[i] );
			pools[p]->swap( kept );
		}
		if( TiberiumTest::isActive() )
			TiberiumTest::log( "frame %u: AI player %d sends %d units to take node %u (%s) at %.0f %.0f, %s", now, (Int)m_player->getPlayerIndex(),
				(Int)candidates.size(), (UnsignedInt)node->getID(), node->getTemplate()->getName().str(), at.x, at.y,
				wanted[w].enemy ? "an enemy's" : "nobody's" );
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.02) its garrisons, as Kane's Wrath's AI's Garrison state has them (its Defensive, Guerilla
	and Optimal personalities; C&C4's Defense ones, DefenseGarrisonRelaxed): a free infantry unit that can attack (a squad: its
	soldiers) sent into an empty building nobody holds that takes a garrison (a civilian house, a tower), up to
	GARRISONS_HELD at once (easy: one, as its Optimal and Guerilla ones garrison only late in an easy game). Not one its own
	game's data keeps out of garrisons (SKIRMISH_AI_DONT_GARRISON: commandos, engineers, Kane's Wrath's Black Hand, cyborg,
	Shadow, grenadier and Zone Trooper squads), nor a harvester or one left out of select-all, as both games' teams leave them.
	Which building is the project's own rule (Kane's Wrath's NeutralGarrison heuristic is in its engine): the nearest to its
	base within GARRISON_RANGE, with no enemy within GARRISON_SAFE of it. Those inside keep it (its team's AlwaysRelease is
	false): they are no longer free for its waves, pushes or defence. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::garrisonBuildings( const Coord3D &base, std::vector<Object *> &freeHome, std::vector<Object *> &freeAfield,
	std::vector<Object *> &idleHome, UnsignedInt now )
{
	// whether a building takes a garrison, and holds nobody's (a civilian's, the neutral player's) or its own
	struct Garrisons
	{
		static ContainModuleInterface *contain( Object *b )
		{
			ContainModuleInterface *c = b != nullptr && !b->isEffectivelyDead() ? b->getContain() : nullptr;
			return c != nullptr && c->isGarrisonable() ? c : nullptr;
		}
		static Bool nobodys( const Object *b )
		{
			const Player *holder = b->getControllingPlayer();
			return holder == nullptr || holder == ThePlayerList->getNeutralPlayer() || !holder->isPlayableSide();
		}
	};
	// the garrisons under way and held: the unit alive and its, the building standing and not another's, in time
	std::set<ObjectID> busy;
	for( std::map<ObjectID, GarrisonMission>::iterator it = m_garrisons.begin(); it != m_garrisons.end(); )
	{
		Object *building = TheGameLogic->findObjectByID( it->first );
		Object *unit = TheGameLogic->findObjectByID( it->second.unit );
		ContainModuleInterface *c = Garrisons::contain( building );
		const Bool alive = unit != nullptr && !unit->isEffectivelyDead() && unit->getControllingPlayer() == m_player;
		// (inside: it holds the building, which is its player's now; a squad's soldiers inside, the squad keeps with them)
		const Bool held = c != nullptr && c->getContainCount() > 0 && building->getControllingPlayer() == m_player;
		const Bool lost = c == nullptr || ( !held && !Garrisons::nobodys( building ) ) || !alive;
		const Bool late = !held && now - it->second.started >= GARRISON_GIVE_UP;
		if( lost || late )
		{
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d's garrison of %u: %s", now, (Int)m_player->getPlayerIndex(), (UnsignedInt)it->first,
					c == nullptr ? "the building is gone" : !alive ? "its unit is lost" : late ? "out of time" : "another holds it" );
			if( alive && !held && unit->getAI() != nullptr )
				unit->getAI()->aiIdle( CMD_FROM_AI );
			m_garrisons.erase( it++ );
			continue;
		}
		if( held && !it->second.inside )
		{
			it->second.inside = TRUE;
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d garrisons its %s at %.0f %.0f with its %s", now, (Int)m_player->getPlayerIndex(),
					building->getTemplate()->getName().str(), building->getPosition()->x, building->getPosition()->y,
					unit->getTemplate()->getName().str() );
		}
		// (one stopped short, its order lost: in again)
		if( !held && unit->getAI() != nullptr && unit->getAI()->isIdle() && !isSquadFighting( unit ) )
			unit->getAI()->aiEnter( building, CMD_FROM_AI );
		busy.insert( unit->getID() );
		++it;
	}
	std::vector<Object *> *pools[] = { &freeHome, &freeAfield, &idleHome };
	for( Int p = 0; p < 3; ++p )
		pools[p]->erase( std::remove_if( pools[p]->begin(), pools[p]->end(), [&busy]( Object *o )
			{ return busy.count( o->getID() ) > 0; } ), pools[p]->end() );

	// a new one, one a look
	if( (Int)m_garrisons.size() >= ( getAIDifficulty() == DIFFICULTY_EASY ? 1 : GARRISONS_HELD ) )
		return;
	PartitionFilterPlayerAffiliation filterEnemy( m_player, ALLOW_ALLIES | ALLOW_NEUTRAL, false );
	PartitionFilterAlive filterAlive;
	PartitionFilterRejectByObjectStatus filterStealth( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_STEALTHED ),
		MAKE_OBJECT_STATUS_MASK2( OBJECT_STATUS_DETECTED, OBJECT_STATUS_DISGUISED ) );
	PartitionFilter *filters[] = { &filterEnemy, &filterAlive, &filterStealth, nullptr };
	Object *best = nullptr;
	Real bestDist = GARRISON_RANGE * GARRISON_RANGE;
	for( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
	{
		ContainModuleInterface *c = Garrisons::contain( obj );
		if( c == nullptr || c->getContainCount() > 0 || !Garrisons::nobodys( obj ) || m_garrisons.count( obj->getID() ) > 0 )
			continue;
		const Real d = distanceSquared( base, obj->getPosition() );
		if( d > bestDist || ( d == bestDist && best != nullptr && obj->getID() > best->getID() ) )
			continue;
		if( ThePartitionManager->getClosestObject( obj, GARRISON_SAFE, FROM_BOUNDINGSPHERE_2D, filters ) != nullptr )
			continue;
		best = obj;
		bestDist = d;
	}
	if( best == nullptr )
		return;
	// its free infantry that can go in (a squad: one of its soldiers, and room for all of them), the nearest first, ties by id
	ContainModuleInterface *c = best->getContain();
	const Coord3D at = *best->getPosition();
	std::vector<Object *> candidates = freeHome;
	candidates.insert( candidates.end(), freeAfield.begin(), freeAfield.end() );
	std::sort( candidates.begin(), candidates.end(), [&at]( Object *a, Object *b )
		{
			const Real da = distanceSquared( at, a->getPosition() ), db = distanceSquared( at, b->getPosition() );
			return da != db ? da < db : a->getID() < b->getID();
		} );
	Object *unit = nullptr;
	for( size_t i = 0; i < candidates.size() && unit == nullptr; ++i )
	{
		Object *one = candidates[i];
		if( !one->isKindOf( KINDOF_INFANTRY ) || !one->isKindOf( KINDOF_CAN_ATTACK ) || one->isKindOf( KINDOF_SKIRMISH_AI_DONT_GARRISON )
			|| one->isKindOf( KINDOF_IGNORES_SELECT_ALL ) || one->isKindOf( KINDOF_HARVESTER ) || isSquadFighting( one ) )
			continue;
		std::vector<Object *> soldiers;
		const SquadUpdate *squad = SquadUpdate::getSquadUpdate( one );
		if( squad != nullptr )
			squad->getSoldiers( soldiers );
		else
			soldiers.push_back( one );
		if( soldiers.empty() || (Int)soldiers.size() > c->getContainMax() - (Int)c->getContainCount()
			|| soldiers.front()->isKindOf( KINDOF_SKIRMISH_AI_DONT_GARRISON ) )
			continue;
		if( c->isValidContainerFor( soldiers.front(), TRUE ) )
			unit = one;
	}
	if( unit == nullptr )
		return;
	GarrisonMission mission;
	mission.unit = unit->getID();
	mission.started = now;
	mission.inside = FALSE;
	m_garrisons[ best->getID() ] = mission;
	m_idleSince.erase( unit->getID() );
	unit->getAI()->aiEnter( best, CMD_FROM_AI );
	for( Int p = 0; p < 3; ++p )
		pools[p]->erase( std::remove( pools[p]->begin(), pools[p]->end(), unit ), pools[p]->end() );
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI player %d sends its %s to garrison its %s at %.0f %.0f, %.0f from its base", now,
			(Int)m_player->getPlayerIndex(), unit->getTemplate()->getName().str(), best->getTemplate()->getName().str(), at.x, at.y,
			WWMath::Sqrt( bestDist ) );
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) its base where its scripts stop building it. A side with a Tiberium start (C&C4's
	Crawlers, Kane's Wrath's MCVs) plays Zero Hour's skirmish scripts, written for Zero Hour's economy: measured, the Kane's
	Wrath sides built a command center and barracks and nothing more in five minutes, with $24000 unspent, on C&C4's
	maps and on Zero Hour's. When nothing of its base has been begun for a while and its scripts have asked for
	nothing it can build now, it marks the next structure of its build list for building, as a script's request (the
	base builder then builds it): an income first, a vehicle factory, its tech, an airfield (each where it has none),
	then the rest in the list's order, its superweapon not before eight minutes. Zero Hour's own sides are left to
	their scripts. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::commandBase()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if( now < m_nextBaseFrame || m_player == nullptr || !m_player->isPlayerActive() )
		return;
	m_nextBaseFrame = now + BASE_PERIOD;

	// its structures by kind
	Muster muster;
	m_player->iterateObjects( musterOne, &muster );
	// Tiberium Project (12.16) a structure that refills its squads, for any side whose data has them
	buildForSquads( muster.soldiers, muster.structures, now );
	const PlayerTemplate *side = m_player->getPlayerTemplate();
	if( side == nullptr || side->getStartArrivalCount() == 0 )
		return;
	// Tiberium Project (12.16) another factory, when its money piles up
	buildForSurplus( muster.structures, muster.dozers, now );

	// whether its base is being built (its construction yards' too) or waits on a request it can meet now
	Bool busy = !m_yardOrders.empty();
	for( size_t i = 0; i < muster.structures.size() && !busy; ++i )
		busy = muster.structures[i]->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION );
	const Int money = (Int)m_player->getMoney()->countMoney();
	for( BuildListInfo *info = m_player->getBuildList(); info != nullptr && !busy; info = info->getNext() )
	{
		Object *bldg = TheGameLogic->findObjectByID( info->getObjectID() );
		if( bldg != nullptr )
		{
			busy = bldg->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION );
			continue;
		}
		if( !info->isPriorityBuild() || !info->isBuildable() )
			continue;
		const ThingTemplate *plan = TheThingFactory->findTemplate( info->getTemplateName() );
		Object *dozer = plan != nullptr ? findDozer( info->getLocation() ) : nullptr;
		if( ( dozer != nullptr && TheBuildAssistant->canMakeUnit( dozer, plan ) == CANMAKE_OK )
			|| ( plan != nullptr && findYard( plan, FALSE ) != nullptr && money >= plan->calcCostToBuild( m_player ) ) )
			busy = TRUE;
	}
	if( busy || ( muster.dozers == 0 && findYard( nullptr, FALSE ) == nullptr ) )
	{
		m_baseBusySince = now;
		return;
	}
	if( now - m_baseBusySince < BASE_STALL )
		return;

	// the next structure: by its role where it has none of that role, else in the list's order
	const KindOfType roles[] = { KINDOF_CASH_GENERATOR, KINDOF_FS_WARFACTORY, KINDOF_FS_STRATEGY_CENTER, KINDOF_FS_AIRFIELD };
	const Int roleCount = (Int)( sizeof( roles ) / sizeof( roles[0] ) );
	Bool haveRole[ 4 ] = { FALSE, FALSE, FALSE, FALSE };
	for( size_t i = 0; i < muster.structures.size(); ++i )
		for( Int r = 0; r < roleCount; ++r )
			if( muster.structures[i]->isKindOf( roles[r] ) || ( r == 0 && muster.structures[i]->isKindOf( KINDOF_FS_SUPPLY_CENTER ) ) )
				haveRole[r] = TRUE;
	BuildListInfo *best = nullptr;
	Int bestRank = 99;
	for( BuildListInfo *info = m_player->getBuildList(); info != nullptr; info = info->getNext() )
	{
		if( info->getObjectID() != INVALID_ID || !info->isBuildable() || info->isPriorityBuild() )
			continue;
		const ThingTemplate *plan = TheThingFactory->findTemplate( info->getTemplateName() );
		if( plan == nullptr || !isLocationSafe( info->getLocation(), plan ) )
			continue;
		if( plan->isKindOf( KINDOF_FS_SUPERWEAPON ) && now < SUPERWEAPON_AFTER )
			continue;
		// (a builder of its that can put it up: a dozer, or a construction yard)
		Object *dozer = findDozer( info->getLocation() );
		const Bool buildable = ( dozer != nullptr && TheBuildAssistant->canMakeUnit( dozer, plan ) == CANMAKE_OK )
			|| findYard( plan, FALSE ) != nullptr;
		if( !buildable || money < plan->calcCostToBuild( m_player ) + RESERVE )
			continue;
		Int rank = roleCount;
		for( Int r = 0; r < roleCount && rank == roleCount; ++r )
			if( !haveRole[r] && ( plan->isKindOf( roles[r] ) || ( r == 0 && plan->isKindOf( KINDOF_FS_SUPPLY_CENTER ) ) ) )
				rank = r;
		if( plan->isKindOf( KINDOF_FS_SUPERWEAPON ) )
			rank = roleCount + 1;
		if( rank < bestRank )
		{
			best = info;
			bestRank = rank;
		}
	}
	if( best == nullptr )
		return;
	best->markPriorityBuild();
	m_baseBusySince = now;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI player %d's base: its scripts idle, it builds %s at %.0f %.0f", now, (Int)m_player->getPlayerIndex(),
			best->getTemplateName().str(), best->getLocation()->x, best->getLocation()->y );
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) its squads short of soldiers (Kane's Wrath's): one with nothing to do goes to the
	nearest structure of its own that brings its dead back (SquadReinforceUpdate, which refills a squad standing by it),
	at home when it lacks a soldier, afield when it has lost half of them or more, while it can pay for them and the
	structure is working (not waiting on its upgrade or power, disabled, or with an enemy near). It stays there until it
	is full; if its structure is lost, or it is not full in time, it goes back to its duties and is not sent again for a
	while; one its scripts take into a team of theirs is theirs. A structure gets no more squads than it refills at once, and one more waiting. The squads on their way are
	taken out of the units free for the rest. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::refillSquads( const Coord3D &base, const std::vector<Object *> &structures, std::vector<Object *> &freeHome,
	std::vector<Object *> &freeAfield, std::vector<Object *> &idleHome, UnsignedInt now )
{
	const Int playerIndex = (Int)m_player->getPlayerIndex();

	// (its node takers are its node missions')
	std::set<ObjectID> takers;
	for( std::map<ObjectID, NodeMission>::const_iterator it = m_nodeMissions.begin(); it != m_nodeMissions.end(); ++it )
		takers.insert( it->second.units.begin(), it->second.units.end() );

	// the squads on their way, or being refilled: kept at it, or back to their duties
	std::set<ObjectID> busy;
	std::map<ObjectID, Int> serving;
	for( std::map<ObjectID, RefillMission>::iterator it = m_refills.begin(); it != m_refills.end(); )
	{
		Object *squad = TheGameLogic->findObjectByID( it->first );
		SquadUpdate *su = squad != nullptr && !squad->isEffectivelyDead() ? SquadUpdate::getSquadUpdate( squad ) : nullptr;
		Object *structure = TheGameLogic->findObjectByID( it->second.structure );
		SquadReinforceUpdate *refiller = structure != nullptr && !structure->isEffectivelyDead()
			&& structure->getControllingPlayer() == m_player ? SquadReinforceUpdate::find( structure ) : nullptr;
		const char *end = nullptr;
		Bool wait = FALSE;
		if( su == nullptr )
			end = "lost";
		else if( su->getStrength() >= su->getCapacity() )
			end = "full again";
		else if( ( squad->getTeam() != nullptr ? squad->getTeam()->getID() : TEAM_ID_INVALID ) != it->second.team )
			end = "taken by its scripts";
		else if( refiller == nullptr || !refiller->serves( squad ) )
		{
			end = "its structure is gone";
			wait = TRUE;
		}
		else if( now - it->second.started >= REFILL_GIVE_UP )
		{
			end = "not full in time";
			wait = TRUE;
		}
		if( end != nullptr )
		{
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d's squad %u: %s (%d of %d, %s)", now, playerIndex, (UnsignedInt)it->first, end,
					su != nullptr ? su->getStrength() : 0, su != nullptr ? su->getCapacity() : 0,
					su != nullptr ? SquadUpdate::getReinforceStatusName( su->getReinforceStatus() ) : "-" );
			if( wait )
				m_refillRetry[ it->first ] = now + REFILL_RETRY;
			m_refills.erase( it++ );
			continue;
		}
		// (one that stopped short of its structure goes on to it)
		AIUpdateInterface *ai = squad->getAIUpdateInterface();
		if( ai != nullptr && ai->isIdle() && !isSquadFighting( squad ) && !standsBy( squad, structure, refiller ) )
			goRefill( squad, structure, refiller );
		busy.insert( it->first );
		++serving[ it->second.structure ];
		++it;
	}
	for( std::map<ObjectID, UnsignedInt>::iterator it = m_refillRetry.begin(); it != m_refillRetry.end(); )
	{
		if( now >= it->second || TheGameLogic->findObjectByID( it->first ) == nullptr )
			m_refillRetry.erase( it++ );
		else
			++it;
	}

	// its structures that refill squads and are working
	std::vector<Object *> refillers;
	for( size_t i = 0; i < structures.size(); ++i )
	{
		SquadReinforceUpdate *refiller = SquadReinforceUpdate::find( structures[i] );
		if( refiller != nullptr && refiller->getHold() == REINFORCE_WORKING )
			refillers.push_back( structures[i] );
	}

	// a squad short of soldiers, with nothing to do: to the nearest of them that serves it and has room
	std::vector<Object *> *pools[] = { &idleHome, &freeHome, &freeAfield };
	const Int poolCount = (Int)( sizeof( pools ) / sizeof( pools[0] ) );
	const Int money = (Int)m_player->getMoney()->countMoney();
	Int committed = 0;
	std::set<ObjectID> looked;
	for( Int p = 0; p < poolCount && !refillers.empty(); ++p )
	{
		for( size_t i = 0; i < pools[p]->size(); ++i )
		{
			Object *squad = (*pools[p])[i];
			if( !looked.insert( squad->getID() ).second || busy.count( squad->getID() ) > 0 || takers.count( squad->getID() ) > 0
					|| m_refillRetry.count( squad->getID() ) > 0 )
				continue;
			SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
			if( su == nullptr || !su->isReinforceable() )
				continue;
			const Int strength = su->getStrength();
			const Int capacity = su->getCapacity();
			const Bool home = distanceSquared( base, squad->getPosition() ) <= HOME * HOME;
			if( strength >= capacity || ( !home && strength * 2 > capacity ) )
				continue;
			const Int cost = ( capacity - strength ) * su->getReinforceCost( m_player );
			if( committed + cost > money )
				continue;
			Object *best = nullptr;
			Real bestDistance = 0.0f;
			for( size_t k = 0; k < refillers.size(); ++k )
			{
				SquadReinforceUpdate *refiller = SquadReinforceUpdate::find( refillers[k] );
				const Int room = refiller->getMaxSquads() > 0 ? refiller->getMaxSquads() + 1 : 4;
				if( !refiller->serves( squad ) || serving[ refillers[k]->getID() ] >= room )
					continue;
				const Real d = distanceSquared( *refillers[k]->getPosition(), squad->getPosition() );
				if( best == nullptr || d < bestDistance )
				{
					best = refillers[k];
					bestDistance = d;
				}
			}
			if( best == nullptr )
				continue;
			goRefill( squad, best, SquadReinforceUpdate::find( best ) );
			RefillMission mission;
			mission.structure = best->getID();
			mission.started = now;
			mission.team = squad->getTeam() != nullptr ? squad->getTeam()->getID() : TEAM_ID_INVALID;
			m_refills[ squad->getID() ] = mission;
			busy.insert( squad->getID() );
			++serving[ best->getID() ];
			committed += cost;
			m_idleSince.erase( squad->getID() );
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d sends its %s %u (%d of %d, %s) to be refilled at its %s at %.0f %.0f", now, playerIndex,
					squad->getTemplate()->getName().str(), (UnsignedInt)squad->getID(), strength, capacity, home ? "at home" : "afield",
					best->getTemplate()->getName().str(), best->getPosition()->x, best->getPosition()->y );
		}
	}

	// the squads on their way are not free for the rest
	for( Int p = 0; p < poolCount && !busy.empty(); ++p )
	{
		std::vector<Object *> kept;
		for( size_t i = 0; i < pools[p]->size(); ++i )
			if( busy.count( (*pools[p])[i]->getID() ) == 0 )
				kept.push_back( (*pools[p])[i] );
		pools[p]->swap( kept );
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) a structure that refills its squads (SquadReinforceUpdate), when it has squads that
	could be refilled and has none of those structures, standing, being built or asked for: the first its builder can
	put up and it can afford, on rings round its base's middle where it may build and it is safe, asked of its base
	builder as its scripts ask (a priority entry of its build list, built once, rebuilt if lost, as theirs are). Its
	data decides: Zero Hour's own sides have no squads, nor such structures. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::buildForSquads( const std::vector<Object *> &soldiers, const std::vector<Object *> &structures, UnsignedInt now )
{
	Int squads = 0;
	for( size_t i = 0; i < soldiers.size(); ++i )
	{
		SquadUpdate *su = SquadUpdate::getSquadUpdate( soldiers[i] );
		if( su != nullptr && su->isReinforceable() )
			++squads;
	}
	if( squads < REFILL_SQUADS )
		return;
	for( size_t i = 0; i < structures.size(); ++i )
		if( SquadReinforceUpdate::find( structures[i] ) != nullptr )
			return;
	for( BuildListInfo *info = m_player->getBuildList(); info != nullptr; info = info->getNext() )
	{
		const ThingTemplate *plan = TheThingFactory->findTemplate( info->getTemplateName() );
		if( plan != nullptr && refillsSquads( plan )
				&& ( TheGameLogic->findObjectByID( info->getObjectID() ) != nullptr || info->isPriorityBuild() ) )
			return;
	}

	// what its builder can put up that refills squads
	Coord3D center;
	if( !getCommandBase( &center ) )
	{
		if( structures.empty() )
			return;
		center = *structures.front()->getPosition();
	}
	Object *dozer = findDozer( &center );
	// Tiberium Project (12.16) else its construction yard's
	BaseConstructionUpdate *yard = dozer == nullptr ? BaseConstructionUpdate::find( findYard( nullptr, FALSE ) ) : nullptr;
	const AsciiString setName = dozer != nullptr ? dozer->getCommandSetString() : yard != nullptr ? yard->getCommandSetName() : AsciiString::TheEmptyString;
	const CommandSet *set = !setName.isEmpty() && TheControlBar != nullptr ? TheControlBar->findCommandSet( setName ) : nullptr;
	if( set == nullptr )
		return;
	const CommandSet *pages[ ControlBar::MAX_COMMAND_SET_PAGES ];
	const Int pageCount = TheControlBar->getCommandSetPages( set, pages, ControlBar::MAX_COMMAND_SET_PAGES );
	const Int money = (Int)m_player->getMoney()->countMoney();
	const ThingTemplate *plan = nullptr;
	for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount && plan == nullptr; ++b )
	{
		const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
		if( button == nullptr || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT || button->getThingTemplate() == nullptr )
			continue;
		const ThingTemplate *kind = button->getThingTemplate();
		const Bool canMake = dozer != nullptr ? TheBuildAssistant->canMakeUnit( dozer, kind ) == CANMAKE_OK : yard->canBuildNow( kind );
		if( refillsSquads( kind ) && canMake && money >= kind->calcCostToBuild( m_player ) + RESERVE )
			plan = kind;
	}
	if( plan == nullptr )
		return;

	Coord3D at;
	if( !askToBuild( plan, center, &at ) )
		return;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI player %d's base: for its %d squads, it builds %s at %.0f %.0f", now, (Int)m_player->getPlayerIndex(),
			squads, plan->getName().str(), at.x, at.y );
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) a structure asked of its base builder: on rings round its base's middle, the first
	place it may build on that is safe; first in its build list, as its scripts ask (and rebuilt if lost, as theirs are).
	FALSE where there is no such place. */
//----------------------------------------------------------------------------------------------------------
Bool AISkirmishPlayer::askToBuild( const ThingTemplate *plan, const Coord3D &center, Coord3D *at )
{
	const Real angle = plan->getPlacementViewAngle();
	const Real step = 2.0f * plan->getTemplateGeometryInfo().getBoundingCircleRadius() + 30.0f;
	Bool found = FALSE;
	for( Int ring = 2; ring <= 8 && !found; ++ring )
	{
		const Int spots = 6 * ring;
		for( Int k = 0; k < spots && !found; ++k )
		{
			const Real a = 2.0f * PI * (Real)k / (Real)spots;
			at->x = center.x + ring * step * WWMath::CosTrig( a );
			at->y = center.y + ring * step * WWMath::SinTrig( a );
			at->z = TheTerrainLogic->getGroundHeight( at->x, at->y );
			found = TheBuildAssistant->isLocationLegalToBuild( at, plan, angle,
				BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player ) == LBC_OK
				&& isLocationSafe( at, plan );
		}
	}
	// (isLocationLegalToBuild shows where it would build, as for a player placing a building: none of it is the AI's to show)
	if( TheTerrainVisual != nullptr )
		TheTerrainVisual->removeAllBibs();
	if( !found )
		return FALSE;
	// (a build list's place is on the ground: its builder adds the ground's height)
	at->z = 0.0f;
	m_player->addToPriorityBuildList( plan->getName(), at, angle );
	return TRUE;
}

namespace
{
	/// Tiberium Project (12.16) whether its builder (a dozer, else a construction yard) can put this up now
	Bool canPutUp( const ThingTemplate *what, Object *dozer, BaseConstructionUpdate *yard )
	{
		return dozer != nullptr ? TheBuildAssistant->canMakeUnit( dozer, what ) == CANMAKE_OK : yard != nullptr && yard->canBuildNow( what );
	}

	/// Tiberium Project (12.16) the structure a factory waits for (the first of its prerequisites' Object lines it lacks):
	/// the first of that line's choices its builder can put up now, else what one of them waits for in turn (a supply
	/// center waiting for a power plant); null where it waits for nothing it can build, or may not be built at all
	const ThingTemplate *awaitedStructure( const Player *player, const ThingTemplate *factory, Object *dozer, BaseConstructionUpdate *yard, Int depth = 0 )
	{
		if( depth > 3 || !player->allowedToBuild( factory ) || factory->getBuildable() == BSTATUS_NO )
			return nullptr;
		for( Int i = 0; i < factory->getPrereqCount(); ++i )
		{
			const ProductionPrerequisite *line = factory->getNthPrereq( i );
			if( line->isSatisfied( player ) )
				continue;
			const ThingTemplate *choices[ 8 ];
			const Int count = line->getAllPossibleBuildFacilityTemplates( choices, 8 );
			for( Int c = 0; c < count; ++c )
				if( choices[c] != nullptr && canPutUp( choices[c], dozer, yard ) )
					return choices[c];
			for( Int c = 0; c < count; ++c )
			{
				const ThingTemplate *deeper = choices[c] != nullptr && !player->canBuild( choices[c] )
					? awaitedStructure( player, choices[c], dozer, yard, depth + 1 ) : nullptr;
				if( deeper != nullptr )
					return deeper;
			}
			return nullptr;
		}
		return nullptr;
	}
}

/// Tiberium Project (12.16) whether a structure of this kind is on its way: being built, held by a yard of its, or asked
/// of its base builder and not begun
Bool AISkirmishPlayer::structureComing( const ThingTemplate *plan ) const
{
	Int all = 0, done = 0;
	m_player->countObjectsByThingTemplate( 1, &plan, TRUE, &all, FALSE );
	m_player->countObjectsByThingTemplate( 1, &plan, TRUE, &done, TRUE );
	if( all > done )
		return TRUE;
	for( size_t i = 0; i < m_yardOrders.size(); ++i )
		if( m_yardOrders[i].plan == plan->getName() )
			return TRUE;
	for( BuildListInfo *info = m_player->getBuildList(); info != nullptr; info = info->getNext() )
		if( info->isPriorityBuild() && info->isBuildable() && info->getTemplateName() == plan->getName()
				&& TheGameLogic->findObjectByID( info->getObjectID() ) == nullptr )
			return TRUE;
	return FALSE;
}

/// Tiberium Project (12.16) its build list's first entry of this kind that stands unbuilt and is not yet asked for, at a
/// spot that is safe (null: none)
BuildListInfo *AISkirmishPlayer::unbuiltEntry( const ThingTemplate *plan )
{
	for( BuildListInfo *info = m_player->getBuildList(); info != nullptr; info = info->getNext() )
	{
		if( info->isPriorityBuild() || !info->isBuildable() || info->getTemplateName() != plan->getName()
				|| TheGameLogic->findObjectByID( info->getObjectID() ) != nullptr || yardHolds( info ) )
			continue;
		if( isLocationSafe( info->getLocation(), plan ) )
			return info;
	}
	return nullptr;
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) its money left unspent (a side with a Tiberium start): held over SURPLUS for
	SURPLUS_TIME with its army under three quarters of its command points, it asks its base builder for another
	factory, of the kind it has fewest of (a war factory before a barracks, a barracks before an airfield), up to 2, 3 or
	4 of a kind by difficulty; a power plant first where the factory would leave it short of power. One at a time: none
	while a factory or plant is being built or asked for and not begun. (Measured: Kane's Wrath's Nod AI held $21000 to
	$39000 for most of a game with one barracks; in the free-for-all Kane's Wrath's AIs were overrun with $23000 to
	$68000 unspent.) Tiberium Project @feature (12.16) a factory that waits for a structure it lacks (its prerequisites,
	in turn: the Kane's Wrath sides' war factories and airfields, Zero Hour's, wait for a supply center, which waits for
	a power plant) has that built first, at its build list's own spot where the list has one unbuilt (a refinery's by
	its field), as its scripts would ask, else about its base; none while one is being built or asked for. (Measured:
	in four 400-second games the Kane's Wrath AIs' money piled up from the start and all 41 factories they asked for
	were barracks, the first at 38 s, 40 of them before their first power plant; their supply centers came from their
	build lists at 144 to 173 s, or never; their barracks built 9 to 76 squads each, their war factories and airfields
	3 units in all.) */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::buildForSurplus( const std::vector<Object *> &structures, Int dozers, UnsignedInt now )
{
	const Int money = (Int)m_player->getMoney()->countMoney();
	if( money < SURPLUS )
	{
		m_richSince = 0;
		return;
	}
	if( m_richSince == 0 )
		m_richSince = now;
	if( now - m_richSince < SURPLUS_TIME || ( dozers == 0 && findYard( nullptr, FALSE ) == nullptr ) )
		return;
	// (its army at its cap: another factory would build nothing)
	if( m_player->hasCommandPoints() && 4 * m_player->getCommandPointsUsed() >= 3 * m_player->getCommandPointCap() )
		return;

	// one at a time (its factories counted with those being built)
	const KindOfType *kinds = FACTORY_KINDS;
	const Int kindCount = FACTORY_KIND_COUNT;
	Factories factories;
	factories.have[0] = factories.have[1] = factories.have[2] = 0;
	factories.building = FALSE;
	m_player->iterateObjects( countFactory, &factories );
	if( factories.building )
		return;
	const Int *have = factories.have;
	for( BuildListInfo *info = m_player->getBuildList(); info != nullptr; info = info->getNext() )
	{
		if( !info->isPriorityBuild() || !info->isBuildable() || TheGameLogic->findObjectByID( info->getObjectID() ) != nullptr )
			continue;
		const ThingTemplate *asked = TheThingFactory->findTemplate( info->getTemplateName() );
		if( asked == nullptr )
			continue;
		if( asked->isKindOf( KINDOF_FS_POWER ) )
			return;
		for( Int k = 0; k < kindCount; ++k )
			if( asked->isKindOf( kinds[k] ) )
				return;
	}

	// what its builder can put up
	Coord3D center;
	if( !getCommandBase( &center ) )
	{
		if( structures.empty() )
			return;
		center = *structures.front()->getPosition();
	}
	Object *dozer = findDozer( &center );
	// Tiberium Project (12.16) else its construction yard's
	BaseConstructionUpdate *yard = dozer == nullptr ? BaseConstructionUpdate::find( findYard( nullptr, FALSE ) ) : nullptr;
	const AsciiString setName = dozer != nullptr ? dozer->getCommandSetString() : yard != nullptr ? yard->getCommandSetName() : AsciiString::TheEmptyString;
	const CommandSet *set = !setName.isEmpty() && TheControlBar != nullptr ? TheControlBar->findCommandSet( setName ) : nullptr;
	if( set == nullptr )
		return;
	const CommandSet *pages[ ControlBar::MAX_COMMAND_SET_PAGES ];
	const Int pageCount = TheControlBar->getCommandSetPages( set, pages, ControlBar::MAX_COMMAND_SET_PAGES );
	const GameDifficulty difficulty = getAIDifficulty();
	const Int most = difficulty == DIFFICULTY_EASY ? 2 : difficulty == DIFFICULTY_HARD ? 4 : 3;
	const ThingTemplate *plan = nullptr, *plant = nullptr, *wanted = nullptr;
	Int planKind = kindCount;
	for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount; ++b )
	{
		const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
		if( button == nullptr || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT || button->getThingTemplate() == nullptr )
			continue;
		const ThingTemplate *kind = button->getThingTemplate();
		Int kindOf = kindCount;
		for( Int k = 0; k < kindCount && kindOf == kindCount; ++k )
			if( kind->isKindOf( kinds[k] ) )
				kindOf = k;
		const Bool canMake = canPutUp( kind, dozer, yard );
		// Tiberium Project (12.16) a factory that waits for a structure it lacks: that structure, where it can be built now
		const ThingTemplate *build = kind;
		if( !canMake )
		{
			build = kindOf < kindCount && have[ kindOf ] < most && !m_player->canBuild( kind ) ? awaitedStructure( m_player, kind, dozer, yard ) : nullptr;
			if( build == nullptr )
				continue;
		}
		if( money < build->calcCostToBuild( m_player ) + RESERVE )
			continue;
		if( build == kind && plant == nullptr && kind->isKindOf( KINDOF_FS_POWER ) && kind->getEnergyProduction() > 0 )
			plant = kind;
		for( Int k = 0; k < kindCount; ++k )
		{
			if( !kind->isKindOf( kinds[k] ) || have[k] >= most )
				continue;
			if( plan == nullptr || have[k] < have[planKind] || ( have[k] == have[planKind] && k < planKind ) )
			{
				plan = build;
				wanted = kind;
				planKind = k;
			}
			break;
		}
	}
	if( plan == nullptr )
		return;
	// (one at a time: what the factory waits for already on its way)
	if( plan != wanted && structureComing( plan ) )
		return;
	// (power for it first)
	const Energy *energy = m_player->getEnergy();
	const Bool shortOfPower = plan->getEnergyProduction() < 0
		&& energy->getProduction() + plan->getEnergyProduction() < energy->getConsumption();
	const ThingTemplate *build = plan;
	if( shortOfPower && plant != nullptr )
		plan = plant;
	Coord3D at;
	// (Tiberium Project (12.16) what a factory waits for at its build list's own spot, where the list has one unbuilt)
	BuildListInfo *listed = plan == build && build != wanted ? unbuiltEntry( build ) : nullptr;
	if( listed != nullptr )
	{
		listed->markPriorityBuild();
		at = *listed->getLocation();
	}
	else if( !askToBuild( plan, center, &at ) )
		return;
	if( TiberiumTest::isActive() )
	{
		AsciiString why;
		if( build != wanted )
			why.format( "%s%s, which its %s waits for", plan == build ? "" : "power for ", build->getName().str(), wanted->getName().str() );
		else
			why.format( "%s%s", plan == build ? "" : "power for ", build->getName().str() );
		TiberiumTest::log( "frame %u: AI player %d's base: $%d unspent for %u s, it builds %s at %.0f %.0f (%s, %d of that kind%s)",
			now, (Int)m_player->getPlayerIndex(), money, ( now - m_richSince ) / LOGICFRAMES_PER_SECOND, plan->getName().str(), at.x, at.y,
			why.str(), have[ planKind ], listed != nullptr ? ", its build list's spot" : "" );
	}
	m_richSince = now;
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) its construction yards: Kane's Wrath's build-then-place base (BaseConstructionUpdate),
	where a player has a structure built, paid when it starts and one at a time, and places it in the base to rise there
	with no builder. Its base builder had built with its dozers alone (measured: Kane's Wrath's GDI AI on C4 Afflicted
	Arena starts with its MCV alone, as in Kane's Wrath, so its command center, up at 26 s, made a dozer first; that
	dozer then crossed the base to its first barracks, which stood at 50 s, where its yard builds one in 5 s and it
	rises in 3). Now its base builder hands a structure of its build list to a yard of its that is free and
	builds it now, before a dozer (which still builds what the yard does not, its defences, and in parallel), and places
	it once ready at the list's spot, or the nearest place about it where the yard may (its build areas, the ground,
	nothing in the way), sought finely near the spot and then more coarsely across its base, as a player puts a
	structure wherever the base has room (measured: the refineries the list puts by a Tiberium field had no room among
	its crystals, or stood beyond the base's build areas and zones, for the yard or its dozers). With nowhere to put it
	for half a minute it is given back, and the spot waits as a lost building's does before it is tried again; a
	structure the yard has no room for at all is its dozers', and that spot is not searched again for half a minute.
	Zero Hour's sides have no yard. */
//----------------------------------------------------------------------------------------------------------
namespace
{
	struct YardSearch
	{
		const ThingTemplate *plan;	///< one it builds now (null: any yard)
		Bool idle;									///< and free, and not disabled
		Object *found;
	};

	/// for the log: what a yard's own check says at a build list's spot (BuildAssistant's LegalBuildCode, 0 where it may
	/// stand), and whether the spot is in its build areas
	Int yardSpotCode( BaseConstructionUpdate *yard, const ThingTemplate *plan, const Coord3D &where, Real angle, Player *player, Bool *inAreas )
	{
		Coord3D at = where;
		at.z = TheTerrainLogic->getGroundHeight( at.x, at.y );
		*inAreas = yard->isWithinBuildRadius( &at );
		const Int code = (Int)TheBuildAssistant->isLocationLegalToBuild( &at, plan, angle,
			BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP, nullptr, player );
		if( TheTerrainVisual != nullptr )
			TheTerrainVisual->removeAllBibs();
		return code;
	}

	void findYardOne( Object *obj, void *data )
	{
		YardSearch *s = (YardSearch *)data;
		if( s->found != nullptr || obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_STRUCTURE )
				|| obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || obj->testStatus( OBJECT_STATUS_SOLD ) )
			return;
		BaseConstructionUpdate *yard = BaseConstructionUpdate::find( obj );
		if( yard == nullptr || ( s->plan != nullptr && !yard->canBuildNow( s->plan ) ) )
			return;
		if( s->idle && ( yard->getBuilding() != nullptr || obj->isDisabled() ) )
			return;
		s->found = obj;
	}
}

/// a construction yard of its (an object with BaseConstructionUpdate) that builds this now (null: any), and is free
Object *AISkirmishPlayer::findYard( const ThingTemplate *plan, Bool idle ) const
{
	YardSearch s;
	s.plan = plan;
	s.idle = idle;
	s.found = nullptr;
	m_player->iterateObjects( findYardOne, &s );
	return s.found;
}

/// whether one of its yards is building (or holds ready) this entry's structure for it
Bool AISkirmishPlayer::yardHolds( const BuildListInfo *info ) const
{
	for( size_t i = 0; i < m_yardOrders.size(); ++i )
	{
		const YardOrder &order = m_yardOrders[i];
		if( order.plan == info->getTemplateName() && order.at.x == info->getLocation()->x && order.at.y == info->getLocation()->y )
			return TRUE;
	}
	return FALSE;
}

/// the structure for this entry built by a yard of its that is free and builds it now (paid now), where the yard may place
/// it about the entry's spot (a spot out of its build areas is its dozers'); FALSE if none can
Bool AISkirmishPlayer::buildWithYard( const ThingTemplate *plan, BuildListInfo *info )
{
	Object *yardObj = findYard( plan, TRUE );
	BaseConstructionUpdate *yard = BaseConstructionUpdate::find( yardObj );
	if( yard == nullptr )
		return FALSE;
	// (a spot it found no room about lately is left to its dozers a while: the search for a place is long)
	const UnsignedInt now = TheGameLogic->getFrame();
	for( size_t i = 0; i < m_yardNoRoom.size(); )
	{
		const YardOrder &noRoom = m_yardNoRoom[i];
		if( now >= noRoom.nextTry )
		{
			m_yardNoRoom.erase( m_yardNoRoom.begin() + i );
			continue;
		}
		if( noRoom.plan == info->getTemplateName() && noRoom.at.x == info->getLocation()->x && noRoom.at.y == info->getLocation()->y )
			return FALSE;
		++i;
	}
	Coord3D spot;
	Bool inReach = FALSE;
	if( !findYardSpot( yardObj, plan, info, &spot, &inReach ) )
	{
		YardOrder noRoom;
		noRoom.yard = INVALID_ID;
		noRoom.plan = info->getTemplateName();
		noRoom.at = *info->getLocation();
		noRoom.readySince = 0;
		noRoom.nextTry = now + YARD_NO_ROOM_WAIT;
		m_yardNoRoom.push_back( noRoom );
		if( TiberiumTest::isActive() )
		{
			Bool inAreas = FALSE;
			const Int code = yardSpotCode( yard, plan, *info->getLocation(), info->getAngle(), m_player, &inAreas );
			TiberiumTest::log( "frame %u: AI player %d's yard leaves %s for %.0f %.0f to its dozers: %s (at the spot: placing it %d, in its build areas %d)",
				now, (Int)m_player->getPlayerIndex(), plan->getName().str(), info->getLocation()->x, info->getLocation()->y,
				inReach ? "no room about the spot" : "the spot out of its build areas", code, (Int)inAreas );
		}
		return FALSE;
	}
	if( !yard->queue( plan ) )
		return FALSE;
	YardOrder order;
	order.yard = yardObj->getID();
	order.plan = info->getTemplateName();
	order.at = *info->getLocation();
	order.readySince = 0;
	order.nextTry = 0;
	m_yardOrders.push_back( order );
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: AI player %d's yard builds %s for %.0f %.0f", now, (Int)m_player->getPlayerIndex(),
			plan->getName().str(), order.at.x, order.at.y );
	return TRUE;
}

/// a place for its yard's ready structure: the entry's spot, else the nearest about it on rings where the yard may place
/// it (BaseConstructionUpdate::place's own checks: its build areas, the ground, nothing in the way); `inReach`, when given:
/// whether any of those spots was in its build areas
Bool AISkirmishPlayer::findYardSpot( Object *yardObj, const ThingTemplate *plan, const BuildListInfo *info, Coord3D *spot, Bool *inReach )
{
	BaseConstructionUpdate *yard = BaseConstructionUpdate::find( yardObj );
	if( inReach != nullptr )
		*inReach = FALSE;
	if( yard == nullptr || plan == nullptr )
		return FALSE;
	const Real angle = info->getAngle();
	const Coord3D wanted = *info->getLocation();
	Bool found = FALSE;
	// (near the spot finely; then farther out, more coarsely, wherever its build areas reach: a player puts a structure
	// wherever its base has room for it, a refinery whose spot by a field is full among the crystals too)
	const Int farRings = (Int)( ( YARD_FAR - YARD_RINGS * YARD_STEP ) / YARD_FAR_STEP );
	for( Int ring = 0; ring <= YARD_RINGS + farRings && !found; ++ring )
	{
		const Real radius = ring <= YARD_RINGS ? ring * YARD_STEP : YARD_RINGS * YARD_STEP + ( ring - YARD_RINGS ) * YARD_FAR_STEP;
		const Int spots = ring == 0 ? 1 : ring <= YARD_RINGS ? 8 * ring : (Int)( 2.0f * PI * radius / YARD_FAR_STEP );
		for( Int k = 0; k < spots && !found; ++k )
		{
			const Real a = ring > 0 ? 2.0f * PI * (Real)k / (Real)spots : 0.0f;
			spot->x = wanted.x + radius * WWMath::CosTrig( a );
			spot->y = wanted.y + radius * WWMath::SinTrig( a );
			spot->z = TheTerrainLogic->getGroundHeight( spot->x, spot->y );
			if( !yard->isWithinBuildRadius( spot ) )
				continue;
			if( inReach != nullptr )
				*inReach = TRUE;
			found = TheBuildAssistant->isLocationLegalToBuild( spot, plan, angle,
				BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player ) == LBC_OK;
		}
	}
	// (isLocationLegalToBuild shows where it would build, as for a player placing a building: none of it is the AI's to show)
	if( TheTerrainVisual != nullptr )
		TheTerrainVisual->removeAllBibs();
	return found;
}

/// what its yards have ready, placed for the build list's entries they were built for (or another of the same kind
/// with nothing standing); one with nowhere to go for YARD_GIVE_UP is given back, and its entry waits as a lost
/// building's does; orders whose yard is lost, taken or sold, or gave up what it was building, are forgotten
void AISkirmishPlayer::placeFromYards()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	for( size_t i = 0; i < m_yardOrders.size(); )
	{
		YardOrder &order = m_yardOrders[i];
		Object *yardObj = TheGameLogic->findObjectByID( order.yard );
		BaseConstructionUpdate *yard = BaseConstructionUpdate::find( yardObj );
		if( yard == nullptr || yardObj->isEffectivelyDead() || yardObj->getControllingPlayer() != m_player || yard->getBuilding() == nullptr )
		{
			m_yardOrders.erase( m_yardOrders.begin() + i );
			continue;
		}
		if( !yard->isReady() || now < order.nextTry )
		{
			++i;
			continue;
		}
		if( order.readySince == 0 )
			order.readySince = now;
		const ThingTemplate *plan = yard->getBuilding();
		BuildListInfo *info = nullptr;
		for( BuildListInfo *b = m_player->getBuildList(); b != nullptr && info == nullptr; b = b->getNext() )
		{
			if( b->getTemplateName() == order.plan && b->getLocation()->x == order.at.x && b->getLocation()->y == order.at.y
					&& TheGameLogic->findObjectByID( b->getObjectID() ) == nullptr )
				info = b;
		}
		for( BuildListInfo *b = m_player->getBuildList(); b != nullptr && info == nullptr; b = b->getNext() )
		{
			const ThingTemplate *kind = TheThingFactory->findTemplate( b->getTemplateName() );
			if( kind != nullptr && kind->isEquivalentTo( plan ) && b->isBuildable() && !yardHolds( b )
					&& TheGameLogic->findObjectByID( b->getObjectID() ) == nullptr )
				info = b;
		}
		Coord3D spot;
		ObjectID placed = INVALID_ID;
		Bool inReach = FALSE;
		if( info != nullptr && findYardSpot( yardObj, plan, info, &spot, &inReach ) && yard->place( &spot, info->getAngle(), &placed ) )
		{
			info->setObjectID( placed );
			info->setObjectTimestamp( now + 1 );	// (non-zero: it stood there once)
			info->setUnderConstruction( true );
			info->decrementNumRebuilds();
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d's yard places %s at %.0f %.0f (its build list's %.0f %.0f), ready %u s",
					now, (Int)m_player->getPlayerIndex(), plan->getName().str(), spot.x, spot.y, info->getLocation()->x, info->getLocation()->y,
					( now - order.readySince ) / LOGICFRAMES_PER_SECOND );
			m_yardOrders.erase( m_yardOrders.begin() + i );
			// (its next structure at once, as a player starts the next when the last is placed)
			m_buildDelay = 0;
			continue;
		}
		if( info == nullptr || now - order.readySince >= YARD_GIVE_UP )
		{
			if( TiberiumTest::isActive() )
			{
				const Coord3D at = info != nullptr ? *info->getLocation() : *yardObj->getPosition();
				Bool inAreas = FALSE;
				const Int code = yardSpotCode( yard, plan, at, info != nullptr ? info->getAngle() : 0.0f, m_player, &inAreas );
				TiberiumTest::log( "frame %u: AI player %d's yard gives back %s: %s (at its spot %.0f %.0f: placing it %d, in its build areas %d)", now,
					(Int)m_player->getPlayerIndex(), plan->getName().str(),
					info == nullptr ? "its build list wants none" : inReach ? "no room about its spot" : "its spot out of its build areas",
					at.x, at.y, code, (Int)inAreas );
			}
			yard->cancel();
			if( info != nullptr )
				info->setObjectTimestamp( now + 1 );
			m_yardOrders.erase( m_yardOrders.begin() + i );
			continue;
		}
		order.nextTry = now + YARD_RETRY;
		++i;
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) its fights afield, by C&C4's unit managers' rules (AIMicroManagerLibrary.xml, R38;
	a side with a Tiberium start), every time it looks over its army:
	  - a unit in a fight that would die within its difficulty's range of time, worn down to its share of health, is
	    decommissioned (ScuttleUnitInfo: hard 35% and 15 to 30 s, so it is gone before it dies and gives no kill away;
	    medium 25% and 0 to 25 s; easy never), where the match's decommissioning is on, but for a squad its structures
	    can refill (brought back instead); its Crawler by the Crawler managers' (hard 50%, medium 25%), where it may
	    call another;
	  - its units in a fight afield (out of its home) whose side's power is under RetreatPowerAdvantage of the enemy's
	    there (hard 0.6, medium 0.5, easy never) fall back home together;
	  - an injured unit (PullbackInjuredHealthPct 35%: hard and medium) goes back to the nearest structure of its that
	    mends it (C&C4's deployed Crawlers' repair; a squad's refill), and is named in 'injured' for its waves and pushes
	    to leave it there until mended (70%; at most a minute and a half); one with nothing to mend it fights on.
	Units its scripts are gathering, its node takers and its squads on their way to a refill are left to those. */
//----------------------------------------------------------------------------------------------------------
void AISkirmishPlayer::commandFights( const Coord3D &base, const std::vector<Object *> &soldiers,
	const std::vector<Object *> &structures, const std::vector<Object *> &producers, const std::vector<Object *> &deployers,
	const std::set<const Team *> &gathering, std::set<ObjectID> &injured, UnsignedInt now )
{
	const GameDifficulty difficulty = getAIDifficulty();
	const Bool hard = difficulty == DIFFICULTY_HARD, easy = difficulty == DIFFICULTY_EASY;
	const Real retreatBelow = hard ? 0.6f : easy ? 0.0f : 0.5f;
	const Bool pullback = !easy;
	const Real scuttleShare = hard ? 0.35f : easy ? 0.0f : 0.25f;
	const Real crawlerScuttleShare = hard ? 0.5f : easy ? 0.0f : 0.25f;
	const Real dieLeast = hard ? 15.0f : 0.0f, dieMost = hard ? 30.0f : 25.0f;
	const Bool scuttles = scuttleShare > 0.0f && TheGlobalData != nullptr && TheGlobalData->m_decommissionTime > 0;

	// (its health now and the look before: the damage it takes a second, so how soon it dies at that rate)
	std::set<ObjectID> seen;
	auto lookOver = [this, &seen, now]( Object *obj, Real health ) -> Real
	{
		seen.insert( obj->getID() );
		std::map<ObjectID, HealthSeen>::iterator it = m_healthSeen.find( obj->getID() );
		if( it == m_healthSeen.end() )
		{
			HealthSeen h;
			h.health = h.before = health;
			h.frame = h.beforeFrame = now;
			h.injuredSince = 0;
			m_healthSeen[ obj->getID() ] = h;
			return -1.0f;
		}
		HealthSeen &h = it->second;
		if( h.frame != now )
		{
			h.before = h.health;
			h.beforeFrame = h.frame;
			h.health = health;
			h.frame = now;
		}
		if( h.beforeFrame >= now || h.before <= health )
			return -1.0f;
		const Real lost = ( h.before - health ) * (Real)LOGICFRAMES_PER_SECOND / (Real)( now - h.beforeFrame );
		return health / lost;	// (seconds to die at that rate)
	};

	std::vector<Object *> home;
	std::vector<ObjectID> leaving;
	std::set<ObjectID> handled;
	Int scuttled = 0, injuredHome = 0;
	// (what mends its injured: its structures with a repair round them, C&C4's deployed Crawlers)
	std::vector<Object *> menders;
	for( size_t i = 0; i < structures.size(); ++i )
		menders.push_back( structures[i] );
	for( size_t i = 0; i < producers.size(); ++i )
		if( std::find( menders.begin(), menders.end(), producers[i] ) == menders.end() )
			menders.push_back( producers[i] );
	std::map<ObjectID, std::vector<Object *> > toMend;
	auto goingHome = [&base]( Object *unit ) -> Bool
	{
		const AIUpdateInterface *ai = unit->getAIUpdateInterface();
		const Coord3D *goal = ai != nullptr ? ai->getGoalPosition() : nullptr;
		return ai != nullptr && !ai->isIdle() && !ai->isAttacking() && goal != nullptr && distanceSquared( base, goal ) <= HOME * HOME;
	};
	std::set<ObjectID> busy;
	for( std::map<ObjectID, NodeMission>::const_iterator it = m_nodeMissions.begin(); it != m_nodeMissions.end(); ++it )
		busy.insert( it->second.units.begin(), it->second.units.end() );
	for( std::map<ObjectID, RefillMission>::const_iterator it = m_refills.begin(); it != m_refills.end(); ++it )
		busy.insert( it->first );

	for( size_t i = 0; i < soldiers.size(); ++i )
	{
		Object *unit = soldiers[i];
		const UnitHealth h = unitHealth( unit, now );
		const Real dies = lookOver( unit, h.health );
		if( gathering.count( unit->getTeam() ) > 0 || busy.count( unit->getID() ) > 0 )
			continue;
		// (one already going is let go)
		if( beingDecommissioned( unit ) )
		{
			handled.insert( unit->getID() );
			continue;
		}
		const Bool afield = distanceSquared( base, unit->getPosition() ) > HOME * HOME;
		HealthSeen &seenNow = m_healthSeen[ unit->getID() ];
		// (the structure of its nearest it that mends it, looked for when it is worn down)
		Object *mender = nullptr;
		Real reach = 0.0f, nearest = 0.0f;
		const Bool squad = SquadUpdate::getSquadUpdate( unit ) != nullptr;
		if( h.share < INJURED || ( pullback && seenNow.injuredSince != 0 && h.share < MENDED ) || ( squad && h.share <= scuttleShare ) )
		{
			for( size_t m = 0; m < menders.size(); ++m )
			{
				const Real r = mendingReach( menders[m], unit );
				const Real d2 = r > 0.0f ? distanceSquared( *menders[m]->getPosition(), unit->getPosition() ) : 0.0f;
				if( r > 0.0f && ( mender == nullptr || d2 < nearest ) )
				{
					mender = menders[m];
					reach = r;
					nearest = d2;
				}
			}
		}
		// worn down in a fight, it would die within the range: decommissioned (not a squad its structures can refill:
		// brought back, it is worth more; Kane's Wrath's AI never decommissions)
		if( scuttles && h.fighting && h.share <= scuttleShare && dies >= dieLeast && dies <= dieMost && !( squad && mender != nullptr ) )
		{
			SquadUpdate *squad = SquadUpdate::getSquadUpdate( unit );
			std::vector<Object *> parts;
			if( squad != nullptr )
				squad->getSoldiers( parts );
			else
				parts.push_back( unit );
			for( size_t k = 0; k < parts.size(); ++k )
				leaving.push_back( parts[k]->getID() );
			handled.insert( unit->getID() );
			++scuttled;
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d decommissions its %s (health %.2f, it would die in %.0f s)", now,
					(Int)m_player->getPlayerIndex(), unit->getTemplate()->getName().str(), h.share, dies );
			continue;
		}
		// injured: back to a structure of its that mends it, kept from the fight till mended (one with nothing to mend it
		// fights on)
		if( !pullback || h.share >= MENDED )
		{
			seenNow.injuredSince = 0;
			continue;
		}
		if( seenNow.injuredSince == 0 && h.share >= INJURED )
			continue;
		if( mender == nullptr )
		{
			seenNow.injuredSince = 0;
			continue;
		}
		if( seenNow.injuredSince == 0 )
			seenNow.injuredSince = now;
		if( now - seenNow.injuredSince > MEND_MOST )
			continue;	// (not mended in time: it fights on, and is not called back again before it has been mended)
		injured.insert( unit->getID() );
		const AIUpdateInterface *ai = unit->getAIUpdateInterface();
		const Coord3D *goal = ai != nullptr ? ai->getGoalPosition() : nullptr;
		const Bool goingToIt = ai != nullptr && !ai->isIdle() && !ai->isAttacking() && goal != nullptr
			&& distanceSquared( *mender->getPosition(), goal ) <= reach * reach;
		if( nearest > reach * reach * 0.64f && !goingToIt && ( afield || ai == nullptr || ai->isIdle() ) )
		{
			toMend[ mender->getID() ].push_back( unit );
			handled.insert( unit->getID() );
			++injuredHome;
		}
	}

	// its Crawler, by the Crawler managers' rules, where it may call another
	if( crawlerScuttleShare > 0.0f && TiberiumStart::redeploys( m_player ) )
	{
		const std::vector<Object *> *lists[2] = { &producers, &deployers };
		for( Int l = 0; l < 2; ++l )
		{
			for( size_t i = 0; i < lists[l]->size(); ++i )
			{
				Object *crawler = (*lists[l])[i];
				if( !TiberiumStart::isCrawler( crawler ) || TiberiumStart::isBeingDecommissioned( crawler ) )
					continue;
				const UnitHealth h = unitHealth( crawler, now );
				const Real dies = lookOver( crawler, h.health );
				if( h.fighting && h.share <= crawlerScuttleShare && dies >= dieLeast && dies <= dieMost )
				{
					if( TiberiumTest::isActive() )
						TiberiumTest::log( "frame %u: AI player %d decommissions its Crawler %s (health %.2f, it would die in %.0f s)", now,
							(Int)m_player->getPlayerIndex(), crawler->getTemplate()->getName().str(), h.share, dies );
					TiberiumStart::decommission( m_player, crawler->getID() );
				}
			}
		}
	}

	// a fight afield it is losing: what it has there falls back home (one look a fight: those near a unit looked at take
	// its fight's)
	if( retreatBelow > 0.0f )
	{
		DpsCache cache;
		std::set<ObjectID> looked;
		for( size_t i = 0; i < soldiers.size(); ++i )
		{
			Object *unit = soldiers[i];
			if( handled.count( unit->getID() ) > 0 || looked.count( unit->getID() ) > 0 || gathering.count( unit->getTeam() ) > 0
					|| busy.count( unit->getID() ) > 0 || distanceSquared( base, unit->getPosition() ) <= HOME * HOME
					|| !unitHealth( unit, now ).fighting )
				continue;
			const Real power = fightPower( m_player, unit, cache );
			std::vector<Object *> there;
			for( size_t j = 0; j < soldiers.size(); ++j )
			{
				Object *other = soldiers[j];
				const Real d2 = distanceSquared( *unit->getPosition(), other->getPosition() );
				if( d2 <= FIGHT_REACH * FIGHT_REACH * 0.25f )
					looked.insert( other->getID() );
				if( power < retreatBelow && d2 <= FIGHT_REACH * FIGHT_REACH && handled.count( other->getID() ) == 0
						&& gathering.count( other->getTeam() ) == 0 && busy.count( other->getID() ) == 0
						&& distanceSquared( base, other->getPosition() ) > HOME * HOME && !goingHome( other ) )
					there.push_back( other );
			}
			if( there.empty() )
				continue;
			if( TiberiumTest::isActive() )
				TiberiumTest::log( "frame %u: AI player %d falls back from a fight at %.0f %.0f with %d units (its side's power %.2f of the enemy's)",
					now, (Int)m_player->getPlayerIndex(), unit->getPosition()->x, unit->getPosition()->y, (Int)there.size(), power );
			for( size_t j = 0; j < there.size(); ++j )
			{
				home.push_back( there[j] );
				handled.insert( there[j]->getID() );
			}
		}
	}

	if( !leaving.empty() )
		TiberiumStart::decommissionUnits( m_player, &leaving[0], (Int)leaving.size() );
	for( std::map<ObjectID, std::vector<Object *> >::const_iterator it = toMend.begin(); it != toMend.end(); ++it )
	{
		const Object *mender = TheGameLogic->findObjectByID( it->first );
		AIGroupPtr group = TheAI->createGroup();
		if( mender == nullptr || !group )
			continue;
		for( size_t i = 0; i < it->second.size(); ++i )
		{
			group->add( it->second[i] );
			m_idleSince.erase( it->second[i]->getID() );
		}
		Coord3D at = *mender->getPosition();
		at.z = TheTerrainLogic->getGroundHeight( at.x, at.y );
		group->groupMoveToPosition( &at, FALSE, CMD_FROM_AI );
		// Tiberium Project @feature (12.02) their speed boosts as they pull back (C&C4's SPEED_BOOST: a sprint, a trail of flame)
		for( size_t i = 0; i < it->second.size(); ++i )
			AIAbilityUseUpdate::fallBack( it->second[i] );
	}
	if( !home.empty() )
	{
		AIGroupPtr group = TheAI->createGroup();
		if( group )
		{
			for( size_t i = 0; i < home.size(); ++i )
			{
				group->add( home[i] );
				m_idleSince.erase( home[i]->getID() );
			}
			Coord3D at = base;
			at.z = TheTerrainLogic->getGroundHeight( at.x, at.y );
			group->groupMoveToPosition( &at, FALSE, CMD_FROM_AI );
			// Tiberium Project @feature (12.02) their speed boosts as they fall back
			for( size_t i = 0; i < home.size(); ++i )
				AIAbilityUseUpdate::fallBack( home[i] );
		}
	}
	if( TiberiumTest::isActive() && injuredHome > 0 )
		TiberiumTest::log( "frame %u: AI player %d sends %d injured units to be mended (%d kept from the fight)", now,
			(Int)m_player->getPlayerIndex(), injuredHome, (Int)injured.size() );
	(void)scuttled;

	for( std::map<ObjectID, HealthSeen>::iterator it = m_healthSeen.begin(); it != m_healthSeen.end(); )
	{
		if( seen.count( it->first ) == 0 )
			m_healthSeen.erase( it++ );
		else
			++it;
	}
}

//----------------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (12.16) the Crawler a skirmish AI calls next (its start's after a loss, or Kane's Wrath's
	Crawler power's): the class whose fighting units, those it can build now (its own command set's and its deployed
	form's), are worth most against its enemy's army, the best of each counting, picked by its difficulty as its factories
	pick their units (hard near the best, medium the better half; easy as before, at random). -1 where it cannot weigh
	them (no enemy army, every class alike): the caller's own pick then. C&C4's own AI keeps its personality's class; the
	port's changes it as it redeploys (custom) */
//----------------------------------------------------------------------------------------------------------
Int AISkirmishPlayer::chooseCrawler( Player *player, const std::vector<const ThingTemplate *> &crawlers )
{
	if( player == nullptr || !player->isSkirmishAIPlayer() || crawlers.size() < 2 || TheControlBar == nullptr
			|| TheThingFactory == nullptr )
		return -1;
	const GameDifficulty difficulty = player->getPlayerDifficulty();
	if( difficulty == DIFFICULTY_EASY )
		return -1;
	EnemyArmy army;
	weighEnemyArmy( player, player->getCurrentEnemy(), &army );
	if( army.worth <= 0.0f )
		return -1;
	static const NameKeyType replaceKey = NAMEKEY( "ReplaceSelfUpdate" );
	std::vector<Real> worth( crawlers.size(), -1.0f );
	std::vector<const ThingTemplate *> best( crawlers.size(), nullptr );
	for( size_t c = 0; c < crawlers.size(); ++c )
	{
		if( crawlers[c] == nullptr )
			continue;
		std::vector<const ThingTemplate *> forms( 1, crawlers[c] );
		const ModuleInfo &modules = crawlers[c]->getBehaviorModuleInfo();
		for( Int i = 0; i < modules.getCount(); ++i )
		{
			if( NAMEKEY( modules.getNthName( i ) ) != replaceKey )
				continue;
			const ReplaceSelfUpdateModuleData *d = (const ReplaceSelfUpdateModuleData *)modules.getNthData( i );
			const ThingTemplate *into = d != nullptr ? TheThingFactory->findTemplate( d->m_replacementName ) : nullptr;
			if( into != nullptr && std::find( forms.begin(), forms.end(), into ) == forms.end() )
				forms.push_back( into );
		}
		for( size_t f = 0; f < forms.size(); ++f )
		{
			const CommandSet *set = TheControlBar->findCommandSet( forms[f]->friend_getCommandSetString() );
			if( set == nullptr )
				continue;
			const CommandSet *pages[ ControlBar::MAX_COMMAND_SET_PAGES ];
			const Int pageCount = TheControlBar->getCommandSetPages( set, pages, ControlBar::MAX_COMMAND_SET_PAGES );
			for( Int b = 0; b < MAX_COMMANDS_PER_SET * pageCount; ++b )
			{
				const CommandButton *button = pages[ b / MAX_COMMANDS_PER_SET ]->getCommandButton( b % MAX_COMMANDS_PER_SET );
				if( button == nullptr || button->getCommandType() != GUI_COMMAND_UNIT_BUILD || button->getThingTemplate() == nullptr )
					continue;
				// (what it can build now: not one whose tier it has yet to buy)
				if( ( button->getOptions() & NEED_UPGRADE ) && button->getUpgradeTemplate() != nullptr
						&& !player->hasUpgradeComplete( button->getUpgradeTemplate() ) )
					continue;
				const ThingTemplate *unit = button->getThingTemplate();
				if( unit->isKindOf( KINDOF_DOZER ) || unit->isKindOf( KINDOF_HARVESTER ) || unit->isKindOf( KINDOF_STRUCTURE )
					|| ( !unit->canPossiblyHaveAnyWeapon() && !isSquadTemplate( unit ) ) )
					continue;
				const Real w = worthAgainst( unit, army, player );
				if( w > worth[c] )
				{
					worth[c] = w;
					best[c] = unit;
				}
			}
		}
	}
	Real lo = 0.0f, hi = 0.0f;
	Bool any = FALSE;
	for( size_t c = 0; c < crawlers.size(); ++c )
	{
		if( worth[c] < 0.0f )
			continue;
		lo = any ? min( lo, worth[c] ) : worth[c];
		hi = any ? max( hi, worth[c] ) : worth[c];
		any = TRUE;
	}
	if( !any || hi <= lo || hi - lo <= 0.001f * hi )
		return -1;
	Real target;
	if( difficulty == DIFFICULTY_HARD )
	{
		// (four even draws summed: near enough a normal spread, its deviation made 0.25)
		Real sum = 0.0f;
		for( Int d = 0; d < 4; ++d )
			sum += GameLogicRandomValueReal( 0.0f, 1.0f );
		target = 1.0f - WWMath::Fabs( ( sum - 2.0f ) * 0.433f );
	}
	else
		target = GameLogicRandomValueReal( 0.5f, 1.0f );
	Int choice = -1;
	Real gap = 2.0f;
	for( size_t c = 0; c < crawlers.size(); ++c )
	{
		if( worth[c] < 0.0f )
			continue;
		const Real g = WWMath::Fabs( ( worth[c] - lo ) / ( hi - lo ) - target );
		if( g < gap )
		{
			gap = g;
			choice = (Int)c;
		}
	}
	if( TiberiumTest::isActive() && choice >= 0 )
		TiberiumTest::log( "frame %u: AI player %d calls %s (of %d classes, its best unit %s, its worth against the enemy %.2f between the worst and the best)",
			TheGameLogic->getFrame(), (Int)player->getPlayerIndex(), crawlers[choice]->getName().str(), (Int)crawlers.size(),
			best[choice] != nullptr ? best[choice]->getName().str() : "none", ( worth[choice] - lo ) / ( hi - lo ) );
	return choice;
}
