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

// ModelState.h
// Basic data types needed for the game engine. This is an extension of BaseType.h.
// Author: Michael S. Booth, April 2001

#pragma once

#include "Common/INI.h"
#include "Common/BitFlags.h"
#include "Common/BitFlagsIO.h"

//-------------------------------------------------------------------------------------------------

/**
	THE PROBLEM
	-----------

	-- there are lots of different states. (consider that structures can be: day/night, snow/nosnow,
	powered/not, garrisoned/empty, damaged/not... you do the math.)

	-- some states are mutually exclusive (idle vs. moving), others are not (snow/nosnow, day/night).
	generally, humanoid units have mostly the former, while structure units have mostly the latter.
	The current ModelState system really only supports the mutually-exclusive states well.

	-- we'd rather not have to specify every state in the INI files, BUT we do want to be able
	to intelligently choose the best model for a given state, whether or not a "real" state exists for it.

	-- it would be desirable to have a unified way of representing "ModelState" so that we don't
	have multiple similar-yet-different systems.

	YUCK, WHAT NOW
	--------------

	Let's represent the Model State with two distinct pieces:

	-- an "ActionState" piece, representing the mutually-exclusive states, which are almost
		always an action of some sort

	-- and a "ConditionState" piece, which is a set of bitflags to indicate the static "condition"
		of the model.

	Note that these are usually set independently in code, but they are lumped together in order to
	determine the actual model to be used.

	(Let's require all objects would be required to have an "Idle" ActionState, which is the
	normal, just-sitting there condition.)

	From a code point of view, this becomes an issue of requesting a certain state, and
	finding the best-fit match for it. So, what are the rules for finding a good match?

	-- Action states must match exactly. If the desired action state is not found, then the
	IDLE state is substituted (but this should generally be considered an error condition).

	-- Condition states choose the match with the closest match among the "Condition" bits in the
	INI file, based on satisfying the most of the "required" conditions and the fewest of the
	"forbidden" conditions.

*/

#define NUM_MODELCONDITION_DOOR_STATES 4

//-------------------------------------------------------------------------------------------------
// IMPORTANT NOTE: you should endeavor to set up states such that the most "normal"
// state is defined by the bit being off. That is, the typical "normal" condition
// has all condition flags set to zero.
enum ModelConditionFlagType CPP_11(: Int)
{
	MODELCONDITION_INVALID = -1,

//
// Note: these values are saved in save files, so you MUST NOT REMOVE OR CHANGE
// existing values!
//
	MODELCONDITION_TOPPLED,
	MODELCONDITION_FRONTCRUSHED,
	MODELCONDITION_BACKCRUSHED,
	MODELCONDITION_DAMAGED,
	MODELCONDITION_REALLY_DAMAGED,
	MODELCONDITION_RUBBLE,
	MODELCONDITION_SPECIAL_DAMAGED,
	MODELCONDITION_NIGHT,
	MODELCONDITION_SNOW,
	MODELCONDITION_PARACHUTING,
	MODELCONDITION_GARRISONED,
	MODELCONDITION_ENEMYNEAR,
	MODELCONDITION_WEAPONSET_VETERAN,
	MODELCONDITION_WEAPONSET_ELITE,
	MODELCONDITION_WEAPONSET_HERO,
	MODELCONDITION_WEAPONSET_CRATEUPGRADE_ONE,
	MODELCONDITION_WEAPONSET_CRATEUPGRADE_TWO,
	MODELCONDITION_WEAPONSET_PLAYER_UPGRADE,
	MODELCONDITION_DOOR_1_OPENING,
	MODELCONDITION_DOOR_1_CLOSING,
	MODELCONDITION_DOOR_1_WAITING_OPEN,
	MODELCONDITION_DOOR_1_WAITING_TO_CLOSE,
	MODELCONDITION_DOOR_2_OPENING,
	MODELCONDITION_DOOR_2_CLOSING,
	MODELCONDITION_DOOR_2_WAITING_OPEN,
	MODELCONDITION_DOOR_2_WAITING_TO_CLOSE,
	MODELCONDITION_DOOR_3_OPENING,
	MODELCONDITION_DOOR_3_CLOSING,
	MODELCONDITION_DOOR_3_WAITING_OPEN,
	MODELCONDITION_DOOR_3_WAITING_TO_CLOSE,
	MODELCONDITION_DOOR_4_OPENING,
	MODELCONDITION_DOOR_4_CLOSING,
	MODELCONDITION_DOOR_4_WAITING_OPEN,
	MODELCONDITION_DOOR_4_WAITING_TO_CLOSE,
	MODELCONDITION_ATTACKING,		//Simply set when a unit is fighting -- terrorist moving with a target will flail arms like a psycho.
	MODELCONDITION_PREATTACK_A,		//Use for pre-attack animations (like aiming, pulling out a knife, or detonating explosives).
	MODELCONDITION_FIRING_A,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_A,
	MODELCONDITION_RELOADING_A,
	MODELCONDITION_PREATTACK_B,		//Use for pre-attack animations (like aiming, pulling out a knife, or detonating explosives).
	MODELCONDITION_FIRING_B,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_B,
	MODELCONDITION_RELOADING_B,
	MODELCONDITION_PREATTACK_C,		//Use for pre-attack animations (like aiming, pulling out a knife, or detonating explosives).
	MODELCONDITION_FIRING_C,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_C,
	MODELCONDITION_RELOADING_C,
	MODELCONDITION_TURRET_ROTATE,
	MODELCONDITION_POST_COLLAPSE,
	MODELCONDITION_MOVING,
	MODELCONDITION_DYING,
	MODELCONDITION_AWAITING_CONSTRUCTION,
	MODELCONDITION_PARTIALLY_CONSTRUCTED,
	MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED,
	MODELCONDITION_PRONE,
	MODELCONDITION_FREEFALL,
	MODELCONDITION_ACTIVELY_CONSTRUCTING,
	MODELCONDITION_CONSTRUCTION_COMPLETE,
	MODELCONDITION_RADAR_EXTENDING,
	MODELCONDITION_RADAR_UPGRADED,
	MODELCONDITION_PANICKING,	// yes, it's spelled with a "k". look it up.
	MODELCONDITION_AFLAME,
	MODELCONDITION_SMOLDERING,
	MODELCONDITION_BURNED,
	MODELCONDITION_DOCKING,						///< This encloses the whole time you are Entering, Actioning, and Exiting a dock
	MODELCONDITION_DOCKING_BEGINNING,	///< From Enter to Action
	MODELCONDITION_DOCKING_ACTIVE,		///< From Action to Exit
	MODELCONDITION_DOCKING_ENDING,		///< Exit all the way to next enter (use only animations that end with this)
	MODELCONDITION_CARRYING,
	MODELCONDITION_FLOODED,
	MODELCONDITION_LOADED,				// loaded woot! ... like a transport is loaded
	MODELCONDITION_JETAFTERBURNER,// shows "flames" for extra motive force (eg, when taking off)
	MODELCONDITION_JETEXHAUST,		// shows "exhaust" for motive force
	MODELCONDITION_PACKING,				// packs an object
	MODELCONDITION_UNPACKING,			// unpacks an object
	MODELCONDITION_DEPLOYED,			// a deployed object state
	MODELCONDITION_OVER_WATER,		// Units that can go over water want cool effects for doing so
	MODELCONDITION_POWER_PLANT_UPGRADED,	// to show special control rods on the cold fusion plant
	MODELCONDITION_CLIMBING,	//For units climbing up or down cliffs.
	MODELCONDITION_SOLD,					// object is being sold
#ifdef ALLOW_SURRENDER
	MODELCONDITION_SURRENDER,			//When units surrender...
#endif
	MODELCONDITION_RAPPELLING,
	MODELCONDITION_ARMED,					// armed like a mine or bomb is armed (not like a human is armed)
	MODELCONDITION_POWER_PLANT_UPGRADING,	// while special control rods on the cold fusion plant are extending

	//Special model conditions work as following:
	//Something turns it on... but a timer in the object will turn them off after a given
	//amount of time. If you add any more special animations, then you'll need to add the
	//code to turn off the state.
	MODELCONDITION_SPECIAL_CHEERING,	//When units do a victory cheer (or player initiated cheer).

	MODELCONDITION_CONTINUOUS_FIRE_SLOW,
	MODELCONDITION_CONTINUOUS_FIRE_MEAN,
	MODELCONDITION_CONTINUOUS_FIRE_FAST,

	MODELCONDITION_RAISING_FLAG,
	MODELCONDITION_CAPTURED,

	MODELCONDITION_EXPLODED_FLAILING,
	MODELCONDITION_EXPLODED_BOUNCING,
	MODELCONDITION_SPLATTED,

	// this is an easier-to-use variant on the whole FIRING_A deal...
	// these bits are set if firing, reloading, between shots, or preattack.
	MODELCONDITION_USING_WEAPON_A,
	MODELCONDITION_USING_WEAPON_B,
	MODELCONDITION_USING_WEAPON_C,

	MODELCONDITION_PREORDER,

	MODELCONDITION_CENTER_TO_LEFT,
	MODELCONDITION_LEFT_TO_CENTER,
	MODELCONDITION_CENTER_TO_RIGHT,
	MODELCONDITION_RIGHT_TO_CENTER,

	MODELCONDITION_RIDER1,	//Added these for different riders
	MODELCONDITION_RIDER2,
	MODELCONDITION_RIDER3,
	MODELCONDITION_RIDER4,
	MODELCONDITION_RIDER5,
	MODELCONDITION_RIDER6,
	MODELCONDITION_RIDER7,
	MODELCONDITION_RIDER8,

	MODELCONDITION_STUNNED_FLAILING, // Daniel Teh's idea, added by Lorenzen, 5/28/03
	MODELCONDITION_STUNNED,
	MODELCONDITION_SECOND_LIFE,
	MODELCONDITION_JAMMED,	///< Jammed as in missile jammed by ECM
	MODELCONDITION_ARMORSET_CRATEUPGRADE_ONE,
	MODELCONDITION_ARMORSET_CRATEUPGRADE_TWO,

	MODELCONDITION_USER_1,		///< Wildcard flag to use with upgrade modules or other random little things
	MODELCONDITION_USER_2,

	MODELCONDITION_DISGUISED,

	// Tiberium Project @feature SAGE 2's death variants: which death a slow death plays (C&C4 and
	// Red Alert 3 pick their death animations by these, set by the death that was chosen)
	MODELCONDITION_DEATH_1,
	MODELCONDITION_DEATH_2,
	MODELCONDITION_DEATH_3,
	MODELCONDITION_DEATH_4,

	// Tiberium Project @feature SAGE 2's Crawler transitions: an object that replaced another
	// (ReplaceSelfUpdate) shows the first stage of its arrival, then the second
	MODELCONDITION_CRAWLER_TRANSITION_1,
	MODELCONDITION_CRAWLER_TRANSITION_2,

	// Tiberium Project @feature SAGE 2's states the C&C4 units' animations are chosen by:
	MODELCONDITION_SELECTED,					///< the local player has it selected (shown by the client only, never seen by the logic)
	MODELCONDITION_AFFECTED_BY_EMP,				///< disabled by an EMP
	MODELCONDITION_UNDERPOWERED,				///< disabled for want of power
	MODELCONDITION_AIM_HIGH,					///< attacking something in the air
	MODELCONDITION_COMING_OUT_OF_FACTORY,		///< following its way out of the building that made it
	MODELCONDITION_BURROWING,					///< burrowed (a toggle ability's second state)
	MODELCONDITION_BURROWING_TRANSITION_ENTER,	///< burrowing into the ground
	MODELCONDITION_BURROWING_TRANSITION_EXIT,	///< coming back up
	MODELCONDITION_USER_3,						///< more wildcards, for abilities
	MODELCONDITION_USER_4,
	MODELCONDITION_USER_5,
	MODELCONDITION_USER_6,
	// Tiberium Project @feature the further weapon slots' states (D to H: QUATERNARY to OCTONARY)
	MODELCONDITION_PREATTACK_D,
	MODELCONDITION_FIRING_D,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_D,
	MODELCONDITION_RELOADING_D,
	MODELCONDITION_USING_WEAPON_D,
	MODELCONDITION_PREATTACK_E,
	MODELCONDITION_FIRING_E,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_E,
	MODELCONDITION_RELOADING_E,
	MODELCONDITION_USING_WEAPON_E,
	MODELCONDITION_PREATTACK_F,
	MODELCONDITION_FIRING_F,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_F,
	MODELCONDITION_RELOADING_F,
	MODELCONDITION_USING_WEAPON_F,
	MODELCONDITION_PREATTACK_G,
	MODELCONDITION_FIRING_G,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_G,
	MODELCONDITION_RELOADING_G,
	MODELCONDITION_USING_WEAPON_G,
	MODELCONDITION_PREATTACK_H,
	MODELCONDITION_FIRING_H,
	MODELCONDITION_BETWEEN_FIRING_SHOTS_H,
	MODELCONDITION_RELOADING_H,
	MODELCONDITION_USING_WEAPON_H,
	// Tiberium Project @feature SAGE 2's harvest states: a harvester docking at a supply source (a
	// Tiberium crystal) lowers its scoop (HARVEST_PREPARATION), then gathers (HARVEST_ACTION); its
	// unloading at a refinery is docking only
	MODELCONDITION_HARVEST_PREPARATION,
	MODELCONDITION_HARVEST_ACTION,
	// Tiberium Project @feature SAGE 2's leap states: a unit that flies itself to a spot (C&C4's jump jets,
	// FireWeaponAbilityUpdate's leap) is a THROWN_PROJECTILE in the air and ABOUT_TO_HIT just before it
	// lands (its landing sound); a cliff jump takes off, flies and lands in the CLIFF_TRANSITION states
	MODELCONDITION_THROWN_PROJECTILE,
	MODELCONDITION_CLIFF_TRANSITION_STARTUP,
	MODELCONDITION_CLIFF_TRANSITION_MID,
	MODELCONDITION_CLIFF_TRANSITION_LAND,
	MODELCONDITION_ABOUT_TO_HIT,
	// Tiberium Project @feature SAGE 2's shield sphere is up (ShieldSphereUpdate): C&C4's Crawlers and
	// structures show their dome
	MODELCONDITION_SPHERE_MODULE_ACTIVE,
	// Tiberium Project @feature SAGE's special power states: a power ready to use (MonitorSpecialPowerTimerUpdate:
	// Kane's Wrath's superweapons raise their missile or emitter), and the special weapon an ability is firing
	// (FireWeaponAbilityUpdate's WhichSpecialWeapon: the Temple of Nod's launch)
	MODELCONDITION_SPECIALPOWER1_READY,
	MODELCONDITION_SPECIALPOWER2_READY,
	MODELCONDITION_SPECIALPOWER3_READY,
	MODELCONDITION_SPECIAL_WEAPON_ONE,
	MODELCONDITION_SPECIAL_WEAPON_TWO,
	MODELCONDITION_SPECIAL_WEAPON_THREE,
	// Tiberium Project @feature SAGE 2's last two wildcards: C&C4's Ion Cannon fully charged
	// (StoredResourceUpdate's ConditionFull), the Crawlers' advanced shield dome
	MODELCONDITION_USER_7,
	MODELCONDITION_USER_8,
	// Tiberium Project @feature SAGE's cover state: an infantryman crouched by a structure (Kane's Wrath's
	// FindCoverBehavior, its cover modifier's ModelConditionsSet)
	MODELCONDITION_COVER,
	// Tiberium Project @feature (10.22) the conditions C&C4's attribute modifiers set that its draws show: the Crawlers'
	// Enhanced Repair (USER_9: their wider repair ring), the Dodge aura's boost, the stealth field's upgrade
	MODELCONDITION_USER_9,
	MODELCONDITION_DODGE_BOOST,
	MODELCONDITION_STEALTH_FIELD_ACTIVE,
//
// Note: these values are saved in save files, so you MUST NOT REMOVE OR CHANGE
// existing values!
//

	MODELCONDITION_COUNT,
	MODELCONDITION_FIRST = 0,
};

//-------------------------------------------------------------------------------------------------

typedef BitFlags<MODELCONDITION_COUNT, struct ModelConditionFlagsTag> ModelConditionFlags;

#define MAKE_MODELCONDITION_MASK(k) ModelConditionFlags(ModelConditionFlags::kInit, (k))
#define MAKE_MODELCONDITION_MASK2(k,a) ModelConditionFlags(ModelConditionFlags::kInit, (k), (a))
#define MAKE_MODELCONDITION_MASK3(k,a,b) ModelConditionFlags(ModelConditionFlags::kInit, (k), (a), (b))
#define MAKE_MODELCONDITION_MASK4(k,a,b,c) ModelConditionFlags(ModelConditionFlags::kInit, (k), (a), (b), (c))
#define MAKE_MODELCONDITION_MASK5(k,a,b,c,d) ModelConditionFlags(ModelConditionFlags::kInit, (k), (a), (b), (c), (d))

//-------------------------------------------------------------------------------------------------

//-------------------------------------------------------------------------------------------------

//-------------------------------------------------------------------------------------------------
