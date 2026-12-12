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

// FILE: AIAbilityUseUpdate.h /////////////////////////////////////////////////////////////////////
// Tiberium Project @feature the skirmish AI's use of a unit's abilities (C&C4's AISpecialPower
// heuristics): for a computer player's unit, every ScanDelay each Power that is ready is used as its
// heuristic says: IN_COMBAT (a power on itself: a berserk, an armour-up) while it fights; AT_VICTIM (a
// power aimed at what it fights: an attack, a debuff, a purge); TOGGLE (a deploy) on while it
// fights, back off after CalmTime without a fight; TRANSFORM (a toggle that switches the unit's
// weapon set: the Thunderhead's flight, an anti-rocket mode) out of a fight, into whichever state's
// weapons can hit the nearest enemy that only one of them can. A human player's units are left alone.
// Tiberium Project @feature SUPER_WEAPON (a structure's superweapon: C&C4's Ion Cannon and Temple of
// Nod) at the spot among its enemies' things the skirmish AI finds worth most (Zero Hour's superweapon
// targeting), once the object's stored resource is at MinCharge percent (its charge: SAGE's
// UseWhenChargeIsAtLeast) and the spot is worth MinValue (SAGE's ValueRequired).
// Tiberium Project @feature (12.16) MINEFIELD (C&C4's mine layers: its AISpecialPowerInfo's InnerDistanceForMineLaying,
// OuterDistanceForMineLaying, DeployMinesAtCasterPosition): mines laid as the nearest enemy fighting unit on the ground
// comes within Outer of the unit and while it is still no nearer than Inner, where the unit stands (AtCaster) or where
// the enemy is; never while a builder of the AI's has building or repairing to do.
// Tiberium Project @feature (12.02) C&C4's other hints: SPEED_BOOST (a sprint, the Flame Tank's trail of flame: C&C4
// uses them as its units pull back) as the skirmish AI sends the unit back from a fight (fallBack: a fight it is
// losing, or its injured to what mends them), a toggle switched back once the unit stops or fights; MANUAL_RELOAD as a
// clip the power reloads (its TriggeringWeapon's, else any) is reloading slower than the power would, is out of rounds,
// or out of a fight is not full; BURROW (C&C4's TOGGLE_UNIT_BURROW and TOGGLE_STRUCTURE_BURROW: Nod's burrowing
// vehicles and defences) under the ground while the unit waits out of a fight, back up once an enemy its weapons can
// hit comes within their reach. TOGGLE's Reach (a unit with no weapons of its own: the Aftershock's Tiberium cloud) has
// an enemy within that distance count as a fight; Victim:No (C&C4's TOGGLE_AOE_ATTACK: the Focus Beam's armour-up, its
// gun off, its aura on) has that alone count, not what the unit fights; SelfDefense (C&C4's TOGGLE_DEFENSE_SELF_ONLY:
// the Kodiak's armour-up, its guns off) has it on while it loses that share of its health in 2 s and off once it loses
// under half that. A toggle's state is read from the unit (a toggle that turns itself back, or one forced back, is seen
// as it is). AREA (a unit with no weapons of its own, which never has a victim: C&C4's support aircraft, Kane's Wrath's
// Steel Talons repair APC): where most of those the power is for are within its radius (the power's cursor's) about a
// spot within the unit's sight: its allies in a fight (Allies:Yes) or its enemies, an enemy's structure
// (Structures:Yes); at least MinTargets of them; a power aimed at nothing about the unit itself. MOVEMENT (Kane's
// Wrath's SPECIAL_POWER_MOVEMENT: the Commando's jump jets, the Firehawk's stratofighter) on the unit's way somewhere
// farther than MinimumCutoff (Kane's Wrath's own), out of a fight: at the spot toward where it goes, at most Range away
// (0: there). DIG_IN (Kane's Wrath's dig-in, its SPECIAL_POWER_BASIC_SELF_BUFF on a power that makes something and gets
// in it: a rifle squad's foxhole): in a fight it holds (its stance guard or hold position: the skirmish AI's defenders
// and node takers), not on the move, its whole squad at once, so its soldiers share one; out again once no enemy has
// been within its weapons' reach for 10 s (the skirmish AI asks, checkFoxhole: a unit inside a building is not
// updated), as the AI cannot order a squad out of it. ANTI_MISSILE (C&C4's TOGGLE_WEAPON on a toggle whose state
// shoots missiles down: the Paladin's anti-rocket mode, its point defence) toggles on while an enemy missile flies
// within Reach, back off once none has for CalmTime.
// Tiberium Project @feature (12.02) SPOTTER (Kane's Wrath's SPECIAL_POWER_SPECIFIC_UNIT, its SpecialPowerRadius as Radius: the
// Juggernaut's bombard through a sniper team, the mobile artillery's through a Shadow team's beacon, the Beam Cannon's beam
// reflected off a Venom): at an enemy within Radius of a spotter of its own (the ability's Spotter, or its beam's reflectors)
// that the unit does not see itself, while it does not fight; a spot's worth what stands within the power's radius, an
// object what it costs. CHARGE (the Beam Cannon charging an Obelisk of Light: no hint in Kane's Wrath's data): a defence of
// its own the ability may be aimed at (AllowedTarget), in a fight within the unit's sight, while the unit does not fight;
// given up once that defence's fight has been over for CalmTime. COMMANDEER (Kane's Wrath's Avatar taking a vehicle of its
// own over for its weapon, its SPECIAL_POWER_BASIC_SELF_BUFF): out of a fight, the nearest of its own vehicles within its
// sight that the ability takes (TargetUpgrade: one whose upgrade it lacks), not one in a fight. DECOY (Kane's Wrath's Venom's
// signature generator, no hint in its data: RadarHackSpecialPower's false returns on its enemies' radar): as it attacks, not
// again while they last. GLIDE (Kane's Wrath's Shadows' gliders, on the take-off's toggle; the project's own rule: Kane's
// Wrath's AI names only the landing, SPECIAL_POWER_MOVEMENT at the squad's goal from any distance, and how its engine gets
// a squad up is not in its data): its whole squad up together, out of a fight with no enemy in sight, for a trip farther
// than MinimumCutoff (where the glide's speed pays for its take-off and landing); up, down at its goal (it flies there and
// lands, the landing's own approach), or at once where it is when it has stopped or an enemy comes into sight.
// Tiberium Project @feature (12.02) TRAP (Kane's Wrath's saboteur's booby trap, its hint the capture's: the project's own rule
// for where): out of a fight and idle, on the nearest building within Range (1500) no side of its own holds that the trap
// takes (a tech building, an empty one to garrison; not a bridge or a husk), untrapped, with no armed enemy unit within 600.
// CAPTURE (Power = None: C&C4's and Kane's Wrath's engineers and saboteurs, their right-clicked capture): out of a fight
// and idle, into the nearest within Range (1500) that an engineer's way in (EngineerContain) lets it into now: a husk,
// anyone's (Husks), a building no side of its own holds (Structures), with no armed enemy within 450 of it. What TRAP or
// CAPTURE went to and is idle short of is not chosen again (the last four remembered); one errand at a time. LOAD (Power
// = None: C&C4's transports whose riders fire from them, the Reckoner): idle, out of a fight and not deployed, its side's
// idle infantry within Range (300) called in, as many as it has room for, not those with an errand of their own.
// TOGGLE's Passengers (C&C4's CONTAINED_UNIT_RANGE deploy: the Reckoner, whose fake weapon deals nothing) has its riders'
// fight count: one at a victim, or an enemy within that percent of their weapons' widest reach; back off once calm or
// empty. REPAIR (Kane's Wrath's Steel Talons repair APC's drone, no hint in its data): at the most hurt of its side's
// vehicles within Range (its sight) under 75% of its health, kept on it until it is back above 95%.
//
//   Behavior = AIAbilityUseUpdate ModuleTag_AIAbilities
//     Power = C4SP_SpecialPower_GDIAircraftQBezerkAbility IN_COMBAT
//     Power = C4SP_SpecialPower_NODVehicleMToggleDeploy TOGGLE
//     Power = C4SP_SpecialPowerTemplate_GDIStructureJSuperweapon SUPER_WEAPON MinCharge:100 MinValue:1200
//     Power = C4SP_SpecialPower_NodLayMines MINEFIELD Inner:408 Outer:816 AtCaster:Yes
//     Power = C4SP_SpecialPower_GDIDefenseInfantry_Sprint SPEED_BOOST
//     Power = C4SP_SpecialPower_GDIManualReload MANUAL_RELOAD
//     Power = C4SP_SpecialPower_BurrowVehicle BURROW
//     Power = C4SP_SpecialPower_NODVehicleAFDeploy TOGGLE Reach:180
//     Power = C4SP_SpecialPower_GDIStructureGToggleEMP TOGGLE Reach:120 Victim:No
//     Power = C4SP_SpecialPower_GDIAircraftFArmorUp TOGGLE SelfDefense:0.1
//     Power = C4SP_SpecialPower_NODAircraftJPurgeBuffs AREA MinTargets:1
//     Power = KWSP_SpecialPower_GDICommandoJumpJet_Dispatch MOVEMENT MinimumCutoff:272 Range:408
//     Power = KWSP_SpecialPowerInfantryDigInTrigger DIG_IN
//     Power = C4SP_SpecialPower_AntiRocketMode ANTI_MISSILE Reach:544
//     Power = KWSP_SpecialPower_SpotTargetBombard SPOTTER Radius:510
//     Power = KWSP_SpecialPower_ChargeDefensesTrigger CHARGE
//     Power = KWSP_SpecialPower_AvatarCommandeerGetInRange COMMANDEER
//     Power = KWSP_NODSignatureGenerator DECOY
//     Power = KWSP_SpecialPower_GliderLiftOffDispatch GLIDE MinimumCutoff:769
//     Power = None CAPTURE Husks:Yes Structures:Yes
//     Power = KWSP_SpecialPower_PlaceBoobyTrapDispatch TRAP
//     Power = None LOAD
//     Power = C4SP_SpecialPower_NODVehicleMToggleDeploy TOGGLE Passengers:80
//     Power = KWSP_SpecialPower_TargetedRepairVehicle REPAIR
//   End
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/INI.h"
#include "GameLogic/Module/UpdateModule.h"

class SpecialPowerTemplate;

enum AIAbilityHeuristic CPP_11(: Int)
{
	AI_ABILITY_IN_COMBAT = 0,
	AI_ABILITY_AT_VICTIM,
	AI_ABILITY_TOGGLE,
	AI_ABILITY_TRANSFORM,	///< Tiberium Project @feature the state whose weapons suit what is near
	AI_ABILITY_SUPER_WEAPON,	///< Tiberium Project @feature the spot worth most among its enemies' things
	AI_ABILITY_MINEFIELD,		///< Tiberium Project @feature (12.16) mines laid where an enemy comes
	AI_ABILITY_SPEED_BOOST,		///< Tiberium Project @feature (12.02) as it is sent back from a fight
	AI_ABILITY_MANUAL_RELOAD,	///< Tiberium Project @feature (12.02) a clip reloaded sooner than it would be
	AI_ABILITY_BURROW,			///< Tiberium Project @feature (12.02) under the ground while it waits, up to fight
	AI_ABILITY_AREA,				///< Tiberium Project @feature (12.02) where most of those it is for are, for a unit with no weapons
	AI_ABILITY_MOVEMENT,		///< Tiberium Project @feature (12.02) on its way, toward where it goes (Kane's Wrath's MOVEMENT)
	AI_ABILITY_DIG_IN,			///< Tiberium Project @feature (12.02) dug in for a fight it holds, out once calm (Kane's Wrath's dig-in)
	AI_ABILITY_ANTI_MISSILE,	///< Tiberium Project @feature (12.02) on while enemy missiles fly near (C&C4's anti-rocket mode)
	AI_ABILITY_SPOTTER,			///< Tiberium Project @feature (12.02) at an enemy a spotter of its own sees (Kane's Wrath's SPECIFIC_UNIT)
	AI_ABILITY_CHARGE,			///< Tiberium Project @feature (12.02) a defence of its own in a fight charged (the Beam Cannon's)
	AI_ABILITY_COMMANDEER,	///< Tiberium Project @feature (12.02) a vehicle of its own taken over for its weapon (the Avatar's)
	AI_ABILITY_DECOY,				///< Tiberium Project @feature (12.02) false returns on the enemy's radar as it attacks (the Venom's)
	AI_ABILITY_GLIDE,				///< Tiberium Project @feature (12.02) up for a long trip, down at its goal (Kane's Wrath's Shadows' gliders)
	AI_ABILITY_TRAP,				///< Tiberium Project @feature (12.02) a building no side of its own holds booby-trapped, out of a fight (Kane's Wrath's saboteur)
	AI_ABILITY_CAPTURE,			///< Tiberium Project @feature (12.02) an engineer into what it may take (a husk raised anew, a building taken), out of a fight
	AI_ABILITY_LOAD,				///< Tiberium Project @feature (12.02) a transport its riders fire from: its side's idle infantry near it called in, out of a fight
	AI_ABILITY_REPAIR,			///< Tiberium Project @feature (12.02) a repair sent to the most hurt of its side's vehicles near it (Kane's Wrath's repair APC's drone)
	AI_ABILITY_HEURISTIC_COUNT
};

//-------------------------------------------------------------------------------------------------
class AIAbilityUseUpdateModuleData : public UpdateModuleData
{
public:
	struct Power
	{
		const SpecialPowerTemplate *power;
		AIAbilityHeuristic heuristic;
		Int minCharge;		///< Tiberium Project: percent of the object's stored resource (0: any)
		Int minValue;			///< Tiberium Project: SUPER_WEAPON: what the spot must be worth
		Real innerDistance;		///< Tiberium Project (12.16): MINEFIELD: an enemy nearer than this is too near
		Real outerDistance;		///< ... and one farther than this too far
		Bool atCaster;				///< ... the mines where the unit stands, else where the enemy is
		Real reach;					///< Tiberium Project (12.02): TOGGLE: an enemy this near counts as a fight (0: its weapons' own)
		Bool victim;				///< ... what the unit fights counts as a fight (Victim:No: only an enemy within reach)
		Real hurt;					///< ... on while it loses this share of its health in 2 s, off under half that (0: by its fights)
		Bool allies;				///< Tiberium Project (12.02): AREA: for its allies in a fight, else its enemies
		Bool structures;		///< ... for an enemy's structures
		Int minTargets;			///< ... at least this many within the power's radius
		Real minDistance;		///< Tiberium Project (12.02): MOVEMENT, GLIDE: only on the way somewhere farther than this
		Real range;					///< ... the spot at most this far toward it (0: there); TRAP, CAPTURE: how far it looks (0: 1500);
												///< LOAD: how near its riders must be (0: 300); REPAIR: how far it looks (0: its sight)
		Real radius;				///< Tiberium Project (12.02): SPOTTER: an enemy this near a spotter (0: the ability's reach)
		Bool husks;					///< Tiberium Project (12.02): CAPTURE: husks (Structures: buildings too)
		Int passengers;			///< Tiberium Project (12.02): TOGGLE: a fight is its riders' (one fighting, an enemy within this percent of their reach)
	};
	std::vector<Power> m_powers;
	UnsignedInt m_scanDelay;		///< frames between looks
	UnsignedInt m_calmTime;			///< frames without a fight before a toggle goes back

	AIAbilityUseUpdateModuleData()
	{
		m_scanDelay = LOGICFRAMES_PER_SECOND;
		m_calmTime = 5 * LOGICFRAMES_PER_SECOND;
	}

	static void parsePower( INI *ini, void *instance, void *store, const void *userData );
	static void buildFieldParse( MultiIniFieldParse& p );
};

//-------------------------------------------------------------------------------------------------
class AIAbilityUseUpdate : public UpdateModule
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( AIAbilityUseUpdate, "AIAbilityUseUpdate" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( AIAbilityUseUpdate, AIAbilityUseUpdateModuleData )

public:

	AIAbilityUseUpdate( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual UpdateSleepTime update() override;

	/// Tiberium Project @feature (12.02) the skirmish AI sends the object back from a fight: its SPEED_BOOST powers used
	static void fallBack( Object *obj );

	/// Tiberium Project @feature (12.02) DIG_IN: its squad dug in together, on this frame
	void noteDugIn( UnsignedInt frame ) { m_dugFrame = frame; m_dugInto = INVALID_ID; }
	/// Tiberium Project @feature (12.02) DIG_IN: those that dug into the building out again once calm (the skirmish AI's)
	static void checkFoxhole( Object *hole );
	/// Tiberium Project @feature (12.02) whether it has an errand of its own (an engineer's CAPTURE, a saboteur's TRAP): not one a
	/// transport calls in (LOAD)
	Bool hasErrand() const;
	/// Tiberium Project @feature (12.02) GLIDE: its squad took off for a trip to there (its own goal then)
	void noteGlideGoal( const Coord3D &goal ) { m_glideGoal = goal; m_hasGlideGoal = TRUE; }

private:

	void boost();
	void capture( const AIAbilityUseUpdateModuleData::Power &power, AIUpdateInterface *ai, Bool fighting, UnsignedInt now );
	void load( const AIAbilityUseUpdateModuleData::Power &power, AIUpdateInterface *ai, Bool fighting, UnsignedInt now );
	void refuse( ObjectID id );

	UnsignedInt m_lastFightFrame;
	UnsignedInt m_toggledMask;		///< the TOGGLE powers it has switched on (bit per Power)
	UnsignedInt m_hurtFrom;			///< Tiberium Project (12.02): SelfDefense: when its 2 s began (0: not yet)
	Real m_hurtHealth;					///< ... its health then
	Real m_hurtLost;						///< ... the share of its health it lost over the last 2 s measured
	UnsignedInt m_dugFrame;			///< Tiberium Project (12.02): DIG_IN: when it dug in (0: not since it came out)
	ObjectID m_dugInto;					///< ... what it got into then (INVALID_ID: not yet seen)
	UnsignedInt m_chargeFightFrame;	///< Tiberium Project (12.02): CHARGE: when the defence it charges last fought
	Coord3D m_glideGoal;				///< Tiberium Project (12.02): GLIDE: where it took off for (its take-off ends its move)
	Bool m_hasGlideGoal;
	ObjectID m_trapTarget;			///< Tiberium Project (12.02): TRAP: the building it went to trap (INVALID_ID: none under way)
	ObjectID m_captureTarget;		///< Tiberium Project (12.02): CAPTURE: what it went to get into (INVALID_ID: none under way)
	ObjectID m_refused[4];			///< ... what it went to and could not reach (TRAP's, CAPTURE's): not chosen again
	Int m_refusedNext;					///< ... where in that ring the next goes
	ObjectID m_repairTarget;		///< Tiberium Project (12.02): REPAIR: the vehicle it last sent its repair to

};
