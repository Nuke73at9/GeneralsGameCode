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

// FILE: FireWeaponAbilityUpdate.cpp //////////////////////////////////////////////////////////////
// Tiberium Project @feature SAGE 2's weapon-firing unit abilities (see FireWeaponAbilityUpdate.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/FireWeaponAbilityUpdate.h"

#include "Common/BezierSegment.h"
#include "Common/GameAudio.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/Drawable.h"
#include "Common/Xfer.h"
#include "GameClient/FXList.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/ContainModule.h"	// Tiberium Project
#include "GameLogic/Module/SquadUpdate.h"	// Tiberium Project (12.02)
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"	// Tiberium Project

// Tiberium Project: how often an idle approach ability looks at the unit's attack (ApproachVictimKindOf)
static const UnsignedInt APPROACH_LOOK_FRAMES = LOGICFRAMES_PER_SECOND / 3;

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature a beam's unit lets go of what its turrets took aim at by themselves (an idle unit's
// attack of opportunity), so its own weapon is quiet while the beam is charged and fired
//-------------------------------------------------------------------------------------------------
static void clearTurretTargets( Object *obj )
{
	AIUpdateInterface *ai = obj->getAI();
	if( ai == nullptr )
		return;
	for( Int t = 0; t < MAX_TURRETS; ++t )
		ai->setTurretTargetObject( (WhichTurretType)t, nullptr );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @bugfix an ability's shot at its target object, wherever the target stands: the ability has
// brought the unit within its StartAbilityRange already (SAGE measures that from the unit's edge, a weapon's range
// check from its centre), and the Avatar's take-over shots, short-ranged, were not fired at all
//-------------------------------------------------------------------------------------------------
static void fireAbilityShot( const WeaponTemplate *weapon, const Object *source, Object *target )
{
	Weapon *w = TheWeaponStore->allocateNewWeapon( weapon, PRIMARY_WEAPON );
	w->loadAmmoNow( source );
	w->forceFireWeapon( source, target );
	deleteInstance( w );
}

//-------------------------------------------------------------------------------------------------
// Shot = Weapon:<name> Delay:<ms> OffsetX:<ahead> OffsetY:<left>
//-------------------------------------------------------------------------------------------------
static FireWeaponAbilityShot readShot( INI *ini )
{
	FireWeaponAbilityShot shot;
	shot.m_weaponName = INI::getNextSubToken( "Weapon" );
	const Real delayMs = INI::scanReal( INI::getNextSubToken( "Delay" ) );
	shot.m_delay = (UnsignedInt)WWMath::Ceil( ConvertDurationFromMsecsToFrames( delayMs ) );
	shot.m_offsetX = INI::scanReal( INI::getNextSubToken( "OffsetX" ) );
	shot.m_offsetY = INI::scanReal( INI::getNextSubToken( "OffsetY" ) );
	// Tiberium Project @feature FX:<FXList>, Target:<kinds> (optional)
	for( const char *more = ini->getNextTokenOrNull( ini->getSepsColon() ); more != nullptr;
			more = ini->getNextTokenOrNull( ini->getSepsColon() ) )
	{
		const char *value = ini->getNextToken( ini->getSepsColon() );
		if( stricmp( more, "FX" ) == 0 )
			shot.m_fxName = value;
		else if( stricmp( more, "Target" ) == 0 )
		{
			// (KindOf names joined by commas, or GARRISONABLE)
			AsciiString kinds( value ), kind;
			while( kinds.nextToken( &kind, "," ) )
			{
				if( kind.compareNoCase( "GARRISONABLE" ) == 0 )
				{
					shot.m_targetGarrisonable = TRUE;
					continue;
				}
				const Int bit = KindOfMaskType::getSingleBitFromName( kind.str() );
				if( bit < 0 )
				{
					DEBUG_CRASH(( "FireWeaponAbilityUpdate: unknown Target kind %s", kind.str() ));
					throw INI_INVALID_DATA;
				}
				shot.m_targetKindOf.set( bit );
			}
		}
		else
		{
			DEBUG_CRASH(( "FireWeaponAbilityUpdate: unknown shot field %s", more ));
			throw INI_INVALID_DATA;
		}
	}
	return shot;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature a shot's target: any (no Target:), else an object of its kinds or an empty building that
// can be garrisoned
//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityShot::takesTarget( const Object *target ) const
{
	if( !hasTargetFilter() )
		return TRUE;
	if( target == nullptr )
		return FALSE;
	if( m_targetKindOf.any() && target->isAnyKindOf( m_targetKindOf ) )
		return TRUE;
	if( m_targetGarrisonable )
	{
		const ContainModuleInterface *contain = target->getContain();
		if( contain != nullptr && contain->isGarrisonable() && contain->getContainCount() == 0 )
			return TRUE;
	}
	return FALSE;
}

void FireWeaponAbilityUpdateModuleData::parseShot( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	( (FireWeaponAbilityUpdateModuleData *)instance )->m_shots.push_back( readShot( ini ) );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature ObjectShot: as Shot, fired when the power is aimed at an object
//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdateModuleData::parseObjectShot( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	( (FireWeaponAbilityUpdateModuleData *)instance )->m_objectShots.push_back( readShot( ini ) );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the shots for what it is aimed at (ObjectShot at an object), and their reach
//-------------------------------------------------------------------------------------------------
const std::vector<FireWeaponAbilityShot>& FireWeaponAbilityUpdate::currentShots() const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	return m_targetID != INVALID_ID && !data->m_objectShots.empty() ? data->m_objectShots : data->m_shots;
}

Real FireWeaponAbilityUpdate::currentStartRange() const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	if( m_targetID != INVALID_ID && !data->m_objectShots.empty() && data->m_objectStartAbilityRange > 0.0f )
		return data->m_objectStartAbilityRange;
	return data->m_startAbilityRange;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature TargetUpgrade = <object> <upgrade>
//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdateModuleData::parseTargetUpgrade( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	FireWeaponAbilityUpdateModuleData *self = (FireWeaponAbilityUpdateModuleData *)instance;
	FireWeaponAbilityTargetUpgrade entry;
	entry.m_thingName = ini->getNextToken();
	entry.m_upgradeName = ini->getNextToken();
	self->m_targetUpgrades.push_back( entry );
}

//-------------------------------------------------------------------------------------------------
FireWeaponAbilityUpdate::FireWeaponAbilityUpdate( Thing *thing, const ModuleData* moduleData ) : SpecialPowerUpdateModule( thing, moduleData )
{
	m_stage = STAGE_IDLE;
	m_stageStartFrame = 0;
	m_targetID = INVALID_ID;
	m_targetPos.zero();
	m_hasTarget = FALSE;
	m_nextShot = 0;
	m_moveIssued = FALSE;
	for( Int i = 0; i < 4; ++i )
		m_leapPoints[i].zero();
	m_leapSegments = 0;
	m_leapSegment = 0;
	m_leapLook = 0;
	m_leapNoAttack = FALSE;
	m_resumeVictimID = INVALID_ID;	// Tiberium Project
	m_triggerPending = FALSE;		// Tiberium Project (07.37)
	// (Tiberium Project: with ApproachVictimKindOf it looks now and then whether the unit's attack wants it)
	setWakeFrame( getObject(), getFireWeaponAbilityUpdateModuleData()->m_approachKindOf.any() ? UPDATE_SLEEP( APPROACH_LOOK_FRAMES ) : UPDATE_SLEEP_FOREVER );
}

//-------------------------------------------------------------------------------------------------
FireWeaponAbilityUpdate::~FireWeaponAbilityUpdate()
{
}

//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::initiateIntentToDoSpecialPower( const SpecialPowerTemplate *specialPowerTemplate, const Object *targetObj, const Coord3D *targetPos, const Waypoint *way, UnsignedInt commandOptions )
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	// (a leap needs no shots, nor a beam: Tiberium Project)
	if( specialPowerTemplate != data->m_specialPowerTemplate
		|| ( data->m_shots.empty() && data->m_objectShots.empty() && data->m_leapSpeed <= 0.0f && data->m_beamWeaponName.isEmpty() && data->m_teleportHeight <= 0.0f ) )
		return FALSE;
	Object *me = getObject();
	// (nor while it climbs out or is gone: Tiberium Project)
	if( me->isDisabled() || me->isEffectivelyDead() || m_stage == STAGE_LEAP || m_stage == STAGE_TELEPORT || isTeleportClimb() )
		return FALSE;
	// Tiberium Project @feature not an object it cannot take over
	if( refusesSpecialPower( specialPowerTemplate, targetObj, targetPos ) )
		return FALSE;
	// Tiberium Project @bugfix ordered again before the last use was over (still packing): that one ends first, its
	// looks and hold with it (the Avatar kept its SPECIAL_WEAPON_ONE through its next take-over); an attack its approach
	// had taken over does not go on (ApproachVictimKindOf: tryApproach sets it anew)
	m_resumeVictimID = INVALID_ID;
	if( m_stage != STAGE_IDLE )
		finish();

	m_targetID = targetObj != nullptr ? targetObj->getID() : INVALID_ID;
	m_hasTarget = targetObj != nullptr || targetPos != nullptr;
	if( targetObj != nullptr )
		m_targetPos = *targetObj->getPosition();
	else if( targetPos != nullptr )
		m_targetPos = *targetPos;
	else
		m_targetPos = *me->getPosition();
	// Tiberium Project @feature a teleport goes no farther than TeleportMaxDistance (towards the spot)
	if( data->m_teleportHeight > 0.0f && data->m_teleportMaxDistance > 0.0f && targetObj == nullptr )
	{
		const Coord3D *at = me->getPosition();
		const Real dx = m_targetPos.x - at->x, dy = m_targetPos.y - at->y;
		const Real dist = WWMath::Sqrt( dx * dx + dy * dy );
		if( dist > data->m_teleportMaxDistance )
		{
			const Real f = data->m_teleportMaxDistance / dist;
			m_targetPos.x = at->x + dx * f;
			m_targetPos.y = at->y + dy * f;
		}
	}
	m_nextShot = 0;
	m_moveIssued = FALSE;
	m_leapSegments = 0;
	m_leapSegment = 0;
	// Tiberium Project @feature (07.37) a power marked to start with its ability (UpdateModuleStartsAttack) recharges from the
	// ability's start, as SAGE's do: ready while the unit goes to its target, and nothing spent by a use given up on the way
	SpecialPowerModuleInterface *power = me->getSpecialPowerModule( data->m_specialPowerTemplate );
	m_triggerPending = power != nullptr && power->updateModuleStartsAttack();
	// Tiberium Project @feature a beam holds the unit to it from the order on (no other target of its own while it
	// goes, unpacks and fires)
	if( !data->m_beamWeaponName.isEmpty() )
	{
		me->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_IS_USING_ABILITY ) );
		clearTurretTargets( me );
	}
	// Tiberium Project @feature an aircraft on its pad (Kane's Wrath's Firehawk keeps one: a VTOL that lands there to rearm)
	// takes off first, its teleport climbing from the air
	AIUpdateInterface *ai = me->getAI();
	if( data->m_teleportHeight > 0.0f && me->isKindOf( KINDOF_AIRCRAFT ) && !me->isAirborneTarget() && ai != nullptr )
	{
		Coord3D here = *me->getPosition();
		ai->aiMoveToPosition( &here, CMD_FROM_AI );
		enterStage( STAGE_TAKEOFF );
		return TRUE;
	}
	enterStage( currentStartRange() > 0.0f && m_hasTarget ? STAGE_APPROACH : STAGE_UNPACK );
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::targetPosition( Coord3D *pos ) const
{
	if( m_targetID != INVALID_ID )
	{
		const Object *target = TheGameLogic->findObjectByID( m_targetID );
		if( target == nullptr || target->isEffectivelyDead() )
			return FALSE;
		*pos = *target->getPosition();
		return TRUE;
	}
	*pos = m_hasTarget ? m_targetPos : *getObject()->getPosition();
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::enterStage( Stage stage )
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	Object *me = getObject();
	m_stage = stage;
	m_stageStartFrame = TheGameLogic->getFrame();
	me->clearModelConditionFlags( MAKE_MODELCONDITION_MASK2( MODELCONDITION_UNPACKING, MODELCONDITION_PACKING ) );
	AIUpdateInterface *ai = me->getAI();
	// Tiberium Project @feature (07.37) the ability begins (past its approach, an aircraft's take-off and its unpacking, where
	// Zero Hour's SpecialAbilityUpdate starts its power as its preparation does): its power's recharge starts here where the
	// power waits for it
	if( m_triggerPending && stage != STAGE_IDLE && stage != STAGE_APPROACH && stage != STAGE_TAKEOFF && stage != STAGE_UNPACK )
	{
		m_triggerPending = FALSE;
		SpecialPowerModuleInterface *power = me->getSpecialPowerModule( data->m_specialPowerTemplate );
		if( power != nullptr )
			power->markSpecialPowerTriggered( m_hasTarget ? &m_targetPos : nullptr );
	}
	switch( stage )
	{
		case STAGE_UNPACK:
		{
			// stand still and face the target (Tiberium Project: a beam's unit stops where it is ordered to fire it,
			// as Kane's Wrath's Beam Cannon does)
			if( ai != nullptr && ( currentStartRange() > 0.0f || !data->m_beamWeaponName.isEmpty() || data->m_teleportHeight > 0.0f ) )
				ai->aiIdle( CMD_FROM_AI );
			// Tiberium Project @feature a teleport: held as it climbs out (no physics, no orders, no shots), from here
			// (m_leapPoints[0]) to TeleportHeight above the ground (m_leapPoints[1]; no lower than it is)
			if( data->m_teleportHeight > 0.0f )
			{
				m_leapPoints[0] = *me->getPosition();
				m_leapPoints[1] = m_leapPoints[0];
				m_leapPoints[1].z = max( m_leapPoints[0].z, TheTerrainLogic->getGroundHeight( m_leapPoints[0].x, m_leapPoints[0].y ) + data->m_teleportHeight );
				me->setDisabled( DISABLED_HELD );
				m_leapNoAttack = !me->testStatus( OBJECT_STATUS_NO_ATTACK );
				if( m_leapNoAttack )
					me->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_NO_ATTACK ) );
			}
			if( !data->m_beamWeaponName.isEmpty() )
				clearTurretTargets( me );
			Coord3D pos;
			if( data->m_faceTarget && m_hasTarget && targetPosition( &pos ) )
			{
				// Tiberium Project @feature a reflected beam is aimed at its reflector
				if( !data->m_reflectorNames.empty() )
				{
					const Object *reflector = findReflector( m_targetID != INVALID_ID ? TheGameLogic->findObjectByID( m_targetID ) : nullptr );
					if( reflector != nullptr )
						pos = *reflector->getPosition();
				}
				const Coord3D *at = me->getPosition();
				if( pos.x != at->x || pos.y != at->y )
					me->setOrientation( WWMath::Atan2Origin( pos.y - at->y, pos.x - at->x ) );
			}
			if( data->m_unpackTime > 0 )
				me->setModelConditionState( MODELCONDITION_UNPACKING );
			playSound( data->m_unpackSound );	// Tiberium Project
			// Tiberium Project @feature its looks while it is at work (SAGE's ActiveModelCondition)
			if( data->m_activeConditions.any() )
				me->setModelConditionFlags( data->m_activeConditions );
			// Tiberium Project @feature SAGE's special weapon state, until the ability is over
			if( data->m_whichSpecialWeapon >= 1 && data->m_whichSpecialWeapon <= 3 )
				me->setModelConditionState( (ModelConditionFlagType)( MODELCONDITION_SPECIAL_WEAPON_ONE + data->m_whichSpecialWeapon - 1 ) );
			// Tiberium Project @feature the object taken over is held still until it is done (Kane's Wrath paralyses it)
			if( !data->m_targetUpgrades.empty() && m_targetID != INVALID_ID )
			{
				Object *target = TheGameLogic->findObjectByID( m_targetID );
				UnsignedInt last = 0;
				for( size_t i = 0; i < currentShots().size(); ++i )
					last = max( last, currentShots()[i].m_delay );
				if( target != nullptr && !target->isEffectivelyDead() )
					target->setDisabledUntil( DISABLED_HELD, TheGameLogic->getFrame() + data->m_unpackTime + data->m_preparationTime + last + LOGICFRAMES_PER_SECOND );
			}
			break;
		}
		case STAGE_FIRE:
			// Tiberium Project: as it fires, or takes off (not again as it fires on landing)
			if( m_leapSegments == 0 )
				playSound( data->m_triggerSound );
			// Tiberium Project @feature its modifier on itself as it fires (SelfModifier: the Flame Tank's Trail of Flame)
			if( m_leapSegments == 0 && data->m_selfModifier != NAMEKEY_INVALID && TheAttributeModifierStore != nullptr )
			{
				const AttributeModifierTemplate *self = TheAttributeModifierStore->find( data->m_selfModifier );
				if( self != nullptr )
					me->applyAttributeModifier( self, me->getID() );
			}
			// Tiberium Project @feature the object taken over: its upgrade the unit's (its shots destroy it)
			if( !data->m_targetUpgrades.empty() && m_leapSegments == 0 )
			{
				const Object *target = m_targetID != INVALID_ID ? TheGameLogic->findObjectByID( m_targetID ) : nullptr;
				const FireWeaponAbilityTargetUpgrade *entry = target != nullptr && !target->isEffectivelyDead() ? targetUpgradeFor( target ) : nullptr;
				const UpgradeTemplate *up = entry != nullptr ? TheUpgradeCenter->findUpgrade( entry->m_upgradeName ) : nullptr;
				if( up != nullptr && !me->hasUpgrade( up ) )
					me->giveUpgrade( up );
			}
			break;
		case STAGE_PACK:
			if( data->m_packTime > 0 )
				me->setModelConditionState( MODELCONDITION_PACKING );
			break;
		case STAGE_TELEPORT:
			// Tiberium Project @feature up there: gone (its climb's last step first)
			me->setPosition( &m_leapPoints[1] );
			setGone( TRUE );
			break;
		default:
			break;
	}
	setWakeFrame( me, UPDATE_SLEEP_NONE );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature a teleport's climb (its unpacking, the unit held)
Bool FireWeaponAbilityUpdate::isTeleportClimb() const
{
	return m_stage == STAGE_UNPACK && getFireWeaponAbilityUpdateModuleData()->m_teleportHeight > 0.0f;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature gone while it teleports: not drawn (nor on the radar), and no target for anyone (as
// Zero Hour hides a hijacker in the vehicle he took)
void FireWeaponAbilityUpdate::setGone( Bool gone )
{
	Object *me = getObject();
	if( gone )
		me->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_MASKED ) );
	else
		me->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_MASKED ) );
	if( me->getDrawable() != nullptr )
		me->getDrawable()->setDrawableHidden( gone );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature back: over the target spot as high as it went, facing the way it went, not held
void FireWeaponAbilityUpdate::endTeleport()
{
	Object *me = getObject();
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	Coord3D dest;
	if( !targetPosition( &dest ) )
		dest = m_targetPos;		// (the object it went for is gone: where it was)
	const Real dx = dest.x - m_leapPoints[0].x;
	const Real dy = dest.y - m_leapPoints[0].y;
	dest.z = TheTerrainLogic->getGroundHeight( dest.x, dest.y ) + data->m_teleportHeight;
	me->setPosition( &dest );
	if( dx != 0.0f || dy != 0.0f )
		me->setOrientation( WWMath::Atan2Origin( dy, dx ) );
	setGone( FALSE );
	me->clearDisabled( DISABLED_HELD );
	if( m_leapNoAttack )
		me->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_NO_ATTACK ) );
	m_leapNoAttack = FALSE;
	PhysicsBehavior *physics = me->getPhysics();
	if( physics != nullptr )
		physics->resetDynamicPhysics();
}

//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::finish()
{
	Object *me = getObject();
	if( m_stage == STAGE_LEAP )
	{
		// stopped in the air (it died there): down on the ground, as it was
		Coord3D pos = *me->getPosition();
		pos.z = TheTerrainLogic->getGroundHeight( pos.x, pos.y );
		me->setPosition( &pos );
		endLeap();
	}
	// Tiberium Project @feature a teleport stopped part way (it died climbing out, or up there): seen, and let go
	if( m_stage == STAGE_TELEPORT || isTeleportClimb() )
	{
		setGone( FALSE );
		me->clearDisabled( DISABLED_HELD );
		if( m_leapNoAttack )
			me->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_NO_ATTACK ) );
		m_leapNoAttack = FALSE;
	}
	me->clearModelConditionFlags( MAKE_MODELCONDITION_MASK2( MODELCONDITION_UNPACKING, MODELCONDITION_PACKING ) );
	// Tiberium Project: the special weapon's state ends with the ability (and a beam's hold on the unit)
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	if( !data->m_beamWeaponName.isEmpty() )
		me->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_IS_USING_ABILITY ) );
	if( data->m_whichSpecialWeapon >= 1 && data->m_whichSpecialWeapon <= 3 )
		me->clearModelConditionState( (ModelConditionFlagType)( MODELCONDITION_SPECIAL_WEAPON_ONE + data->m_whichSpecialWeapon - 1 ) );
	if( data->m_activeConditions.any() )
		me->clearModelConditionFlags( data->m_activeConditions );
	// Tiberium Project @feature ApproachVictimKindOf: done (down from its leap, or its shots fired), the attack its approach
	// took over goes on while its target stands; not when it was stopped short, nor died
	const Bool done = m_stage == STAGE_FIRE || m_stage == STAGE_PACK;
	m_triggerPending = FALSE;	// Tiberium Project (07.37) given up before it began: its power stays ready
	m_stage = STAGE_IDLE;
	m_targetID = INVALID_ID;
	if( m_resumeVictimID != INVALID_ID )
	{
		Object *victim = done ? TheGameLogic->findObjectByID( m_resumeVictimID ) : nullptr;
		m_resumeVictimID = INVALID_ID;
		AIUpdateInterface *ai = me->getAI();
		if( victim != nullptr && !victim->isEffectivelyDead() && ai != nullptr && !me->isEffectivelyDead() )
			ai->aiAttackObject( victim, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI );
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature ApproachVictimKindOf: the unit attacking an object of those kinds (an enemy) beyond its weapon's
// reach and within StartAbilityRange, the power is used at it by itself when it is ready (its upgrade, its recharge), and
// the attack goes on after it (finish). C&C4's Zone Raider with its Assault Jump leaps to the building it attacks, and
// sets its satchel charge there (its weapon handed the attack to both abilities: SpecialPowerNugget)
//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::tryApproach()
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	Object *me = getObject();
	AIUpdateInterface *ai = me->getAI();
	if( ai == nullptr || data->m_specialPowerTemplate == nullptr || me->isEffectivelyDead() || me->isDisabled() )
		return;
	Object *victim = ai->getCurrentVictim();
	if( victim == nullptr || victim->isEffectivelyDead() || !victim->isAnyKindOf( data->m_approachKindOf )
		|| me->getRelationship( victim ) != ENEMIES )
		return;
	const Real reach = data->m_objectStartAbilityRange > 0.0f ? data->m_objectStartAbilityRange : data->m_startAbilityRange;
	const Real distSqr = ThePartitionManager->getDistanceSquared( me, victim, FROM_BOUNDINGSPHERE_2D );
	if( reach <= 0.0f || distSqr > reach * reach || distSqr < data->m_approachMinRange * data->m_approachMinRange )
		return;
	// (within its weapon's reach: the attack as it is)
	const Weapon *weapon = me->getCurrentWeapon();
	if( weapon != nullptr && weapon->isWithinAttackRange( me, victim ) )
		return;
	SpecialPowerModuleInterface *power = me->getSpecialPowerModule( data->m_specialPowerTemplate );
	if( power == nullptr || !power->isReady() )
		return;
	power->doSpecialPowerAtObject( victim, 0 );
	if( m_stage != STAGE_IDLE )
		m_resumeVictimID = victim->getID();
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature
void FireWeaponAbilityUpdate::playSound( const AudioEventRTS &sound ) const
{
	if( sound.getEventName().isEmpty() )
		return;
	AudioEventRTS play = sound;
	play.setObjectID( getObject()->getID() );
	TheAudio->addAudioEvent( &play );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the leap: an arc from the unit to the target spot (as a DumbProjectileBehavior's,
// its inner points above the highest ground on the way), and up it goes, held (no physics, no orders, no
// shots) until it is down again
void FireWeaponAbilityUpdate::startLeap()
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	Object *me = getObject();
	Coord3D dest;
	if( !targetPosition( &dest ) )
		dest = m_targetPos;		// (the target died: where it was)
	// Tiberium Project @feature at a structure, beside it on the unit's side, not on top of it (SAGE's
	// OffsetTargetLocationFromObject: C&C4's Zone Raider lands at the building it leaps to)
	const Object *targetObj = m_targetID != INVALID_ID ? TheGameLogic->findObjectByID( m_targetID ) : nullptr;
	if( targetObj != nullptr && targetObj->isKindOf( KINDOF_STRUCTURE ) )
	{
		const Real dx = me->getPosition()->x - dest.x;
		const Real dy = me->getPosition()->y - dest.y;
		const Real len = WWMath::Sqrt( dx * dx + dy * dy );
		const Real off = targetObj->getGeometryInfo().getBoundingCircleRadius() + me->getGeometryInfo().getBoundingCircleRadius();
		if( len > off )
		{
			dest.x += dx / len * off;
			dest.y += dy / len * off;
		}
	}
	AIUpdateInterface *ai = me->getAI();
	if( ai != nullptr )
	{
		ai->aiIdle( CMD_FROM_AI );
		// where it can stand, clear of the others
		TheAI->pathfinder()->adjustDestination( me, ai->getLocomotorSet(), &dest );
	}
	dest.z = TheTerrainLogic->getGroundHeight( dest.x, dest.y );

	m_leapPoints[0] = *me->getPosition();
	m_leapPoints[3] = dest;
	Real highest = max( m_leapPoints[0].z, dest.z );
	Real terrain;
	if( ThePartitionManager->estimateTerrainExtremesAlongLine( m_leapPoints[0], m_leapPoints[3], nullptr, &terrain, nullptr, nullptr ) )
		highest = max( highest, terrain );
	const Real dx = dest.x - m_leapPoints[0].x;
	const Real dy = dest.y - m_leapPoints[0].y;
	m_leapPoints[1].x = m_leapPoints[0].x + dx * data->m_leapFirstIndent;
	m_leapPoints[1].y = m_leapPoints[0].y + dy * data->m_leapFirstIndent;
	m_leapPoints[1].z = highest + data->m_leapFirstHeight;
	m_leapPoints[2].x = m_leapPoints[0].x + dx * data->m_leapSecondIndent;
	m_leapPoints[2].y = m_leapPoints[0].y + dy * data->m_leapSecondIndent;
	m_leapPoints[2].z = highest + data->m_leapSecondHeight;
	BezierSegment arc( m_leapPoints );
	m_leapSegments = max( 1, (Int)WWMath::Ceil( WWMath::Div_FixNaN( arc.getApproximateLength(), data->m_leapSpeed, 1.0f ) ) );
	m_leapSegment = 0;
	if( dx != 0.0f || dy != 0.0f )
		me->setOrientation( WWMath::Atan2Origin( dy, dx ) );

	me->setDisabled( DISABLED_HELD );
	m_leapNoAttack = !me->testStatus( OBJECT_STATUS_NO_ATTACK );
	if( m_leapNoAttack )
		me->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_NO_ATTACK ) );
	m_stage = STAGE_LEAP;
	m_stageStartFrame = TheGameLogic->getFrame();
	setLeapLook( data->m_leapPackInFlight && data->m_packTime > 0 ? 3 : 1 );
	setWakeFrame( me, UPDATE_SLEEP_NONE );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature down on the ground: not held, nor still in the air
void FireWeaponAbilityUpdate::endLeap()
{
	Object *me = getObject();
	setLeapLook( 0 );
	me->clearDisabled( DISABLED_HELD );
	if( m_leapNoAttack )
		me->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_NO_ATTACK ) );
	m_leapNoAttack = FALSE;
	PhysicsBehavior *physics = me->getPhysics();
	if( physics != nullptr )
		physics->resetDynamicPhysics();
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the leap's looks: 0 none, 1 in the air, 2 in the air and about to land, 3 packing
// as it takes off (LeapPackInFlight)
ModelConditionFlags FireWeaponAbilityUpdate::leapLook( Int look ) const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	ModelConditionFlags flags;
	if( look == 1 || look == 2 )
		flags.set( data->m_leapFlightConditions );
	if( look == 2 )
		flags.set( data->m_leapLandingConditions );
	if( look == 3 )
		flags.set( MODELCONDITION_PACKING );
	return flags;
}

//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::setLeapLook( Int look )
{
	if( look == m_leapLook )
		return;
	const ModelConditionFlags clr = leapLook( m_leapLook );
	const ModelConditionFlags set = leapLook( look );
	m_leapLook = look;
	if( clr.any() || set.any() )
		getObject()->clearAndSetModelConditionFlags( clr, set );
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime FireWeaponAbilityUpdate::update()
{
	// Tiberium Project @feature ApproachVictimKindOf: idle, it looks now and then whether the unit's attack wants it
	const Bool approach = getFireWeaponAbilityUpdateModuleData()->m_approachKindOf.any();
	if( approach && m_stage == STAGE_IDLE )
		tryApproach();
	const UpdateSleepTime sleep = updateStages();
	if( approach && m_stage == STAGE_IDLE && sleep == UPDATE_SLEEP_FOREVER )
		return UPDATE_SLEEP( APPROACH_LOOK_FRAMES );
	return sleep;
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime FireWeaponAbilityUpdate::updateStages()
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	Object *me = getObject();
	if( m_stage == STAGE_IDLE )
		return UPDATE_SLEEP_FOREVER;
	if( me->isEffectivelyDead() )
	{
		finish();
		return UPDATE_SLEEP_FOREVER;
	}
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt since = now - m_stageStartFrame;
	Coord3D pos;
	switch( m_stage )
	{
		case STAGE_APPROACH:
		{
			if( !targetPosition( &pos ) )
			{
				finish();
				return UPDATE_SLEEP_FOREVER;
			}
			// Tiberium Project @tweak to an object, the reach is from the unit's edge to the object's (as Zero Hour's
			// own SpecialAbilityUpdate measures it, and SAGE's StartAbilityRange is meant): the Avatar, taking over a
			// vehicle 15 away, came up against it and stopped short of its centre
			Object *targetObj = m_targetID != INVALID_ID ? TheGameLogic->findObjectByID( m_targetID ) : nullptr;
			const Coord3D *at = me->getPosition();
			const Real dx = pos.x - at->x, dy = pos.y - at->y;
			const Real distSqr = targetObj != nullptr ? ThePartitionManager->getDistanceSquared( me, targetObj, FROM_BOUNDINGSPHERE_2D ) : dx * dx + dy * dy;
			if( distSqr <= currentStartRange() * currentStartRange() )
			{
				enterStage( STAGE_UNPACK );
				return UPDATE_SLEEP_NONE;
			}
			AIUpdateInterface *ai = me->getAI();
			if( ai == nullptr )
			{
				finish();
				return UPDATE_SLEEP_FOREVER;
			}
			if( !m_moveIssued )
			{
				// (to an object: after it, to beside it, not to the spot it stands on; Tiberium Project @tweak its footprint no
				// bar on the way, as Zero Hour's own SpecialAbilityUpdate goes up to a building's walls)
				if( targetObj != nullptr )
				{
					ai->ignoreObstacle( targetObj );
					ai->aiMoveToObject( targetObj, CMD_FROM_AI );
				}
				else
					ai->aiMoveToPosition( &pos, CMD_FROM_AI );
				m_moveIssued = TRUE;
			}
			else if( since > LOGICFRAMES_PER_SECOND && ai->isIdle() )
			{
				// Tiberium Project @tweak kept off a building by what stands around it (another building, a wall, a cliff),
				// within two pathfinding cells of reach: from there, rather than given up (the Saboteur at a house built up
				// against a Command Center)
				const Real nearEnough = currentStartRange() + 2.0f * PATHFIND_CELL_SIZE_F;
				if( targetObj != nullptr && targetObj->isKindOf( KINDOF_IMMOBILE ) && distSqr <= nearEnough * nearEnough )
				{
					enterStage( STAGE_UNPACK );
					return UPDATE_SLEEP_NONE;
				}
				// stopped short (told to go elsewhere, or no way there): the ability is off
				finish();
				return UPDATE_SLEEP_FOREVER;
			}
			return UPDATE_SLEEP( 3 );
		}
		case STAGE_TAKEOFF:
			// Tiberium Project @feature off its pad: in the air, the ability goes on as it would have (not off it within
			// ten seconds: it is given up)
			if( me->isAirborneTarget() )
			{
				enterStage( currentStartRange() > 0.0f && m_hasTarget ? STAGE_APPROACH : STAGE_UNPACK );
				return UPDATE_SLEEP_NONE;
			}
			if( since > 10 * LOGICFRAMES_PER_SECOND )
			{
				finish();
				return UPDATE_SLEEP_FOREVER;
			}
			return UPDATE_SLEEP( 3 );
		case STAGE_UNPACK:
			// Tiberium Project @feature a teleport climbs to TeleportHeight above the ground as it unpacks (no lower
			// than it was), then is gone
			if( data->m_teleportHeight > 0.0f )
			{
				if( since >= data->m_unpackTime )
				{
					enterStage( STAGE_TELEPORT );
					return UPDATE_SLEEP_NONE;
				}
				Coord3D at = m_leapPoints[0];
				at.z += ( m_leapPoints[1].z - m_leapPoints[0].z ) * (Real)( since + 1 ) / (Real)data->m_unpackTime;
				me->setPosition( &at );
				return UPDATE_SLEEP_NONE;
			}
			if( since >= data->m_unpackTime )
				enterStage( data->m_preparationTime > 0 ? STAGE_PREPARE : STAGE_FIRE );
			return UPDATE_SLEEP_NONE;
		case STAGE_PREPARE:
			if( since >= data->m_preparationTime )
				enterStage( STAGE_FIRE );
			return UPDATE_SLEEP_NONE;
		case STAGE_FIRE:
		{
			// Tiberium Project: a leap first (its shots, if it has any, as it lands)
			if( data->m_leapSpeed > 0.0f && m_leapSegments == 0 )
			{
				startLeap();
				return UPDATE_SLEEP_NONE;
			}
			// Tiberium Project @feature a beam: its weapon again and again while it lasts
			if( !data->m_beamWeaponName.isEmpty() )
			{
				AIUpdateInterface *ai = me->getAI();
				if( ai != nullptr && !ai->isIdle() )
				{
					finish();	// (told to do something else)
					return UPDATE_SLEEP_FOREVER;
				}
				Object *target = m_targetID != INVALID_ID ? TheGameLogic->findObjectByID( m_targetID ) : nullptr;
				Bool over = target == nullptr || target->isEffectivelyDead() || ( data->m_beamTime > 0 && since >= data->m_beamTime );
				Object *reflector = nullptr;
				if( !over && !data->m_reflectorNames.empty() )
				{
					reflector = findReflector( target );
					over = reflector == nullptr;
				}
				if( !over && reflector == nullptr && data->m_abortRange > 0.0f )
					over = ThePartitionManager->getDistanceSquared( me, target, FROM_CENTER_2D ) > data->m_abortRange * data->m_abortRange;
				if( over )
				{
					if( data->m_packTime > 0 )
					{
						enterStage( STAGE_PACK );
						return UPDATE_SLEEP_NONE;
					}
					finish();
					return UPDATE_SLEEP_FOREVER;
				}
				const UnsignedInt interval = max( (UnsignedInt)1, data->m_beamInterval );
				if( since >= (UnsignedInt)m_nextShot * interval )
				{
					++m_nextShot;
					const WeaponTemplate *beam = TheWeaponStore->findWeaponTemplate( data->m_beamWeaponName );
					if( reflector != nullptr )
					{
						const WeaponTemplate *toReflector = TheWeaponStore->findWeaponTemplate( data->m_reflectorWeaponName );
						if( toReflector != nullptr )
							TheWeaponStore->createAndFireTempWeapon( toReflector, me, reflector );
						if( beam != nullptr )
							TheWeaponStore->createAndFireTempWeapon( beam, reflector, target );
					}
					else if( beam != nullptr )
						TheWeaponStore->createAndFireTempWeapon( beam, me, target );
				}
				return UPDATE_SLEEP_NONE;
			}
			// Tiberium Project @feature (12.02) a spotted shot fires only while a spotter is still near the spot (SAGE's
			// CHECK_SPECIALPOWER_REQUIREMENTS_DURING_UPDATE): gone, nothing is fired
			if( m_nextShot == 0 && !data->m_spotterNames.empty() && ( !targetPosition( &pos ) || !isSpotted( &pos ) ) )
			{
				if( data->m_packTime > 0 )
				{
					enterStage( STAGE_PACK );
					return UPDATE_SLEEP_NONE;
				}
				finish();
				return UPDATE_SLEEP_FOREVER;
			}
			while( m_nextShot < (Int)currentShots().size() && since >= currentShots()[m_nextShot].m_delay )
			{
				const FireWeaponAbilityShot &shot = currentShots()[m_nextShot++];
				// Tiberium Project @feature the shot's FX at the unit (SAGE's FXListSelf)
				if( shot.m_fxName.isNotEmpty() )
					FXList::doFXObj( TheFXListStore->findFXList( shot.m_fxName.str() ), me );
				const WeaponTemplate *weapon = TheWeaponStore->findWeaponTemplate( shot.m_weaponName );
				if( weapon == nullptr || !targetPosition( &pos ) )
					continue;
				Object *target = m_targetID != INVALID_ID ? TheGameLogic->findObjectByID( m_targetID ) : nullptr;
				// Tiberium Project @feature only the object shots for what it is aimed at (Target:)
				if( m_targetID != INVALID_ID && !shot.takesTarget( target ) )
					continue;
				if( target != nullptr && shot.m_offsetX == 0.0f && shot.m_offsetY == 0.0f )
				{
					fireAbilityShot( weapon, me, target );
					continue;
				}
				// the offset turns with the unit: ahead of it, then to its left
				const Real angle = me->getOrientation();
				const Real c = Cos( angle ), s = Sin( angle );
				pos.x += shot.m_offsetX * c - shot.m_offsetY * s;
				pos.y += shot.m_offsetX * s + shot.m_offsetY * c;
				TheWeaponStore->createAndFireTempWeapon( weapon, me, &pos );
			}
			if( m_nextShot >= (Int)currentShots().size() )
			{
				// (a leap that packed as it took off is done once it is down: Tiberium Project)
				if( data->m_packTime > 0 && !( data->m_leapPackInFlight && m_leapSegments > 0 ) )
					enterStage( STAGE_PACK );
				else
				{
					finish();
					return UPDATE_SLEEP_FOREVER;
				}
			}
			return UPDATE_SLEEP_NONE;
		}
		case STAGE_PACK:
			if( since >= data->m_packTime )
			{
				finish();
				return UPDATE_SLEEP_FOREVER;
			}
			return UPDATE_SLEEP_NONE;
		case STAGE_TELEPORT:
			// Tiberium Project @feature gone for TeleportTime, then back at the spot (its arrival: PACKING for PackTime)
			if( since >= data->m_teleportTime )
			{
				endTeleport();
				if( data->m_packTime > 0 )
					enterStage( STAGE_PACK );
				else
				{
					finish();
					return UPDATE_SLEEP_FOREVER;
				}
			}
			return UPDATE_SLEEP_NONE;
		case STAGE_LEAP:
		{
			// Tiberium Project @feature along the arc, a step a frame
			++m_leapSegment;
			if( m_leapSegment >= m_leapSegments )
			{
				Coord3D down = m_leapPoints[3];
				down.z = TheTerrainLogic->getGroundHeight( down.x, down.y );
				me->setPosition( &down );
				endLeap();
				FXList::doFXPos( data->m_leapLandingFX, &down );
				// then its shots, if any, and its landing (PACKING)
				enterStage( STAGE_FIRE );
				return UPDATE_SLEEP_NONE;
			}
			BezierSegment arc( m_leapPoints );
			Coord3D at;
			arc.evaluateBezSegmentAtT( (Real)m_leapSegment / (Real)m_leapSegments, &at );
			me->setPosition( &at );
			if( data->m_leapPackInFlight && (UnsignedInt)m_leapSegment < data->m_packTime )
				setLeapLook( 3 );
			else if( data->m_leapLandingTime > 0 && (UnsignedInt)( m_leapSegments - m_leapSegment ) <= data->m_leapLandingTime )
				setLeapLook( 2 );
			else
				setLeapLook( 1 );
			return UPDATE_SLEEP_NONE;
		}
		default:
			break;
	}
	return UPDATE_SLEEP_FOREVER;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the TargetUpgrade entry for that object's kind (or nullptr)
//-------------------------------------------------------------------------------------------------
const FireWeaponAbilityTargetUpgrade *FireWeaponAbilityUpdate::targetUpgradeFor( const Object *target ) const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	if( target == nullptr )
		return nullptr;
	for( size_t i = 0; i < data->m_targetUpgrades.size(); ++i )
		if( target->getTemplate()->getName().compareNoCase( data->m_targetUpgrades[i].m_thingName ) == 0 )
			return &data->m_targetUpgrades[i];
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature what the unit takes over: the player's own objects of TargetUpgrade's kinds, not one whose
// upgrade it has already (Kane's Wrath's Avatar takes a Beam Cannon's laser once); refused before it is paid for, and
// the player's cursor shows it (ActionManager)
//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::refusesSpecialPower( const SpecialPowerTemplate *specialPowerTemplate, const Object *targetObj, const Coord3D *targetPos ) const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	if( specialPowerTemplate != data->m_specialPowerTemplate )
		return FALSE;
	// Tiberium Project @feature aimed at an object no object shot is for (each has its Target: and none takes it): the
	// Saboteur's booby trap at a unit
	if( targetObj != nullptr && !data->m_objectShots.empty() )
	{
		Bool filtered = TRUE, taken = FALSE;
		for( size_t i = 0; i < data->m_objectShots.size(); ++i )
		{
			filtered = filtered && data->m_objectShots[i].hasTargetFilter();
			taken = taken || data->m_objectShots[i].takesTarget( targetObj );
		}
		if( filtered && !taken )
			return TRUE;
	}
	// Tiberium Project @feature (12.02) aimed only at AllowedTarget's (the Beam Cannon's charge: its side's Obelisks); a reflected
	// beam only at what stands near a reflector of its side's (the Beam Cannon's reflector attack: a Venom by the target), a
	// spotted shot only near a spotter of its side's (the Juggernaut's: a sniper team)
	if( targetObj != nullptr && !allowsTarget( targetObj ) )
		return TRUE;
	if( targetObj != nullptr && !data->m_reflectorNames.empty() && findReflector( targetObj ) == nullptr )
		return TRUE;
	if( !data->m_spotterNames.empty() )
	{
		const Coord3D *spot = targetPos != nullptr ? targetPos : targetObj != nullptr ? targetObj->getPosition() : nullptr;
		if( spot == nullptr || !isSpotted( spot ) )
			return TRUE;
	}
	if( data->m_targetUpgrades.empty() )
		return FALSE;
	const Object *me = getObject();
	if( targetObj == nullptr || targetObj == me || targetObj->isEffectivelyDead() || targetObj->getControllingPlayer() != me->getControllingPlayer() )
		return TRUE;
	const FireWeaponAbilityTargetUpgrade *entry = targetUpgradeFor( targetObj );
	if( entry == nullptr )
		return TRUE;
	const UpgradeTemplate *up = TheUpgradeCenter->findUpgrade( entry->m_upgradeName );
	return up == nullptr || me->hasUpgrade( up );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) whether a name is among these (SAGE's ids match without case)
//-------------------------------------------------------------------------------------------------
static Bool nameAmong( const AsciiString &name, const std::vector<AsciiString> &names )
{
	for( size_t i = 0; i < names.size(); ++i )
		if( name.compareNoCase( names[i] ) == 0 )
			return TRUE;
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) the unit's FireWeaponAbilityUpdate for that power, if it has one
//-------------------------------------------------------------------------------------------------
FireWeaponAbilityUpdate *FireWeaponAbilityUpdate::findFor( Object *obj, const SpecialPowerTemplate *power )
{
	static const NameKeyType key = NAMEKEY( "FireWeaponAbilityUpdate" );
	if( obj == nullptr || power == nullptr )
		return nullptr;
	for( BehaviorModule **m = obj->getBehaviorModules(); *m != nullptr; ++m )
	{
		if( (*m)->getModuleNameKey() != key )
			continue;
		FireWeaponAbilityUpdate *update = static_cast<FireWeaponAbilityUpdate *>( *m );
		if( update->getFireWeaponAbilityUpdateModuleData()->m_specialPowerTemplate == power )
			return update;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) a spotted shot or a reflected beam
//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::hasSpotters() const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	return getSpotterReach() > 0.0f && ( !data->m_spotterNames.empty() || !data->m_reflectorNames.empty() );
}

Real FireWeaponAbilityUpdate::getSpotterReach() const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	return !data->m_spotterNames.empty() ? data->m_spotterReach : data->m_reflectorReach;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) one of Spotter (else of BeamReflector); for Spotter, also a transport or a building with
// one inside (SAGE's containers take CAN_SPOT_FOR_BOMBARD from a sniper team inside: an APC, a foxhole, a garrison), a squad
// inside being its soldiers
//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::isSpotter( const Object *obj ) const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	if( obj == nullptr || obj->isEffectivelyDead() )
		return FALSE;
	const Bool spotted = !data->m_spotterNames.empty();
	if( nameAmong( obj->getTemplate()->getName(), spotted ? data->m_spotterNames : data->m_reflectorNames ) )
		return TRUE;
	const ContainModuleInterface *contain = spotted ? obj->getContain() : nullptr;
	if( contain == nullptr || contain->getContainCount() == 0 )
		return FALSE;
	const ContainedItemsList *items = contain->getContainedItemsList();
	for( ContainedItemsList::const_iterator it = items->begin(); it != items->end(); ++it )
	{
		const Object *rider = *it;
		if( rider == nullptr )
			continue;
		if( nameAmong( rider->getTemplate()->getName(), data->m_spotterNames ) )
			return TRUE;
		const Object *squad = SquadUpdate::getSquadOf( rider );
		if( squad != nullptr && nameAmong( squad->getTemplate()->getName(), data->m_spotterNames ) )
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) a spot within reach of a spotter of the unit's side's (the unit's or an ally's)
//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::isSpotted( const Coord3D *pos ) const
{
	const Real reach = getSpotterReach();
	if( pos == nullptr || reach <= 0.0f )
		return FALSE;
	PartitionFilterRelationship allies( getObject(), PartitionFilterRelationship::ALLOW_ALLIES );
	PartitionFilterAlive alive;
	PartitionFilter *filters[] = { &allies, &alive, nullptr };
	SimpleObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( pos, reach, FROM_CENTER_2D, filters );
	MemoryPoolObjectHolder hold( iter );
	for( Object *other = iter->first(); other != nullptr; other = iter->next() )
		if( other != getObject() && isSpotter( other ) )
			return TRUE;
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) one of AllowedTarget (any object, without them)
//-------------------------------------------------------------------------------------------------
Bool FireWeaponAbilityUpdate::allowsTarget( const Object *obj ) const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	return data->m_allowedTargetNames.empty() || ( obj != nullptr && nameAmong( obj->getTemplate()->getName(), data->m_allowedTargetNames ) );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) the ability under way given up: a beam packs up (the skirmish AI's charge of a defence
// whose fight is over)
//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::cancel()
{
	if( m_stage == STAGE_IDLE || m_stage == STAGE_PACK || m_stage == STAGE_LEAP || m_stage == STAGE_TELEPORT )
		return;
	if( getFireWeaponAbilityUpdateModuleData()->m_packTime > 0 && ( m_stage == STAGE_FIRE || m_stage == STAGE_PREPARE ) )
		enterStage( STAGE_PACK );
	else
		finish();
	setWakeFrame( getObject(), UPDATE_SLEEP_NONE );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the beam's reflector (one of BeamReflector, the unit's or an ally's) nearest the target,
// within BeamReflectorReach of it
//-------------------------------------------------------------------------------------------------
Object *FireWeaponAbilityUpdate::findReflector( const Object *target ) const
{
	const FireWeaponAbilityUpdateModuleData *data = getFireWeaponAbilityUpdateModuleData();
	if( target == nullptr || data->m_reflectorReach <= 0.0f )
		return nullptr;
	PartitionFilterRelationship allies( getObject(), PartitionFilterRelationship::ALLOW_ALLIES );
	PartitionFilterAlive alive;
	PartitionFilter *filters[] = { &allies, &alive, nullptr };
	SimpleObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( target, data->m_reflectorReach, FROM_CENTER_2D, filters, ITER_SORTED_NEAR_TO_FAR );
	MemoryPoolObjectHolder hold( iter );
	for( Object *other = iter->first(); other != nullptr; other = iter->next() )
	{
		if( other == getObject() )
			continue;
		for( size_t i = 0; i < data->m_reflectorNames.size(); ++i )
			if( other->getTemplate()->getName() == data->m_reflectorNames[i] )
				return other;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::crc( Xfer *xfer )
{
	SpecialPowerUpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version
// 2: Tiberium Project: the leap
// 3: Tiberium Project: the attack an approach took over (ApproachVictimKindOf)
// 4: Tiberium Project (07.37): its power's recharge still to start as the ability begins
//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 4;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	SpecialPowerUpdateModule::xfer( xfer );

	Int stage = (Int)m_stage;
	xfer->xferInt( &stage );
	m_stage = (Stage)stage;
	xfer->xferUnsignedInt( &m_stageStartFrame );
	xfer->xferObjectID( &m_targetID );
	xfer->xferCoord3D( &m_targetPos );
	xfer->xferBool( &m_hasTarget );
	xfer->xferInt( &m_nextShot );
	xfer->xferBool( &m_moveIssued );
	if( version >= 2 )
	{
		for( Int i = 0; i < 4; ++i )
			xfer->xferCoord3D( &m_leapPoints[i] );
		xfer->xferInt( &m_leapSegments );
		xfer->xferInt( &m_leapSegment );
		xfer->xferInt( &m_leapLook );
		xfer->xferBool( &m_leapNoAttack );
	}
	if( version >= 3 )
		xfer->xferObjectID( &m_resumeVictimID );
	if( version >= 4 )
		xfer->xferBool( &m_triggerPending );
}

//-------------------------------------------------------------------------------------------------
void FireWeaponAbilityUpdate::loadPostProcess()
{
	SpecialPowerUpdateModule::loadPostProcess();
	// Tiberium Project: still gone (a teleport's; its drawable is made anew)
	if( m_stage == STAGE_TELEPORT )
		setGone( TRUE );
}
