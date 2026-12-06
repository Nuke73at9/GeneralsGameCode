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

// FILE: SquadReinforceUpdate.h ///////////////////////////////////////////////////////////////////
// Tiberium Project @feature squad reinforcement (03.01): a structure (a barracks, an armory, ...) that brings back the
// dead of its player's squads (SquadUpdate) standing by it, a soldier at a time, each paid for when it comes. SAGE
// has the parts of it unused in Kane's Wrath's data (ReplenishUnitsBehavior: a radius, no replenishing with an enemy
// near, an effect on each unit, upgrade-gated; AutoHealBehavior's RespawnNearbyHordeMembers); the rules here are the
// project's own (research R23).
//
// A third of a second at a time it looks at the squads within ReinforceRadius (from its edge to the squad's middle),
// those of its own player (and its allies' with AllowAllies) whose side it serves (SquadSides; none listed: its own)
// and kind (SquadKindOf), that are short of soldiers and may be reinforced (their Reinforceable). A squad is held by
// one structure at a time (two near it never reinforce it faster), the ones it already holds before others, the rest
// by object ID, up to MaxSquads. A squad whose soldiers are all inside this structure (an armory that heals them) is
// served too, its new soldiers put in with them while there is room. While it holds a squad, the next soldier's time
// runs (the squad's ReinforceTime, else this one's, times TimePercent), paused, not lost, while:
//   - the structure lacks RequiredUpgrade, is disabled (by power too, with RequiresPower);
//   - an enemy that can attack, and is not hidden, is within NoReinforceIfEnemyInRadius of it;
//   - a soldier of the squad fired or was hurt within CombatDelay.
// With RequiresPower, its player short of power slows it as it slows production (GameData's low-power speeds).
// When the time is up, SoldiersAtOnce of its dead (as many as it lacks) come back beside the others, each paid for
// then (the squad's ReinforceCost, times CostPercent; held, not lost, while its player cannot pay). A squad that walks away, or whose
// structure is lost, sold or captured, starts its next soldier over (nothing was paid for it). A dead squad is gone:
// nothing brings it back. The squad keeps all else it is (SquadUpdate.h). The squad's state is saved with it; this
// module keeps none of its own.
//
//   Behavior = SquadReinforceUpdate ModuleTag_Reinforce
//     ReinforceRadius = 100              ; from the structure's edge to the squad's middle
//     ReinforceTime = 3000               ; ms a soldier (a squad's own ReinforceTime first)
//     TimePercent = 100                  ; of that time, here
//     CostPercent = 100                  ; of a squad's ReinforceCost, here
//     SoldiersAtOnce = 1
//     MaxSquads = 0                      ; squads it reinforces at once (0: any number)
//     CombatDelay = 3000                 ; ms since a soldier fired or was hurt (0: never held for fighting)
//     NoReinforceIfEnemyInRadius = 0     ; (0: enemies near do not hold it)
//     RequiresPower = Yes
//     RequiredUpgrade = Upgrade_X        ; its player's (or its own) upgrade it needs first
//     AllowAllies = No
//     SquadSides = America               ; the sides of squads it serves (none: its own side)
//     SquadKindOf = INFANTRY             ; (none: any squad)
//     StartSound = ...                   ; at the squad, when a soldier first starts on its way
//     SoldierFX = ...                    ; at each soldier that comes back
//     DoneSound = ...                    ; at the squad, full again (with the squad's own VoiceCreate)
//     ShowCost = Yes                     ; its player sees what each soldier cost, over it
//   End
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/AudioEventRTS.h"
#include "Common/KindOf.h"
#include "GameLogic/Module/SquadUpdate.h"
#include "GameLogic/Module/UpdateModule.h"

#include <vector>

class FXList;

//-------------------------------------------------------------------------------------------------
class SquadReinforceUpdateModuleData : public UpdateModuleData
{
public:
	Real m_radius;
	UnsignedInt m_time;
	Int m_timePercent;
	Int m_costPercent;
	Int m_soldiersAtOnce;
	Int m_maxSquads;
	UnsignedInt m_combatDelay;
	Real m_enemyRadius;
	Bool m_requiresPower;
	AsciiString m_requiredUpgrade;
	Bool m_allowAllies;
	std::vector<AsciiString> m_squadSides;
	KindOfMaskType m_squadKindOf;
	AudioEventRTS m_startSound;
	const FXList *m_soldierFX;
	AudioEventRTS m_doneSound;
	Bool m_showCost;

	SquadReinforceUpdateModuleData();

	static void buildFieldParse( MultiIniFieldParse& p );
};

//-------------------------------------------------------------------------------------------------
class SquadReinforceUpdate : public UpdateModule
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( SquadReinforceUpdate, "SquadReinforceUpdate" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( SquadReinforceUpdate, SquadReinforceUpdateModuleData )

public:
	SquadReinforceUpdate( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual UpdateSleepTime update() override;
	/// it looks while disabled too, so as to hold its squads (paused, their time kept) and say why
	virtual DisabledMaskType getDisabledTypesToProcess() const override { return DISABLEDMASK_ALL; }

	/// whether this structure reinforces that squad at all (its player, side and kind), whatever holds it up just now
	Bool serves( const Object *squad ) const;
	/// what holds the structure itself up (its upgrade, power, being disabled, an enemy near), REINFORCE_WORKING if nothing
	SquadReinforceStatus getHold() const;
	static SquadReinforceUpdate *find( const Object *structure );
	/// Tiberium Project @feature (12.16, the skirmish AI) how far from its edge a squad's middle must be, and how many squads
	/// it reinforces at once (0: any number)
	Real getReinforceRadius() const { return getSquadReinforceUpdateModuleData()->m_radius; }
	Int getMaxSquads() const { return getSquadReinforceUpdateModuleData()->m_maxSquads; }

private:
	Bool isEnemyNear() const;
	/// a status this structure writes on a squad it looked at (what the squad's card and tooltips read)
	static void note( SquadUpdate *su, SquadReinforceStatus s );
	/// the squad's soldier(s) due: made, paid for and shown; FALSE when none could come
	Bool bringSoldiers( Object *squad, SquadUpdate *su );
	/// percent of full speed its player's power lets it run at (100: enough power, or no RequiresPower)
	Int getPowerRate() const;
	/// where the squad's living soldiers are: 0 none, 1 some outside, 2 all inside this structure, 3 inside other things
	Int whereSoldiers( const SquadUpdate *su ) const;
};
