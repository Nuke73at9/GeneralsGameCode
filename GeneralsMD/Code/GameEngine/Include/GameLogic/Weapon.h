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

// FILE: Weapon.h /////////////////////////////////////////////////////////////////////////////////
// Author: Colin Day, November 2001
// Desc:   Weapon Descriptions
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "Common/AudioEventRTS.h"
#include "Common/GameCommon.h"
#include "Common/ObjectStatusTypes.h"	// Tiberium Project
#include "Common/ModelState.h"	// Tiberium Project

#include "GameLogic/Damage.h"

#include "WWMath/matrix3d.h"

// FORWARD REFERENCES /////////////////////////////////////////////////////////////////////////////
struct FieldParse;
class FXList;
class ObjectCreationList;
class ThingTemplate;
class Object;
class Weapon;
class WeaponTemplate;
class INI;
class ParticleSystemTemplate;
enum NameKeyType CPP_11(: Int);

//-------------------------------------------------------------------------------------------------
const Int NO_MAX_SHOTS_LIMIT = 0x7fffffff;

//-------------------------------------------------------------------------------------------------
enum WeaponReloadType CPP_11(: Int)
{
	AUTO_RELOAD,
	NO_RELOAD,
	RETURN_TO_BASE_TO_RELOAD,

	WEAPON_RELOAD_COUNT
};

#ifdef DEFINE_WEAPONRELOAD_NAMES
static const char *const TheWeaponReloadNames[] =
{
	"YES",
	"NO",
	"RETURN_TO_BASE",
	nullptr
};
static_assert(ARRAY_SIZE(TheWeaponReloadNames) == WEAPON_RELOAD_COUNT + 1, "Incorrect array size");
#endif

//-------------------------------------------------------------------------------------------------
enum WeaponPrefireType CPP_11(: Int)
{
	PREFIRE_PER_SHOT,		///< Use the prefire delay for every shot we make
	PREFIRE_PER_ATTACK,	///< Use the prefire delay each time we attack a new target
	PREFIRE_PER_CLIP,		///< Use the prefire attack delay for each new clip

	PREFIRE_COUNT
};

#ifdef DEFINE_WEAPONPREFIRE_NAMES
static const char *const TheWeaponPrefireNames[] =
{
	"PER_SHOT",
	"PER_ATTACK",
	"PER_CLIP",
	nullptr
};
static_assert(ARRAY_SIZE(TheWeaponPrefireNames) == PREFIRE_COUNT + 1, "Incorrect array size");
#endif

//-------------------------------------------------------------------------------------------------
/// Tiberium Project @feature (07.39) when a weapon picks a new point on its target to go for (SAGE's
/// ReAcquireDetailType): NONE, Zero Hour's, aims at the target itself; the others are SAGE's, read in Kane's Wrath's
/// weapon states: PRE_SHOT as the aim before a shot begins, PER_SHOT after each shot, PER_CLIP as a clip runs out,
/// PER_ATTACK once an attack, PRE_FIRE just before each shot, POST_FIRE as a shot's firing ends. Each picks anew for a
/// new target (an attack begun again on the same target keeps its point)
enum WeaponReAcquireDetailType CPP_11(: Int)
{
	REACQUIRE_DETAIL_NONE,
	REACQUIRE_DETAIL_PRE_SHOT,
	REACQUIRE_DETAIL_PER_SHOT,
	REACQUIRE_DETAIL_PER_CLIP,
	REACQUIRE_DETAIL_PER_ATTACK,
	REACQUIRE_DETAIL_PRE_FIRE,
	REACQUIRE_DETAIL_POST_FIRE,

	REACQUIRE_DETAIL_COUNT
};

#ifdef DEFINE_WEAPONREACQUIREDETAIL_NAMES
static const char *const TheWeaponReAcquireDetailNames[] =
{
	"NONE",
	"PRE_SHOT",
	"PER_SHOT",
	"PER_CLIP",
	"PER_ATTACK",
	"PRE_FIRE",
	"POST_FIRE",
	nullptr
};
static_assert(ARRAY_SIZE(TheWeaponReAcquireDetailNames) == REACQUIRE_DETAIL_COUNT + 1, "Incorrect array size");
#endif

//-------------------------------------------------------------------------------------------------
enum WeaponAntiMaskType CPP_11(: Int)
{
	WEAPON_ANTI_AIRBORNE_VEHICLE	= 0x01,
	WEAPON_ANTI_GROUND						= 0x02,
	WEAPON_ANTI_PROJECTILE				= 0x04,
	WEAPON_ANTI_SMALL_MISSILE			= 0x08, // All missiles are also projectiles (but not all projectiles are missiles)
	WEAPON_ANTI_MINE							= 0x10,
	WEAPON_ANTI_AIRBORNE_INFANTRY	= 0x20, // When set, anti-air weapons will not target infantry paratroopers.
	WEAPON_ANTI_BALLISTIC_MISSILE	= 0x40, // Specifically large missiles that are vulnerable to base defenses
	WEAPON_ANTI_PARACHUTE					= 0x80, // Parachutes can be targeted directly
};

//-------------------------------------------------------------------------------------------------
enum WeaponAffectsMaskType CPP_11(: Int)
{
	WEAPON_AFFECTS_SELF						= 0x01,
	WEAPON_AFFECTS_ALLIES					= 0x02,
	WEAPON_AFFECTS_ENEMIES				= 0x04,	// that is, enemies that aren't the primary target
	WEAPON_AFFECTS_NEUTRALS				= 0x08,	// ditto
	WEAPON_KILLS_SELF							= 0x10,	// ensures that it's not possible to survive self damage
	WEAPON_DOESNT_AFFECT_SIMILAR	= 0x20, // Doesn't affect others that are the same as us (like other terrorists for a terrorist bomb to prevent chain reaction)
	WEAPON_DOESNT_AFFECT_AIRBORNE	= 0x40, // Radius damage doesn't affect airborne units, unless they are the primary target. (used for poison fields.)
};

//#ifdef DEFINE_WEAPONAFFECTSMASK_NAMES ; Removed protection so other classes can use these strings... not sure why this was protected in the 1st place
static const char *const TheWeaponAffectsMaskNames[] =
{
	"SELF",
	"ALLIES",
	"ENEMIES",
	"NEUTRALS",
	"SUICIDE",
	"NOT_SIMILAR",
	"NOT_AIRBORNE",
	nullptr
};
//#endif

//-------------------------------------------------------------------------------------------------
enum WeaponCollideMaskType CPP_11(: Int)
{
	// all of these apply to *nontargeted* things that might just happen to get in the way...
	// the target can always be collided with, regardless of flags
	WEAPON_COLLIDE_ALLIES									= 0x0001,
	WEAPON_COLLIDE_ENEMIES								= 0x0002,
	WEAPON_COLLIDE_STRUCTURES							= 0x0004,	// this is "all structures EXCEPT for structures belonging to the projectile's controller".
	WEAPON_COLLIDE_SHRUBBERY							= 0x0008,
	WEAPON_COLLIDE_PROJECTILE							= 0x0010,
	WEAPON_COLLIDE_WALLS									= 0x0020,
	WEAPON_COLLIDE_SMALL_MISSILES					= 0x0040, //All missiles are also projectiles!
	WEAPON_COLLIDE_BALLISTIC_MISSILES			= 0x0080, //All missiles are also projectiles!
	WEAPON_COLLIDE_CONTROLLED_STRUCTURES	= 0x0100	//this is "ONLY structures belonging to the projectile's controller".
};

#ifdef DEFINE_WEAPONCOLLIDEMASK_NAMES
static const char *const TheWeaponCollideMaskNames[] =
{
	"ALLIES",
	"ENEMIES",
	"STRUCTURES",
	"SHRUBBERY",
	"PROJECTILES",
	"WALLS",
	"SMALL_MISSILES",			//All missiles are also projectiles!
	"BALLISTIC_MISSILES", //All missiles are also projectiles!
	"CONTROLLED_STRUCTURES",
	nullptr
};
#endif

//-------------------------------------------------------------------------------------------------
//
// Note: these values are saved in save files, so you MUST NOT REMOVE OR CHANGE
// existing values!
//
enum WeaponBonusConditionType CPP_11(: Int)
{
	// The access and use of this enum has the bit shifting built in, so this is a 0,1,2,3,4,5 enum
	WEAPONBONUSCONDITION_INVALID = -1,

	WEAPONBONUSCONDITION_GARRISONED = 0,
	WEAPONBONUSCONDITION_HORDE,
	WEAPONBONUSCONDITION_CONTINUOUS_FIRE_MEAN,
	WEAPONBONUSCONDITION_CONTINUOUS_FIRE_FAST,
	WEAPONBONUSCONDITION_NATIONALISM,
	WEAPONBONUSCONDITION_PLAYER_UPGRADE,
	WEAPONBONUSCONDITION_DRONE_SPOTTING,
#ifdef ALLOW_DEMORALIZE
	WEAPONBONUSCONDITION_DEMORALIZED,
#else
	WEAPONBONUSCONDITION_DEMORALIZED_OBSOLETE,
#endif
	WEAPONBONUSCONDITION_ENTHUSIASTIC,
	WEAPONBONUSCONDITION_VETERAN,
	WEAPONBONUSCONDITION_ELITE,
	WEAPONBONUSCONDITION_HERO,
	WEAPONBONUSCONDITION_BATTLEPLAN_BOMBARDMENT,
	WEAPONBONUSCONDITION_BATTLEPLAN_HOLDTHELINE,
	WEAPONBONUSCONDITION_BATTLEPLAN_SEARCHANDDESTROY,
	WEAPONBONUSCONDITION_SUBLIMINAL,
	WEAPONBONUSCONDITION_SOLO_HUMAN_EASY,
	WEAPONBONUSCONDITION_SOLO_HUMAN_NORMAL,
	WEAPONBONUSCONDITION_SOLO_HUMAN_HARD,
	WEAPONBONUSCONDITION_SOLO_AI_EASY,
	WEAPONBONUSCONDITION_SOLO_AI_NORMAL,
	WEAPONBONUSCONDITION_SOLO_AI_HARD,
	WEAPONBONUSCONDITION_TARGET_FAERIE_FIRE,
  WEAPONBONUSCONDITION_FANATICISM, // FOR THE NEW GC INFANTRY GENERAL... adds to nationalism
	WEAPONBONUSCONDITION_FRENZY_ONE,
	WEAPONBONUSCONDITION_FRENZY_TWO,
	WEAPONBONUSCONDITION_FRENZY_THREE,

	WEAPONBONUSCONDITION_COUNT
};
#ifdef DEFINE_WEAPONBONUSCONDITION_NAMES
static const char *const TheWeaponBonusNames[] =
{
	// This is a RHS enum (weapon.ini will have WeaponBonus = IT) so it is all caps
	"GARRISONED",
	"HORDE",
	"CONTINUOUS_FIRE_MEAN",
	"CONTINUOUS_FIRE_FAST",
	"NATIONALISM",
	"PLAYER_UPGRADE",
	"DRONE_SPOTTING",
#ifdef ALLOW_DEMORALIZE
	"DEMORALIZED",
#else
	"DEMORALIZED_OBSOLETE",
#endif
	"ENTHUSIASTIC",
	"VETERAN",
	"ELITE",
	"HERO",
	"BATTLEPLAN_BOMBARDMENT",
	"BATTLEPLAN_HOLDTHELINE",
	"BATTLEPLAN_SEARCHANDDESTROY",
	"SUBLIMINAL",
	"SOLO_HUMAN_EASY",
	"SOLO_HUMAN_NORMAL",
	"SOLO_HUMAN_HARD",
	"SOLO_AI_EASY",
	"SOLO_AI_NORMAL",
	"SOLO_AI_HARD",
	"TARGET_FAERIE_FIRE",
  "FANATICISM", // FOR THE NEW GC INFANTRY GENERAL... adds to nationalism
	"FRENZY_ONE",
	"FRENZY_TWO",
	"FRENZY_THREE",

	nullptr
};
static_assert(ARRAY_SIZE(TheWeaponBonusNames) == WEAPONBONUSCONDITION_COUNT + 1, "Incorrect array size");
#endif

// For WeaponBonusConditionFlags
// part of detangling
#include "GameLogic/WeaponBonusConditionFlags.h"
#include "GameLogic/WeaponStatus.h"

//-------------------------------------------------------------------------------------------------
class WeaponBonus
{
public:

	enum Field
	{
		DAMAGE = 0,
		RADIUS,
		RANGE,
		RATE_OF_FIRE,
		PRE_ATTACK,
		CLIP_RELOAD,	///< Tiberium Project: the clip reload time (SAGE's CLIP_RELOAD_TIME)

		FIELD_COUNT
	};

	WeaponBonus()
	{
		clear();
	}

	void clear()
	{
		for (int i = 0; i < FIELD_COUNT; ++i)
			m_field[i] = 1.0f;
	}

	Real getField(Field f) const { return m_field[f]; }
	void setField(Field f, Real v) { m_field[f] = v; }

	void appendBonuses(WeaponBonus& bonus) const;

private:
	Real m_field[FIELD_COUNT];

};

#ifdef DEFINE_WEAPONBONUSFIELD_NAMES
static const char *const TheWeaponBonusFieldNames[] =
{
	"DAMAGE",
	"RADIUS",
	"RANGE",
	"RATE_OF_FIRE",
	"PRE_ATTACK",
	"CLIP_RELOAD",
	nullptr
};
static_assert(ARRAY_SIZE(TheWeaponBonusFieldNames) == WeaponBonus::FIELD_COUNT + 1, "Incorrect array size");
#endif


//-------------------------------------------------------------------------------------------------
class WeaponBonusSet : public MemoryPoolObject
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( WeaponBonusSet, "WeaponBonusSet" )
private:
	WeaponBonus m_bonus[WEAPONBONUSCONDITION_COUNT];

public:
	void appendBonuses(WeaponBonusConditionFlags flags, WeaponBonus& bonus) const;

	void parseWeaponBonusSet(INI* ini);
	static void parseWeaponBonusSet(INI* ini, void *instance, void* /*store*/, const void* /*userData*/);
	static void parseWeaponBonusSetPtr(INI* ini, void *instance, void* /*store*/, const void* /*userData*/);
};
EMPTY_DTOR(WeaponBonusSet)

//-------------------------------------------------------------------------------------------------
struct HistoricWeaponDamageInfo
{
	// The time and location this weapon was fired
	UnsignedInt						frame;
	Coord3D								location;
	UnsignedInt						triggerId; ///< Unique Id assigned to any grouped damage instances

	HistoricWeaponDamageInfo(UnsignedInt f, const Coord3D& l) :
		frame(f), location(l), triggerId(0)
	{
	}
};

typedef std::list<HistoricWeaponDamageInfo> HistoricWeaponDamageList;

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature a weapon's further damage (FollowUp = Weapon:<name> Delay:<ms> Count:<n>
	Interval:<ms>): the named weapon's damage dealt where this one's lands (on its target, if it has one),
	after Delay, Count times, Interval apart. C&C4's weapons carry several damage nuggets: a second hit, a
	delayed blast, damage over time */
struct WeaponFollowUp
{
	AsciiString m_weaponName;		///< found when it is due (the weapons it names may come later in the files)
	UnsignedInt m_delay;			///< frames after the damage
	Int m_count;					///< times
	UnsignedInt m_interval;			///< frames between them
	Real m_start;					///< Tiberium Project @feature a sweep: the first this far from the firer, out through where the damage lands
	Real m_step;					///< Tiberium Project @feature a sweep: each further one this much further out (0 with no Start: where the damage lands)
};

// Tiberium Project @feature a stage of a chain (C&C4's WeaponScatterEffectUpdate: the Spider's and the Striker's
// split lasers, the High Confessor's bouncing Tiberium bolt): its weapon on up to Count new targets within
// Range of each of the last stage's, Delay after it, at DamageScale of its damage
struct WeaponScatterStage
{
	AsciiString m_weaponName;		///< found when it is due
	Int m_count;
	Real m_range;
	UnsignedInt m_delay;			///< frames after the last stage
	Real m_damageScale;
};

// Tiberium Project @feature SAGE's nuggets dealt only with an upgrade, or only without it (RequiredUpgrade,
// ForbiddenUpgrade): the weapon fired in this one's place while its firer has the upgrade (UpgradedWeapon: C&C4's
// Commando's Missile Storm, the Medusa's research, the Titan MKII's crate)
struct WeaponUpgradedVariant
{
	AsciiString m_upgradeName;		///< found when it fires (the upgrades come after the weapons in the files)
	AsciiString m_weaponName;		///< found when it fires
};

// Tiberium Project @feature one more beam drawn with each of the weapon's shots, from a bone of its own (ExtraLaser: C&C4's
// weapons with several ActivateLaserNuggets, the Focus Beam's twin barrels)
struct WeaponExtraLaser
{
	AsciiString m_laserName;			///< the laser object
	AsciiString m_boneName;				///< where it starts (empty: where the weapon's own laser does)
	AsciiString m_strongCounterName;	///< drawn instead at what the weapon's kind counters (empty: the same)
};

// Tiberium Project @feature the weapon's damage times Scalar to what this takes (DamageScalar: SAGE's DamageScalarDetails):
// an object of any of its kinds or one it names (none of either: any), none of the kinds it spares, of its relationships
// to the firer (none: any). CIVILIAN_BUILDING: a structure no faction builds that can be garrisoned
struct WeaponDamageScalar
{
	Real m_scalar;
	KindOfMaskType m_kindOf;
	KindOfMaskType m_forbiddenKindOf;
	Bool m_civilianBuilding;
	std::vector<AsciiString> m_names;
	Int m_relationships;					///< a bit for each Relationship (0: any)

	WeaponDamageScalar() : m_scalar( 1.0f ), m_civilianBuilding( FALSE ), m_relationships( 0 ) {}
	Bool takes( const Object *source, const Object *victim ) const;
};

// Tiberium Project @feature where a shot that misses goes (C&C4's MissType)
enum WeaponMissType CPP_11(: Int)
{
	WEAPON_MISS_SCATTER = 0,	///< beside its target, on the firer's side, up to MissDistance from its edge
	WEAPON_MISS_OVERSHOOT,		///< past its target's edge and on, to three times the weapon's range
	WEAPON_MISS_COUNT
};

// Tiberium Project @feature C&C4's ammunition bar under the health bar (its weapons' DRAW_AMMO_BAR, ADD_TOTAL_AMMO_BAR
// and SEPERATE_AMMO_BAR)
enum WeaponAmmoBar CPP_11(: Int)
{
	WEAPON_AMMO_BAR_NONE = 0,	///< none
	WEAPON_AMMO_BAR_YES,			///< the clip shows in the object's ammunition bar
	WEAPON_AMMO_BAR_TOTAL,		///< the clip adds to the object's ammunition bar, with its other weapons' (twin guns)
	WEAPON_AMMO_BAR_SEPARATE,	///< the clip has a bar of its own, under the others
	WEAPON_AMMO_BAR_COUNT
};

class WeaponTemplate : public MemoryPoolObject
{
	friend class WeaponStore;

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( WeaponTemplate, "WeaponTemplate" )

public:

	WeaponTemplate();
	// virtual destructor declared by memory pool

	void reset();

	void friend_setNextTemplate(WeaponTemplate *nextTemplate) { m_nextTemplate = nextTemplate; }
	WeaponTemplate *friend_clearNextTemplate() {	WeaponTemplate *ret = m_nextTemplate; m_nextTemplate = nullptr; return ret; }
	Bool isOverride() { return m_nextTemplate != nullptr; }

	/// field table for loading the values from an INI
	const FieldParse *getFieldParse() const { return TheWeaponTemplateFieldParseTable; }

	/**
		fire the weapon. return the logic-frame in which the damage will be dealt.

		If the damage will be determined at an indeterminate later date (eg, via Projectile),
		or will never be dealt (eg, target was out of range), return zero.

		You may not pass null for source or target.
	*/
	UnsignedInt fireWeaponTemplate
	(
		const Object *sourceObj,
		WeaponSlotType wslot,
		Int specificBarrelToUse,
		Object *victimObj,
		const Coord3D* victimPos,
		const WeaponBonus& bonus,
		Bool isProjectileDetonation,
		Bool ignoreRanges,
		Weapon *firingWeapon,
		ObjectID* projectileID,
		Bool inflictDamage
	) const;

	/**
		return the estimate damage that would be done to the given target, taking bonuses, armor, etc
		into account. (this isn't guaranteed to be 100% accurate; it is intended to be used to
		decide which weapon should be used when a unit has multiple weapons.) Note that it DOES NOT
		take weapon range into account -- it ASSUMES that the victim is within range!
	*/
	Real estimateWeaponTemplateDamage(
		const Object *sourceObj,
		const Object *victimObj,
		const Coord3D* victimPos,
		const WeaponBonus& bonus
	) const;

	Real getAttackRange(const WeaponBonus& bonus) const;
	Real getUnmodifiedAttackRange() const;
	Real getMinimumAttackRange() const;
	Int getDelayBetweenShots(const WeaponBonus& bonus) const;
	Int getMinDelayBetweenShots() const { return m_minDelayBetweenShots; }	///< Tiberium Project (12.16): its delays as written,
	Int getMaxDelayBetweenShots() const { return m_maxDelayBetweenShots; }	///< for a reckoning that draws no random number
	Int getClipReloadTime(const WeaponBonus& bonus) const;	///< (Tiberium Project: a range's middle; draws no random number)
	Int drawClipReloadTime(const WeaponBonus& bonus) const;	///< Tiberium Project (R05): a reload's frames as it starts, drawn within a range
	Real getPrimaryDamage(const WeaponBonus& bonus) const;
	Real getPrimaryDamageRadius(const WeaponBonus& bonus) const;
	Real getSecondaryDamage(const WeaponBonus& bonus) const;
	Real getSecondaryDamageRadius(const WeaponBonus& bonus) const;
	Int getPreAttackDelay(const WeaponBonus& bonus) const;	///< (Tiberium Project: a range's middle; draws no random number)
	Int drawPreAttackDelay(const WeaponBonus& bonus) const;	///< Tiberium Project (R05): a pre-attack's frames as it starts, drawn within a range
	Int sageWait(const Int next[2], Real scale, const WeaponBonus& bonus, Bool draw) const;	///< Tiberium Project (04.19): a shot's firing and the state after it
	Int sageAim(const WeaponBonus& bonus, Bool draw) const;	///< Tiberium Project (04.19): the aim, SAGE's PreFire state
	Bool hasSageStates() const { return m_sageStates; }	///< Tiberium Project (04.19): its waits as SAGE's weapon states
	Bool isContactWeapon() const;

	Real getShockWaveAmount() const { return m_shockWaveAmount; }
	Real getShockWaveRadius() const { return m_shockWaveRadius; }
	Real getShockWaveTaperOff() const { return m_shockWaveTaperOff; }

	Real getRequestAssistRange() const {return m_requestAssistRange;}
	AsciiString getName() const { return m_name; }
	AsciiString getProjectileStreamName() const { return m_projectileStreamName; }
	AsciiString getLaserName() const { return m_laserName; }
	const AsciiString& getLaserNameStrongCounter() const { return m_laserNameStrongCounter; }	///< Tiberium Project
	/// Tiberium Project @feature whether the victim's armour is one its kind of weapon counters (C&C4's CombatChain: its
	/// CounterCategory among the armour's CounteredBy)
	Bool isStrongCounterAgainst(const Object *victim) const;
	Bool isWeakCounterAgainst(const Object *victim) const;	///< Tiberium Project @feature (14.01) the victim's armour resists its category
	/// Tiberium Project @feature (11.26) its kind of weapon (CounterCategory: an index of TheWeaponCounterCategoryNames; -1: none)
	Int getCounterCategory() const { return m_counterCategory; }
	const AsciiString& getLaserBoneName() const { return m_laserBoneName; }
	/// Tiberium Project @feature RenewLaser: while the laser the weapon's last shot made lives, each shot renews
	/// it (its life starts over, its end moves to the new target) instead of making one more beside it. C&C3 and
	/// Kane's Wrath's streams (ActivateStreamNugget) keep one stream going through a flamethrower's burst.
	Bool isRenewLaser() const { return m_renewLaser; }
	NameKeyType getNameKey() const { return m_nameKey; }
	Real getWeaponSpeed() const { return m_weaponSpeed; }
	Real getMinWeaponSpeed() const { return m_minWeaponSpeed; }
	Bool isScaleWeaponSpeed() const { return m_isScaleWeaponSpeed; }
	Real getWeaponRecoilAmount() const { return m_weaponRecoil; }
	Real getMinTargetPitch() const { return m_minTargetPitch; }
	Real getMaxTargetPitch() const { return m_maxTargetPitch; }
	Real getRadiusDamageAngle() const { return m_radiusDamageAngle; }
	DamageType getDamageType() const { return m_damageType; }
	ObjectStatusTypes getDamageStatusType() const { return m_damageStatusType; }
	DeathType getDeathType() const { return m_deathType; }
	Real getContinueAttackRange() const { return m_continueAttackRange; }
	Real getInfantryInaccuracyDist() const { return m_infantryInaccuracyDist; }
	Real getAimDelta() const { return m_aimDelta; }
	Bool canFireWhileMoving() const { return m_canFireWhileMoving; }	///< Tiberium Project: SAGE 2's CanFireWhileMoving
	Real getScatterRadius() const { return m_scatterRadius; }
	Real getScatterTargetScalar() const { return m_scatterTargetScalar; }
	Bool isScatterTargetsOrdered() const { return m_scatterTargetsOrdered; }	///< Tiberium Project
	Bool isScatterTargetsAligned() const { return m_scatterTargetsAligned; }	///< Tiberium Project
	const ThingTemplate* getProjectileTemplate() const { return m_projectileTmpl; }
	Bool getDamageDealtAtSelfPosition() const { return m_damageDealtAtSelfPosition; }
	Int getAffectsMask() const { return m_affectsMask; }
	Int getProjectileCollideMask() const { return m_collideMask; }
	WeaponReloadType getReloadType() const { return m_reloadType; }
	WeaponPrefireType getPrefireType() const { return m_prefireType; }
	WeaponReAcquireDetailType getReAcquireDetailType() const { return m_reAcquireDetailType; }	///< Tiberium Project (07.39)
	Bool getFinishAttackOnceStarted() const { return m_finishAttackOnceStarted; }	///< Tiberium Project (07.40)
	Bool getAutoReloadsClip() const { return m_reloadType == AUTO_RELOAD; }
	Int getClipSize() const { return m_clipSize; }
	Int getContinuousFireOneShotsNeeded() const { return m_continuousFireOneShotsNeeded; }
	Int getContinuousFireTwoShotsNeeded() const { return m_continuousFireTwoShotsNeeded; }
	UnsignedInt getContinuousFireCoastFrames() const { return m_continuousFireCoastFrames; }
 	UnsignedInt getAutoReloadWhenIdleFrames() const { return m_autoReloadWhenIdleFrames; }
	UnsignedInt getSuspendFXDelay() const { return m_suspendFXDelay; }
	/// Tiberium Project @feature how long a shot goes on firing (C&C4's FiringDuration: a flamethrower's burst,
	/// a beam): the firer keeps its firing look (FIRING_A...) that long after the shot, so the effects of that
	/// state (the flame stream, the beam's animation) play through. Its time counts within DelayBetweenShots.
	UnsignedInt getFiringDurationFrames() const { return m_firingDurationFrames; }

	const FXList* getFireFX(VeterancyLevel v) const { return m_fireFXs[v]; }
	const FXList* getProjectileDetonateFX(VeterancyLevel v) const { return m_projectileDetonateFXs[v]; }
	const ObjectCreationList* getFireOCL(VeterancyLevel v) const { return m_fireOCLs[v]; }
	const ObjectCreationList* getTargetOCL() const { return m_targetOCL; }	///< Tiberium Project
	Bool hasTargetOCL() const { return m_targetOCL != nullptr || m_targetStatusOCL != nullptr; }	///< Tiberium Project: it makes something where it lands (TargetOCL)
	const std::vector<WeaponFollowUp>& getFollowUps() const { return m_followUps; }	///< Tiberium Project
	const std::vector<WeaponExtraLaser>& getExtraLasers() const { return m_extraLasers; }	///< Tiberium Project
	/** Tiberium Project @feature the weapon fired in this one's place by this firer: the first of its UpgradedWeapon
		whose upgrade the firer has (a player's upgrade: its player has it), else this one */
	const WeaponTemplate *getUpgradedFor( const Object *firer ) const;
	Bool isParalyzer() const { return m_paralyzeFrames > 0 && !m_paralyzeRemove; }	///< Tiberium Project: disables what it reaches
	Bool canBeDodged() const { return m_canBeDodged; }	///< Tiberium Project: a dodge may make it miss (C&C4's CanBeDodged)
	Bool neverMisses() const { return m_neverMisses; }	///< Tiberium Project: no shot of it misses, whatever its target's dodge or its firer's aim (a C&C4 weapon without AccuracyParameters)
	const ObjectCreationList* getProjectileDetonationOCL(VeterancyLevel v) const { return m_projectileDetonationOCLs[v]; }
	const ParticleSystemTemplate* getProjectileExhaust(VeterancyLevel v) const { return m_projectileExhausts[v]; }

	const AudioEventRTS& getFireSound() const { return m_fireSound; }
	UnsignedInt getFireSoundLoopTime() const { return m_fireSoundLoopTime; }
	const std::vector<Coord2D>& getScatterTargetsVector() const { return m_scatterTargets; }
	const WeaponBonusSet* getExtraBonus() const { return m_extraBonus; }
	Int getShotsPerBarrel() const { return m_shotsPerBarrel; }
	Int getAntiMask() const { return m_antiMask; }
	Bool isLeechRangeWeapon() const { return m_leechRangeWeapon; }
	Bool isCapableOfFollowingWaypoint() const { return m_capableOfFollowingWaypoint; }
	Bool isShowsAmmoPips() const { return m_isShowsAmmoPips; }
	WeaponAmmoBar getAmmoBar() const { return (WeaponAmmoBar)m_ammoBar; }	///< Tiberium Project
	Bool isPlayFXWhenStealthed() const { return m_playFXWhenStealthed; }
	Bool getDieOnDetonate() const { return m_dieOnDetonate; }

	Bool shouldProjectileCollideWith(
		const Object* projectileLauncher,
		const Object* projectile,
		const Object* thingWeCollidedWith,
		ObjectID intendedVictimID	// could be INVALID_ID for a position-shot
	) const;

	void postProcessLoad();

protected:

	// actually deal out the damage.
	void dealDamageInternal(ObjectID sourceID, ObjectID victimID, const Coord3D *pos, const WeaponBonus& bonus, Bool isProjectileDetonation) const;
	void trimOldHistoricDamage() const;
	void trimTriggeredHistoricDamage() const;
	void processHistoricDamage(const Object* source, const Coord3D* pos) const;

private:

	// NOTE: m_nextTemplate will be cleaned up if it is NON-nullptr.
	WeaponTemplate *m_nextTemplate;

	static void parseWeaponBonusSet( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );
	static void parseScatterTarget( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );
	static void parseShotDelay( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );
	static void parseClipReloadTime( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project (R05)
	static void parsePreAttackDelay( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project (R05)
	static void parseSageFrames( INI* ini, void *instance, void *store, const void* /*userData*/ );	///< Tiberium Project (04.19)
	static void parseFollowUp( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project
	static void parseUpgradedWeapon( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project
	static void parseExtraLaser( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project
	static void parseDamageScalar( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project
	/// Tiberium Project @feature its damage to this victim, of its DamageScalar lines that take it (1: none)
	Real getDamageScalarFor( const Object *source, const Object *victim ) const;
	/// Tiberium Project @feature the further damage this weapon's sets off (FollowUp)
	void scheduleFollowUps(ObjectID sourceID, const Object *primaryVictim, const Coord3D *pos, const WeaponBonus& bonus) const;
	void scheduleScatter(ObjectID sourceID, const Object *primaryVictim, const Coord3D *pos, const WeaponBonus& bonus) const;	///< Tiberium Project
	void crushTiberium(Object *crystal, const Object *source) const;	///< Tiberium Project: CrushTiberiumShare
	static void parseScatter( INI* ini, void *instance, void * /*store*/, const void* /*userData*/ );	///< Tiberium Project
	const ThingTemplate* getScatterLaser() const { return m_scatterLaser; }	///< Tiberium Project
	const FXList* getScatterFX() const { return m_scatterFX; }	///< Tiberium Project
	/// Tiberium Project @feature whether its damage reaches the victim's kind (VictimKindOf, VictimForbiddenKindOf)
	Bool isVictimKindAllowed(const Object *victim) const;
	Bool isTargetStatusAllowed(const Object *victim) const;	///< Tiberium Project: none of the statuses it may not be aimed at (SAGE's ForbiddenTargetObjectStatus)
	/// the damage of its own (estimateWeaponTemplateDamage adds its follow-ups': Tiberium Project)
	Real estimateOwnDamage(const Object *sourceObj, const Object *victimObj, const Coord3D* victimPos, const WeaponBonus& bonus) const;

	static const FieldParse TheWeaponTemplateFieldParseTable[];		///< the parse table for INI definition

	AsciiString m_name;											///< name for this weapon
	NameKeyType m_nameKey;									///< unique name key for this weapon template
	AsciiString m_projectileStreamName;			///< Name of object that tracks are stream, if we have one
	AsciiString m_laserName;								///< Name of the laser object that persists.
	AsciiString m_laserNameStrongCounter;		///< Tiberium Project: its laser at what its kind counters (LaserNameStrongCounter: C&C4's strong counter look)
	AsciiString m_laserBoneName;						///< Where to put the laser object
	Bool m_renewLaser;											///< Tiberium Project: each shot renews the last shot's laser while it lives (RenewLaser)
	Real m_primaryDamage;										///< primary damage amount
	Real m_primaryDamageRadius;							///< primary damage radius range
	Real m_secondaryDamage;									///< secondary damage amount
	Real m_secondaryDamageRadius;						///< secondary damage radius range
	Real m_primaryDamageTaperOff;						///< Tiberium Project: the primary damage at the edge of its radius, falling to it in a straight line from the full amount at the centre (SAGE's DamageTaperOff); below zero: none
	Real m_secondaryDamageTaperOff;					///< Tiberium Project: the same for the secondary damage, from its full amount at the centre to this at the edge of its radius
	Real m_shockWaveAmount;									///( How much shockwave generated
	Real m_shockWaveRadius;									///( How far shockwave effect affects objects
	Real m_shockWaveTaperOff;								///( How much shockwave is left at the tip of the shockwave radius
	Real m_attackRange;											///< max distance the weapon can deal damage
	Real m_minimumAttackRange;							///< Min distance the weapon should be fired from
	Real m_requestAssistRange;							///< My object will look this far around to get people to join in the attack.
	Real m_aimDelta;												///< when aiming, consider yourself "aimed" if you are within +/- this much of an angle
	Bool m_canFireWhileMoving;							///< Tiberium Project: No: a turret with this weapon holds its fire while its unit moves (as Zero Hour's do not: Yes)
	Real m_scatterRadius;										///< Radius of area actual fire point will be in, default is zero for no deviation
	Real m_scatterTargetScalar;							///< Radius of area covered by the coordinates in the scatterTarget table
	std::vector<Coord2D> m_scatterTargets;	///< instead of pure randomness, this is the list of places I will randomly choose from to attack
	Bool m_scatterTargetsOrdered;					///< Tiberium Project @feature the scatter targets in the order listed (a sweep), not at random
	Bool m_scatterTargetsAligned;					///< Tiberium Project @feature a scatter target's x runs along the line of fire, its y across it
	DamageType m_damageType;								///< damage type enum
	DeathType m_deathType;									///< death type enum
	Real m_weaponSpeed;											///< speed of damage travel, in dist/frame
	Real m_minWeaponSpeed;									///< speed of damage travel, in dist/frame
	Bool m_isScaleWeaponSpeed;							///< Scale from min to normal based on range (for lobbers)
	Real m_weaponRecoil;										///< amt of recoil caused to firer, in rads
	Real m_minTargetPitch;									///< min pitch from source->victim allowable in order to target
	Real m_maxTargetPitch;									///< max pitch from source->victim allowable in order to target
	Real m_radiusDamageAngle;								///< Damage is directional, so max defelection of straight at target (cone) you do damage
	AsciiString m_projectileName;																			///< if projectile, object name to "fire"
	AsciiString m_projectileStrongCounterName;												///< Tiberium Project: ProjectileObjectStrongCounter
	const ThingTemplate* m_projectileStrongCounterTmpl;								///< Tiberium Project @feature C&C4's CombatChainProjectiles: the projectile fired at what it counters
	const ThingTemplate* m_projectileTmpl;														///< direct access to projectile object type to "fire"
	AsciiString m_fireOCLNames[LEVEL_COUNT];														///< Name of OCL to create at firing
	AsciiString m_projectileDetonationOCLNames[LEVEL_COUNT];						///< Name of OCL to create at firing at missile's end
	const ParticleSystemTemplate* m_projectileExhausts[LEVEL_COUNT];			///< Templates of particle systems for projectile exhaust
	const ObjectCreationList* m_fireOCLs[LEVEL_COUNT];									///< Post-loaded lookup of name string for ease and speed
	const ObjectCreationList* m_projectileDetonationOCLs[LEVEL_COUNT];	///< Post-loaded lookup of name string for ease and speed (and subsystem init order)
	AsciiString m_targetOCLName;												///< Tiberium Project: OCL made where the weapon's damage lands
	const ObjectCreationList* m_targetOCL;										///< Tiberium Project: post-loaded m_targetOCLName
	AsciiString m_targetStatusOCLName;										///< Tiberium Project: made instead while its firer has any of m_targetOCLStatus (C&C4's firestorm while Firestorm Ignition is on)
	const ObjectCreationList* m_targetStatusOCL;							///< Tiberium Project: post-loaded m_targetStatusOCLName
	ObjectStatusMaskType m_targetOCLStatus;									///< Tiberium Project: the firer's statuses that pick m_targetStatusOCL
	std::vector<AsciiString> m_victimNames;									///< Tiberium Project: its damage reaches only these objects (C&C4's IncludeThing; none: any)
	std::vector<AsciiString> m_victimForbiddenNames;						///< Tiberium Project: and none of these (C&C4's ExcludeThing: a Black Hand in his own fire)
	std::vector<WeaponDamageScalar> m_damageScalars;						///< Tiberium Project: its damage scaled to some victims (DamageScalar)
	ObjectStatusMaskType m_victimForbiddenStatus;							///< Tiberium Project: and none with any of these (C&C4's filters' StatusBitFlagsExclude: a friend already shielded)
	AsciiString m_victimOCLName;													///< Tiberium Project: an OCL made on each object its damage reaches, what it makes stuck to it (C&C4's FireOnObjectsNugget's weapon on each)
	const ObjectCreationList* m_victimOCL;											///< Tiberium Project: post-loaded m_victimOCLName
	Bool m_forceToggleToDefault;													///< Tiberium Project: its victims' toggles go back to their first state (C&C4's ForceToggleToDefaultNugget)
	Bool m_hijackVictim;																///< Tiberium Project: landing, its firer takes the vehicle over (C&C4's Hacker: its hijack, through the firer's ConvertToHijackedVehicleCrateCollide)
	Bool m_taunt;																				///< Tiberium Project: what it hits turns on its firer (C&C4's TauntNugget: the Titan draws fire)
	Int m_modifyStoredResource;													///< Tiberium Project: added to its owner's stored resource where it lands (C&C4's ModifyStoredResourceNugget: a superweapon's charge spent)
	Bool m_modifyTargetStoredResource;										///< Tiberium Project: ... to its victim's instead (the nugget's Target TARGET)
	ModelConditionFlags m_forceToggleConditions;								///< Tiberium Project: ... those whose second state shows any of these (none: all)
	NameKeyType m_victimModifier;													///< Tiberium Project: an attribute modifier put on each object the damage reaches (C&C4's AttributeModifierNugget)
	UnsignedInt m_victimModifierDuration;									///< Tiberium Project: ... for so long each time (frames; 0: the modifier's own)
	std::vector<WeaponFollowUp> m_followUps;										///< Tiberium Project: the further damage it sets off (FollowUp)
	std::vector<WeaponScatterStage> m_scatterStages;									///< Tiberium Project: its chain's stages, in order (Scatter)
	std::vector<WeaponExtraLaser> m_extraLasers;											///< Tiberium Project: more beams drawn with each shot (ExtraLaser)
	std::vector<WeaponUpgradedVariant> m_upgradedWeapons;								///< Tiberium Project: the weapons fired in its place with an upgrade (UpgradedWeapon)
	AsciiString m_scatterLaserName;													///< Tiberium Project: the beam drawn from each hop to the next (ScatterLaser)
	const ThingTemplate* m_scatterLaser;											///< Tiberium Project: post-loaded m_scatterLaserName
	const FXList* m_scatterFX;														///< Tiberium Project: played from each hop to the next (ScatterFX: a bolt between them)
	KindOfMaskType m_victimKindOf;												///< Tiberium Project: its damage reaches only these kinds (any of them; none: all)
	KindOfMaskType m_victimForbiddenKindOf;										///< Tiberium Project: and none of these
	Int m_counterCategory;																			///< Tiberium Project: its kind of weapon (CounterCategory: C&C4's WeaponCategory; -1: none)
	const FXList* m_fireStrongCounterFX;															///< Tiberium Project: its fire effect at what its kind counters (FireStrongCounterFX)
	ObjectStatusMaskType m_forbiddenTargetStatus;									///< Tiberium Project: not aimed at an object with any of these (Kane's Wrath's satchel charges and a building's field)
	const FXList* m_impactFX;														///< Tiberium Project: shown where the damage is dealt (a sweep's wave, at each of its steps)
	Int m_paralyzeType;																///< Tiberium Project: the DisabledType ParalyzeTime puts on each object the damage reaches
	UnsignedInt m_paralyzeFrames;													///< Tiberium Project: how long (SAGE's ParalyzeNugget: an EMP, a stasis field); 0: none
	Bool m_paralyzeRemove;															///< Tiberium Project: frees them of it instead (C&C4's EMP countermeasures)
	const FXList* m_paralyzeFX;														///< Tiberium Project: shown on each object it disables
	const FXList* m_victimFX[3];													///< Tiberium Project: the hit shown on each object the damage reaches (C&C4's DamageFX): anything, a soldier, a structure
	RGBColor m_victimTint;																///< Tiberium Project: each object the damage reaches tinted this colour (C&C4's TintObjectsNugget: a stasis field's blue); black: none
	UnsignedInt m_victimTintAttack;													///< Tiberium Project: ... coming on over this long
	UnsignedInt m_victimTintSustain;												///< Tiberium Project: ... held this long
	UnsignedInt m_victimTintDecay;													///< Tiberium Project: ... and fading over this long
	Bool m_canBeDodged;																///< Tiberium Project: its target's dodge may make it miss (C&C4's CanBeDodged; default Yes)
	// Tiberium Project: C&C4's AccuracyParameters (how the shot is rolled and where a miss goes: fireWeaponTemplate)
	Real m_hitChance;																	///< the chance a shot at an object hits (BaseHitPercentage; 1)
	Real m_hitChanceWhileMoving;											///< added while the firer moves (HitModifierWhileMoving)
	Real m_hitChanceVersusMoving;											///< added against a target that moves (the modifier versus moving)
	Int m_missType;																		///< WeaponMissType: where a miss goes
	Real m_missDistance;															///< a scattered miss lands up to this far beyond its target's edge
	Bool m_neverMisses;																///< no roll at all (C&C4: no AccuracyParameters)
	Bool m_radiusDamageFollowsTurret;									///< Tiberium Project: the damage cone (RadiusDamageAngle) points where the turret holding the weapon points, not where the hull does
	Int m_victimVeterancy;															///< Tiberium Project: veterancy levels each object its damage reaches gains (C&C4's ExperienceNugget)
	UnsignedInt m_jamRadarFrames;													///< Tiberium Project: as it is dealt, the radars of its firer's enemies go dark this long (C&C4's InformationWarfareNugget)
	Real m_suppressionAmount;															///< Tiberium Project: as it is dealt, this much suppression on those within SuppressionRadius (Kane's Wrath's SuppressionNugget: SuppressionUpdate)
	Real m_suppressionRadius;
	UnsignedInt m_suppressionFrames;											///< ... for this long
	Real m_crushTiberiumShare;														///< Tiberium Project: a Tiberium crystal it reaches is crushed, emptied, its firer's player paid this share of it (Kane's Wrath's CrushTiberiumNugget: the MARV)
	const FXList* m_fireFXs[LEVEL_COUNT];															///< weapon is fired fx
	const FXList* m_projectileDetonateFXs[LEVEL_COUNT];								///< if we have a projectile, fx for projectile blowing up
	AudioEventRTS m_fireSound;							///< weapon is fired sound
	UnsignedInt m_fireSoundLoopTime;				///< if nonzero, num frames for looping of fire sound
	WeaponBonusSet* m_extraBonus;						///< optional extra per-weapon bonus
	Int m_clipSize;													///< number of 'shots' in a clip
	Int m_clipReloadTime;										///< when 'clip' is empty, how long it takes to reload (frames)
	Int m_maxClipReloadTime;								///< Tiberium Project (R05): the most it takes, a range's ("Min:a Max:b"); else m_clipReloadTime
	UnsignedInt m_firingDurationFrames;			///< Tiberium Project: how long a shot keeps the firer's firing look (FiringDuration)
	Bool m_sageStates;										///< Tiberium Project (04.19): its waits as SAGE's weapon states (SageStates), below
	Bool m_sageFiringHold;								///< Tiberium Project (04.19): the firing state a frame at least (Kane's Wrath's)
	Int m_sageFiring[2];									///< Tiberium Project (04.19): FiringDuration, the game's frames (least, most)
	Int m_sageCoolDown[2];								///< Tiberium Project (04.19): CoolDownDelayBetweenShots, the game's frames
	Int m_sageReload[2];									///< Tiberium Project (04.19): ClipReloadTime, the game's frames
	Int m_sageAim[2];										///< Tiberium Project (04.19): PreAttackDelay, the game's frames
	Int m_minDelayBetweenShots;							///< min time allowed between firing single shots (frames)
	Int m_maxDelayBetweenShots;							///< max time allowed between firing single shots (frames)
	Int m_continuousFireOneShotsNeeded;			///< How many consecutive shots will give my owner the ContinuousFire Property
	Int m_continuousFireTwoShotsNeeded;			///< How many consecutive shots will give my owner the ContinuousFireTwo Property
	UnsignedInt m_continuousFireCoastFrames;///< How long after we should have shot should we start to wind down from Continuous fire mode
 	UnsignedInt m_autoReloadWhenIdleFrames;	///< How long we have to wait after our last shot to force a reload
	Int m_shotsPerBarrel;										///< If non zero, don't cycle through your launch points every shot, mod the shot by this to get even chucks of firing
	Int m_antiMask;													///< what we can target
	Int m_affectsMask;											///< what we can affect
	Int m_collideMask;											///< what we can collide with (projectiles only)
	Bool m_damageDealtAtSelfPosition;				///< if T, weapon damage is done at source's position, not victim's pos. (useful for suicide weapons.)
	WeaponReloadType m_reloadType;					///< does the weapon auto-reload a clip when empty?
	WeaponPrefireType m_prefireType;				///< The way this weapon handles its prefire delay
	WeaponReAcquireDetailType m_reAcquireDetailType;	///< Tiberium Project (07.39) when it picks a new point on its target
	Bool m_finishAttackOnceStarted;					///< Tiberium Project (07.40) an attack begun goes on to its shot though its victim dies (SAGE's)
	UnsignedInt m_historicBonusTime;				///< if 'count' instances of this weapon do damage within 'time' and 'radius' from each other, fire the historic bonus weapon
	Real m_historicBonusRadius;							///< see above
	Int m_historicBonusCount;								///< see above
	const WeaponTemplate* m_historicBonusWeapon;	///< see above
	Bool m_leechRangeWeapon;								///< once the weapon has fired once at the proper range, the weapon gains unlimited range for the remainder of the attack cycle
	Bool m_capableOfFollowingWaypoint;			///< determines if the weapon is capable of following a waypoint path.
	Bool m_isShowsAmmoPips;									///< shows ammo pips
	Int m_ammoBar;													///< Tiberium Project: WeaponAmmoBar, C&C4's ammunition bar
	Bool m_allowAttackGarrisonedBldgs;			///< allow attacks on garrisoned bldgs, even if estimated damage would be zero
	Bool m_playFXWhenStealthed;					///< Ignores rule about not playing FX when stealthed
	Int m_preAttackDelay;										///< doesn't attack until preAttack delay is finish (triggering detonation, aiming a snipe shot, etc.)
	Int m_maxPreAttackDelay;								///< Tiberium Project (R05): the most it takes, a range's ("Min:a Max:b"); else m_preAttackDelay
	Real m_continueAttackRange;							///< if nonzero: when you destroy something, look for a similar obj controlled by same player to attack (used mainly for mine-clearing)
	Real m_infantryInaccuracyDist;					///< When this weapon is used against infantry, it can randomly miss by as much as this distance.
	ObjectStatusTypes m_damageStatusType;		///< If our damage is Status damage, the status we apply
	UnsignedInt m_suspendFXDelay;						///< The fx can be suspended for any delay, in frames, then they will execute as normal
	Bool m_dieOnDetonate;

	mutable HistoricWeaponDamageList m_historicDamage;
	mutable UnsignedInt m_historicDamageTriggerId;
};

// ---------------------------------------------------------
class Weapon : public MemoryPoolObject,
							 public Snapshot
{
	friend class WeaponStore;

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( Weapon, "Weapon" )

private:

	// only our friend (WeaponStore) is allowed to use our ctor
	// Weapon(); -- nope, no default ctor anymore! (srj)
	Weapon(const Weapon& that);
	Weapon& operator=(const Weapon& that);

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

public:

//~Weapon();

	// return true if we auto-reloaded our clip after firing.
	Bool fireWeapon(const Object *source, Object *target, ObjectID* projectileID = nullptr);

	// return true if we auto-reloaded our clip after firing.
	Bool fireWeapon(const Object *source, const Coord3D* pos, ObjectID* projectileID = nullptr);

	void fireProjectileDetonationWeapon(const Object *source, Object *target, WeaponBonusConditionFlags extraBonusFlags, Bool inflictDamage = TRUE );

	void fireProjectileDetonationWeapon(const Object *source, const Coord3D* pos, WeaponBonusConditionFlags extraBonusFlags, Bool inflictDamage = TRUE );

	void preFireWeapon( const Object *source, const Object *victim );

	//Currently, this function was added to allow a script to force fire a weapon,
	//and immediately gain control of the weapon that was fired to give it special orders...
	Object* forceFireWeapon( const Object *source, const Coord3D *pos );
	Object* forceFireWeapon( const Object *source, Object *victim );	///< Tiberium Project: at an object, whatever the range

	/**
		return the estimate damage that would be done to the given target, taking bonuses, armor, etc
		into account. (this isn't guaranteed to be 100% accurate; it is intended to be used to
		decide which weapon should be used when a unit has multiple weapons.) Note that it DOES NOT
		take weapon range into account -- it ASSUMES that the victim is within range!
	*/
	Real estimateWeaponDamage(const Object *source, const Object *target)
	{
		return estimateWeaponDamage(source, target, nullptr);
	}

	Real estimateWeaponDamage(const Object *source, const Coord3D* pos)
	{
		return estimateWeaponDamage(source, nullptr, pos);
	}

	void onWeaponBonusChange(const Object *source);///< Our Object's weapon bonus changed, so we need to update to reflect that instead of waiting

	/** return true if the target is within attack range, false otherwise.
	*/
	Bool isWithinAttackRange(const Object *source, const Object *target) const;
	Bool isWithinAttackRange(const Object *source, const Coord3D* pos) const;

	Bool isTooClose(const Object *source, const Object *target) const;
	Bool isTooClose(const Object *source, const Coord3D *pos) const;

	Bool isGoalPosWithinAttackRange(const Object *source, const Coord3D* goalPos, const Object *target, const Coord3D* targetPos) const;

	//Used only by garrison contains that move objects around before doing the range check.
	//If target object is specified, we'll use his position, but if it's nullptr we will use the
	//target position passed in.
	//NOTE: This is not a user friendly function -- use with caution if at all! -- Kris
	Bool isSourceObjectWithGoalPositionWithinAttackRange(const Object *source, const Coord3D *goalPos, const Object *target, const Coord3D *targetPos) const;

	/**
		Compute a target position from which 'source' can target 'target'. Note that this doesn't
		guarantee that source can actually move to the location, it just guarantees that the
		target position is plausibly within attack range. returns TRUE if the source's current pos
		is already close enough (in which case that current pos is stuffed into the return arg).
	*/
	Bool computeApproachTarget(const Object *source, const Object *target, const Coord3D *pos, Real angleOffset, Coord3D& approachTargetPos) const;

	/**
		note that "load" makes the ammo instantly available, while "reload" keeps the weapon in the RELOADING
		state until the clip-reload-time is up. Normally you should use "load" only for newly-created
		units, who presumably come into existence with fully loaded weapons.
	*/
	void loadAmmoNow(const Object *source);
	void reloadAmmo(const Object *source);
	/// Tiberium Project @feature its clip reloaded over this many frames, not its ClipReloadTime (SAGE's ReloadSpecialPower
	/// WeaponReloadTime: C&C4's manual reload); a full clip, or a reload already due sooner, is left as it is
	void reloadIn(const Object *sourceObj, UnsignedInt frames);

	WeaponStatus getStatus() const;

	/// Some AI needs to know when the soonest I can possibly next shoot.  Bonuses have been figured into this number already.
	UnsignedInt getPossibleNextShotFrame() const { return m_whenWeCanFireAgain; }
	UnsignedInt getPreAttackFinishedFrame() const { return m_whenPreAttackFinished; }
	UnsignedInt getLastReloadStartedFrame() const { return m_whenLastReloadStarted; }
	Real getPercentReadyToFire() const;

	// do not ever use this unless you are weaponset.cpp
	void setPossibleNextShotFrame( UnsignedInt frameNum ) { m_whenWeCanFireAgain = frameNum; }
	void setPreAttackFinishedFrame( UnsignedInt frameNum ) { m_whenPreAttackFinished = frameNum; }
	void setLastReloadStartedFrame( UnsignedInt frameNum ) { m_whenLastReloadStarted = frameNum; }

	//Transfer the reload times and status from the passed in weapon.
	void transferNextShotStatsFrom( const Weapon &weapon );

	// we must pass the source object for these (and for ANY FUTURE ADDITIONS)
	// so that we can take the source's weapon bonuses, if any, into account.
	// Also note: you should RARELY need to call getAttackRange. If what you want is to
	// determine if you are within attack range, please call isWithinAttackRange instead.
	Real getAttackRange(const Object *source) const;

	// Returns the max distance between the centerpoints of source & victim	for victim to be in range.
	Real getAttackDistance(const Object *source, const Object *victim, const Coord3D* victimPos) const;

	void newProjectileFired( const Object *sourceObj, const Object *projectile, const Object *victimObj, const Coord3D *victimPos );///<I just made this projectile and may need to keep track of it

	Bool isLaser() const { return m_template->getLaserName().isNotEmpty(); }
	/// (Tiberium Project: laserTemplate, the weapon fired, whose laser it is: the one fired in this weapon's place with an
	/// upgrade, UpgradedWeapon; none: this weapon's)
	void createLaser( const Object *sourceObj, const Object *victimObj, const Coord3D *victimPos, const WeaponTemplate *laserTemplate = nullptr,
		const WeaponExtraLaser *extra = nullptr,	///< Tiberium Project: extra, one more beam of the weapon's (ExtraLaser)
		Bool atDetail = FALSE );	///< Tiberium Project (07.39): victimPos is the point on the target the shot goes for

	/// Tiberium Project @feature (07.39) the point on victim the weapon goes for, in the world, when it has one for it
	/// (ReAcquireDetailType)
	Bool getDetailPosition( const Object *victim, Coord3D *world ) const;

	const WeaponTemplate* getTemplate() const { return m_template; }
	WeaponSlotType getWeaponSlot() const { return m_wslot; }
	AsciiString getName() const { return m_template->getName(); }
	UnsignedInt getLastShotFrame() const { return m_lastFireFrame; }						///< frame a shot was last fired on
	/// Tiberium Project @feature whether the last shot is still firing on this frame (FiringDuration)
	Bool isStillFiring( UnsignedInt frame ) const
	{
		const UnsignedInt duration = m_template->getFiringDurationFrames();
		return duration > 0 && m_lastFireFrame > 0 && frame >= m_lastFireFrame && frame < m_lastFireFrame + duration;
	}
	// If we are "reloading", then m_ammoInClip is a lie.  It will say full.
	UnsignedInt getRemainingAmmo() const { return (getStatus() == RELOADING_CLIP) ? 0 : m_ammoInClip; }
	WeaponReloadType getReloadType() const { return m_template->getReloadType(); }
	Bool getAutoReloadsClip() const { return m_template->getAutoReloadsClip(); }
	Real getAimDelta() const { return m_template->getAimDelta(); }
	Real getScatterRadius() const { return m_template->getScatterRadius(); }
	Real getScatterTargetScalar() const { return m_template->getScatterTargetScalar(); }
	Int getAntiMask() const { return m_template->getAntiMask(); }
	Bool isCapableOfFollowingWaypoint() const { return m_template->isCapableOfFollowingWaypoint(); }
	Int getContinuousFireOneShotsNeeded() const { return m_template->getContinuousFireOneShotsNeeded(); }
	Int getContinuousFireTwoShotsNeeded() const { return m_template->getContinuousFireTwoShotsNeeded(); }
	UnsignedInt getContinuousFireCoastFrames() const { return m_template->getContinuousFireCoastFrames(); }
 	UnsignedInt getAutoReloadWhenIdleFrames() const { return m_template->getAutoReloadWhenIdleFrames(); }
	const AudioEventRTS& getFireSound() const { return m_template->getFireSound(); }
	UnsignedInt getFireSoundLoopTime() const { return m_template->getFireSoundLoopTime(); }
	DamageType getDamageType() const { return m_template->getDamageType(); }
	DeathType getDeathType() const { return m_template->getDeathType(); }
	Real getContinueAttackRange() const { return m_template->getContinueAttackRange(); }
	Bool isShowsAmmoPips() const { return m_template->isShowsAmmoPips(); }
	Int getClipSize() const { return m_template->getClipSize(); }
	// Contact weapons (like car bombs) need to basically collide with their target.
	Bool isContactWeapon() const { return m_template->isContactWeapon(); }

	Int getClipReloadTime(const Object *source) const;

	Real getPrimaryDamageRadius(const Object *source) const;

	Int getPreAttackDelay( const Object *source, const Object *victim ) const;

	Bool isDamageWeapon() const;

	Bool isPitchLimited() const { return m_pitchLimited; }
	Bool isWithinTargetPitch(const Object *source, const Object *victim) const;

	//Leech range functionality simply means this weapon has unlimited range temporarily. How it works is if the
	//weapon template has the LeechRangeWeapon set, it means that once the unit has closed to standard weapon range
	//it fires the weapon, and will be able to hit the target even if it moves out of range! The unit will simply
	//stand there. This functionality is used by hack attacks.
	void setLeechRangeActive( Bool active ) { m_leechWeaponRangeActive = active; }
	Bool hasLeechRange() const { return m_leechWeaponRangeActive; }

	void setMaxShotCount(Int maxShots) { m_maxShotCount = maxShots; }
	Int getMaxShotCount() const { return m_maxShotCount; }

	Bool isClearFiringLineOfSightTerrain(const Object* source, const Object* victim) const;
	Bool isClearFiringLineOfSightTerrain(const Object* source, const Coord3D& victimPos) const;

	Bool isClearGoalFiringLineOfSightTerrain(const Object* source, const Coord3D& goalPos, const Object* victim) const;
	Bool isClearGoalFiringLineOfSightTerrain(const Object* source, const Coord3D& goalPos, const Coord3D& victimPos) const;

	static void calcProjectileLaunchPosition(
		const Object* launcher,
		WeaponSlotType wslot,
		Int specificBarrelToUse,
		Matrix3D& worldTransform,
		Coord3D& worldPos
	);

	static void positionProjectileForLaunch(
		Object* projectile,
		const Object *launcher,
		WeaponSlotType wslot,
		Int specificBarrelToUse
	);

	/**
		special purpose call for jets in airfields: directly set the ammoinclip to a certain
		percentage full (note that percent=1.0 is full, NOT percent=100.0!). this will end up
		with status as READY_TO_FIRE or OUT_OF_AMMO, but never RELOADING_CLIP!
	*/
	void setClipPercentFull(Real percent, Bool allowReduction);
	UnsignedInt getSuspendFXFrame() const { return m_suspendFXFrame; }

protected:

	Weapon(const WeaponTemplate* tmpl, WeaponSlotType wslot);

	// return true if we auto-reloaded our clip after firing.
	Bool privateFireWeapon(
		const Object *sourceObj,
		Object *victimObj,
		const Coord3D* victimPos,
		Bool isProjectileDetonation,
		Bool ignoreRanges,
		WeaponBonusConditionFlags extraBonusFlags,
		ObjectID* projectileID,
		Bool inflictDamage
	);
	Real estimateWeaponDamage(const Object *sourceObj, const Object *victimObj, const Coord3D* victimPos);
	void reloadWithBonus(const Object *source, const WeaponBonus& bonus, Bool loadInstantly);

	void processRequestAssistance( const Object *requestingObject, Object *victimObject ); ///< Weapons can call for extra attacks from nearby objects

	void getFiringLineOfSightOrigin(const Object* source, Coord3D& origin) const;

	void computeBonus(const Object *source, WeaponBonusConditionFlags extraBonusFlags, WeaponBonus& bonus) const;

	void rebuildScatterTargets();

	/// Tiberium Project @feature (07.39) a new point on victim to go for, as SAGE's weapons pick one (ReAcquireDetailType)
	void acquireDetailPosition( const Object *source, const Object *victim );
	/// Tiberium Project @feature (07.39) the point picked before a shot, as its ReAcquireDetailType has it
	void prepareDetailPositionForShot( const Object *source, const Object *victim );
	/// Tiberium Project @feature (07.39) the point picked after a shot (clipEmptied: it was the clip's last)
	void detailPositionAfterShot( const Object *source, const Object *victim, Bool clipEmptied );


private:
	const WeaponTemplate*			m_template;									///< the kind of weapon this is
	WeaponSlotType						m_wslot;										///< are we primary, secondary, etc. weapon? (used for projectile placement on reload)
	mutable WeaponStatus			m_status;										///< weapon status
	UnsignedInt								m_ammoInClip;								///< how many shots left in current clip
	UnsignedInt								m_whenWeCanFireAgain;				///< the first frame the weapon can fire again
	UnsignedInt								m_whenPreAttackFinished;		///< the frame the pre attack will complete.
	UnsignedInt								m_whenLastReloadStarted;		///< the frame the current reload/between-shots began. (only valid if status is RELOADING_CLIP or BETWEEN_FIRING_SHOTS)
	UnsignedInt								m_lastFireFrame;						///< frame a shot was last fired on
	UnsignedInt								m_suspendFXFrame;						///< The fireFX can be suspended for any delay, in frames, then they will execute as normal
	ObjectID									m_projectileStreamID;				///< the object that is tracking our stream if we have one.  It can't go away without us.
	ObjectID									m_renewLaserID;							///< Tiberium Project: the laser the last shot made, which the next renews (RenewLaser)
	Int												m_maxShotCount;							///< used for limiting consecutive firing
	Int												m_curBarrel;								///< current barrel used for firing
	Int												m_numShotsForCurBarrel;			///< how many shots to fire from cur barrel before moving to next barrel
	std::vector<Int>					m_scatterTargetsUnused;			///< A running memory of which targets I've used, so I can shoot them all at random
	Bool											m_pitchLimited;
	Bool											m_leechWeaponRangeActive;		///< This weapon has unlimited range until attack state is aborted!
	// Tiberium Project @feature (07.39) the point on its target the weapon goes for (ReAcquireDetailType), in the target's
	// own frame (x along its facing, z up from its position), so it moves with the target
	ObjectID									m_detailVictimID;						///< the target it was picked on
	Coord3D										m_detailLocal;							///< the point, in that target's frame
	Bool											m_detailValid;							///< there is one
	Bool											m_detailPreShot;						///< picked as this shot's aim began (PRE_SHOT)

	// setter function for status that should not be used outside this class
	void setStatus( WeaponStatus status) { m_status = status; }
};

//-------------------------------------------------------------------------------------------------
/**
	The "store" used to hold all the WeaponTemplates in existence. This is usually used when creating
	an Object, but can be used at any time after that. (It is explicitly
	OK to swap an Object's Weapon out at any given time.)
*/
//-------------------------------------------------------------------------------------------------
class WeaponStore : public SubsystemInterface
{
	friend class WeaponTemplate;

public:

	WeaponStore();
	virtual ~WeaponStore() override;

	virtual void init() override { };
	virtual void postProcessLoad() override;
	virtual void reset() override;
	virtual void update() override;

	/**
		Find the WeaponTemplate with the given name. If no such WeaponTemplate exists, return null.
	*/
	const WeaponTemplate *findWeaponTemplate(const AsciiString& name) const;
	const WeaponTemplate *findWeaponTemplate(const char* name) const;
	const WeaponTemplate *findWeaponTemplateByNameKey( NameKeyType key ) const { return findWeaponTemplatePrivate( key ); }

	// this dynamically allocates a new Weapon, which is owned (and must be freed!) by the caller.
	Weapon* allocateNewWeapon(const WeaponTemplate *tmpl, WeaponSlotType wslot) const
	{
		return newInstance(Weapon)(tmpl, wslot);	// my, that was easy
	}

	void createAndFireTempWeapon(const WeaponTemplate* w, const Object *source, const Coord3D* pos);
	void createAndFireTempWeapon(const WeaponTemplate* w, const Object *source, Object *target);

	void handleProjectileDetonation( const WeaponTemplate* w, const Object *source, const Coord3D* pos, WeaponBonusConditionFlags extraBonusFlags, Bool inflictDamage = TRUE );

	static void parseWeaponTemplateDefinition(INI* ini);

	/// Tiberium Project @feature (15.12) a save's resume block (GameLogic::xferResume): the damage still to be dealt (no save
	/// kept it: a shot whose damage was on its way when the game was saved never landed in the loaded game), written, or read
	/// and held till resumePostProcess puts it back (putBack: TiberiumGameData ExactSaves)
	void xferResume( Xfer *xfer );
	void resumePostProcess( Bool putBack );

protected:

	WeaponTemplate *findWeaponTemplatePrivate( NameKeyType key ) const;

	WeaponTemplate *newWeaponTemplate( AsciiString name );
	WeaponTemplate *newOverride( WeaponTemplate *weaponTemplate );

	void deleteAllDelayedDamage();
	void resetWeaponTemplates();
	void setDelayedDamage(const WeaponTemplate *weapon, const Coord3D* pos, UnsignedInt whichFrame, ObjectID sourceID, ObjectID victimID, const WeaponBonus& bonus,
		const WeaponTemplate *hopOf = nullptr, ObjectID hopFromID = INVALID_ID, const Coord3D *hopFromPos = nullptr,
		Int sourcePlayerIndex = -1);	///< Tiberium Project: a chain hop of hopOf's, from hopFromID (or hopFromPos) to the victim; dealt as that player's once the source is gone (-1: as Zero Hour, by no one's)
	static void showHop(const WeaponTemplate *chain, const Object *owner, const Object *from, const Coord3D *fromPos, const Object *to);	///< Tiberium Project: its beam and effect
	/// Tiberium Project @feature the delayed damage of a weapon from a source on a victim called off (a damage over time
	/// started over)
	void cancelDelayedDamage(const WeaponTemplate *weapon, ObjectID sourceID, ObjectID victimID);

private:

	/**
		WeaponDelayedDamageInfo is a utility class used by the WeaponStore to keep track
		of what damage will need to be dealt in the future. It is never used for Projectile
		weaponry, but rather for weapons that do damage in the short-term future without
		instantiating full-fledged Objects as a bullet. (e.g., tank shells do this.)
	*/
	struct WeaponDelayedDamageInfo
	{
	public:
		const WeaponTemplate *m_delayedWeapon;			///< if delayed damage is pending, the weapon to deal the damage
		Coord3D m_delayDamagePos;										///< where to do the delay damage when it's time
		UnsignedInt m_delayDamageFrame;							///< frames we do the damage
		ObjectID m_delaySourceID;										///< who dealt the damage (by ID since it might be dead due to delay)
		ObjectID m_delayIntendedVictimID;						///< who the damage was intended for (or zero if no specific target)
		WeaponBonus m_bonus;												///< the weapon bonus to use
		const WeaponTemplate *m_hopOf;							///< Tiberium Project: a hop of this weapon's chain (its beam and effect)
		ObjectID m_hopFromID;												///< Tiberium Project: from what (the last hop's target)
		Coord3D m_hopFromPos;												///< Tiberium Project: or from where, when that is gone
		Int m_sourcePlayerIndex;										///< Tiberium Project: dealt as this player's once its source is gone (-1: none)
	};

	std::vector<WeaponTemplate*> m_weaponTemplateVector;

	// TheSuperHackers @performance IamInnocent 01/01/2026 - Now additionally stores the same weapon templates in a hash map to optimize lookups by name key
	typedef std::hash_map<NameKeyType, WeaponTemplate*, rts::hash<NameKeyType>, rts::equal_to<NameKeyType>/**/> WeaponTemplateMap;
	WeaponTemplateMap m_weaponTemplateHashMap;

	std::list<WeaponDelayedDamageInfo> m_weaponDDI;
	std::list<WeaponDelayedDamageInfo> m_resumeDDI;	///< Tiberium Project (15.12) a resume block's, as loaded
	Bool m_resumeLoaded;														///< Tiberium Project (15.12)
};

// EXTERNALS //////////////////////////////////////////////////////////////////////////////////////
extern WeaponStore *TheWeaponStore;
