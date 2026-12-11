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

// FILE: SquadUpdate.h ////////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature a squad of C&C3 (Tiberium Wars, Kane's Wrath: SAGE's HordeContain): one unit
// the player selects and orders, made of soldiers that stand in its formation. The squad is an object
// of its own, unseen, with a SpawnBehavior that makes its soldiers (AggregateHealth: their health is
// its own; it is gone with the last of them) and this module, which keeps them in their places: a
// soldier (SquadMemberUpdate) takes the first free Position, turned with the squad, as it joins.
//   - the squad moved (or attack-moved): each soldier goes (or attack-moves) to its place at the goal,
//     the formation turned towards it;
//   - the squad stands: an idle soldier away from its place goes back to it (Tiberium Project, 4/12:
//     when the pathfinder would take him nearer to it);
//   - its soldiers fight (their own targets, or the squad's, which SpawnBehavior hands them): they
//     leave their places, and the squad follows the middle of those fighting when it is farther
//     than FollowRadius, so they form up round it again once the fight is over.
// The squad's stance is its soldiers'. Selecting a soldier selects the squad (SquadMemberUpdate).
// Tiberium Project @bugfix (4/12, 03.10) the squad is no body on the ground: it holds no cells in the
// pathfinder's map and finds its way as its smallest unit would; its soldiers out of a transport or a
// building again, it stands among them.
//
//
// Tiberium Project @feature reinforcement (03.01): a squad short of soldiers gets them back, one after another, while it
// stands by a structure of its player's that reinforces squads (SquadReinforceUpdate, which runs it and holds its rules);
// each soldier costs a share of the squad's price; never past the squad's own number; never a new squad (the squad stays
// the one object it was: its selection, groups, stance, rank, upgrades, powers and command points with it).
//
//   Behavior = SquadUpdate ModuleTag_Squad
//     Position = X:0 Y:10          ; the places, in the order the soldiers join (C&C3's RankInfo)
//     Position = X:10 Y:0
//     SlotTolerance = 8            ; how far from its place a standing soldier may be
//     FollowRadius = 40
//     Reinforceable = Yes          ; (Tiberium Project) whether structures may bring its dead back
//     ReinforceCost = -1           ; a soldier's price; -1: its share of the squad's (BuildCost / SpawnNumber) ...
//     ReinforceCostPercent = 100   ; ... times this
//     ReinforceTime = 0            ; ms a soldier; 0: the structure's ReinforceTime
//     ReinforceMaxSize = 0         ; soldiers it is brought back to; 0 (or more than SpawnNumber): SpawnNumber
//   End
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "GameLogic/Module/UpdateModule.h"

#include <vector>

//-------------------------------------------------------------------------------------------------
struct AICommandParms;
class Player;

//-------------------------------------------------------------------------------------------------
/// Tiberium Project @feature where a squad's reinforcement stands (the squad info card, the tooltips, the test)
enum SquadReinforceStatus CPP_11(: Int)
{
	REINFORCE_FULL = 0,					///< all its soldiers
	REINFORCE_AWAY,							///< short of soldiers, by no structure that reinforces it
	REINFORCE_NEVER,						///< short of soldiers; its data says it is never reinforced
	REINFORCE_WORKING,					///< a soldier on the way
	REINFORCE_SLOWED_POWER,			///< a soldier on the way, slower: the structure's player short of power
	REINFORCE_HELD_COMBAT,			///< it fought or was hurt too lately
	REINFORCE_HELD_ENEMY,				///< an enemy near the structure
	REINFORCE_HELD_POWER,				///< the structure itself without power
	REINFORCE_HELD_DISABLED,		///< the structure disabled
	REINFORCE_HELD_TECH,				///< the structure without the upgrade it needs to
	REINFORCE_HELD_FUNDS,				///< its player cannot pay for the next soldier
	REINFORCE_HELD_BUSY,				///< the structure reinforcing as many squads as it may
	REINFORCE_HELD_INSIDE,			///< its soldiers inside a transport or a building
	REINFORCE_STATUS_COUNT
};

/// Tiberium Project @feature reinforcement: frames between a reinforcing structure's looks (a third of a second at any
/// logic rate); a squad's hold on a structure lapses when it has not been looked at for longer
inline UnsignedInt squadReinforceLook() { return LOGICFRAMES_PER_SECOND >= 3 ? (UnsignedInt)LOGICFRAMES_PER_SECOND / 3 : 1; }

//-------------------------------------------------------------------------------------------------
class SquadUpdateModuleData : public UpdateModuleData
{
public:
	std::vector<Coord2D> m_positions;
	Real m_slotTolerance;
	Real m_followRadius;
	// Tiberium Project @feature reinforcement
	Bool m_reinforceable;
	Int m_reinforceCost;							///< a soldier's price (-1: the squad's share)
	Int m_reinforceCostPercent;
	UnsignedInt m_reinforceTime;			///< frames a soldier (0: the structure's)
	Int m_reinforceMaxSize;

	SquadUpdateModuleData()
	{
		m_slotTolerance = 8.0f;
		m_followRadius = 40.0f;
		m_reinforceable = TRUE;
		m_reinforceCost = -1;
		m_reinforceCostPercent = 100;
		m_reinforceTime = 0;
		m_reinforceMaxSize = 0;
	}

	static void parsePosition( INI *ini, void *instance, void *store, const void *userData );

	static void buildFieldParse( MultiIniFieldParse& p )
	{
		UpdateModuleData::buildFieldParse( p );
		static const FieldParse dataFieldParse[] =
		{
			{ "Position",				SquadUpdateModuleData::parsePosition,	nullptr, 0 },
			{ "SlotTolerance",	INI::parseReal,												nullptr, offsetof( SquadUpdateModuleData, m_slotTolerance ) },
			{ "FollowRadius",		INI::parseReal,												nullptr, offsetof( SquadUpdateModuleData, m_followRadius ) },
			{ "Reinforceable",				INI::parseBool,									nullptr, offsetof( SquadUpdateModuleData, m_reinforceable ) },
			{ "ReinforceCost",				INI::parseInt,									nullptr, offsetof( SquadUpdateModuleData, m_reinforceCost ) },
			{ "ReinforceCostPercent",	INI::parseInt,									nullptr, offsetof( SquadUpdateModuleData, m_reinforceCostPercent ) },
			{ "ReinforceTime",				INI::parseDurationUnsignedInt,	nullptr, offsetof( SquadUpdateModuleData, m_reinforceTime ) },
			{ "ReinforceMaxSize",			INI::parseInt,									nullptr, offsetof( SquadUpdateModuleData, m_reinforceMaxSize ) },
			{ nullptr, nullptr, nullptr, 0 }
		};
		p.add( dataFieldParse );
	}
};

//-------------------------------------------------------------------------------------------------
class SquadUpdate : public UpdateModule
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( SquadUpdate, "SquadUpdate" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( SquadUpdate, SquadUpdateModuleData )

	friend class SquadReinforceUpdate;	// Tiberium Project: the structure that reinforces it keeps its reinforcement here

public:
	SquadUpdate( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual UpdateSleepTime update() override;
	/// the squad changed hands (captured, a script): its soldiers go with it
	virtual void onCapture( Player *oldOwner, Player *newOwner ) override;
	/// Tiberium Project @bugfix (4/12) the squad is no body on the ground: it takes no cells in the pathfinder's map, where it
	/// stands or where it goes (it held 5 by 5 in its soldiers' middle, where none of them could stand: 03.10)
	virtual void onObjectCreated() override;
	/// (the test) where one of its soldiers would stand now, the squad standing where it is; FALSE: not one of its soldiers
	Bool getPlaceOf( const Object *member, Coord3D *at ) const;

	/// a soldier joins (SquadMemberUpdate::onEnslave): the first place nobody living holds
	void addMember( const Object *member );
	Int getMemberCount() const;									///< its soldiers alive
	void getSoldiers( std::vector<Object *> &out ) const;	///< its soldiers alive and not inside anything, by place
	/// the squad a soldier is in (its SquadMemberUpdate's slaver, while that has this module), or null
	static Object *getSquadOf( const Object *member );
	static SquadUpdate *getSquadUpdate( const Object *squad );

	/// an order given to the squad (AIUpdateInterface::aiDoCommand, whoever gives it: the player, a script, its AI team):
	/// an attack is its soldiers', as it has no weapon of its own; so is getting into a transport or a building, which the
	/// squad itself then takes no part in (TRUE: the squad does nothing with it)
	Bool passOrder( const AICommandParms *parms );
	/// what to hit for an attack on a squad (AIUpdateInterface::aiDoCommand): its soldier nearest the attacker; null when
	/// 'target' is no squad or has none left
	static Object *getSoldierToAttack( const Object *target, const Object *attacker );

	// Tiberium Project @feature reinforcement (SquadReinforceUpdate)
	Int getCapacity() const;											///< the soldiers it is reinforced up to (its SpawnNumber, or fewer)
	Int getStrength() const;											///< its own soldiers alive (what its spawning made: a leader not counted)
	Bool isReinforceable() const { return getSquadUpdateModuleData()->m_reinforceable; }
	Int getReinforceCost( const Player *payer ) const;		///< what a soldier costs that player
	UnsignedInt getReinforceTime( UnsignedInt structureTime ) const;	///< frames a soldier
	SquadReinforceStatus getReinforceStatus() const;
	Real getReinforceProgress() const;					///< 0 to 1 of the next soldier (0 when none is on the way)
	ObjectID getReinforcer() const;								///< the structure reinforcing it now, or INVALID_ID
	/// Tiberium Project @feature reinforcement: whether any of its soldiers fought or was hurt in the last 'window' frames
	/// (also the skirmish AI's, 12.16: a squad whose soldiers fight while it stands is not idle)
	Bool isInCombat( UnsignedInt window ) const;
	static const char *getReinforceStatusName( SquadReinforceStatus s );

private:
	/// where place k is with the squad's middle at 'center', the formation facing (c, s)
	Coord3D placeAt( Int k, const Coord3D &center, Real c, Real s ) const;
	/// one of its dead made again beside the others, with its rank, its upgrades and its powers' timers (null: none could be)
	Object *reinforceOne();

	std::vector<ObjectID> m_members;	///< place k's soldier (INVALID_ID: free)
	Coord3D m_lastGoal;								///< the goal the soldiers were last sent to
	Bool m_hadGoal;
	Bool m_selfMove;									///< the squad itself moved to follow its fighting soldiers
	Coord3D m_selfGoal;
	ObjectID m_targetSquad;						///< the squad it was told to attack: its soldiers go on until all of that one's are dead
	Bool m_targetForced;
	Int m_targetSource;								///< (CommandSourceType) who told it
	Bool m_ownCommand;								///< (not saved) a command it gives itself, not an order to pass on
	// Tiberium Project @feature reinforcement (written by the SquadReinforceUpdate that reinforces it)
	ObjectID m_rfBy;									///< the structure reinforcing it
	UnsignedInt m_rfTouched;					///< the frame that structure last looked at it (its hold lapses a look later)
	UnsignedInt m_rfProgress;					///< frames towards the next soldier
	UnsignedInt m_rfNeed;							///< frames the next soldier takes
	Int m_rfStatus;										///< (SquadReinforceStatus) what a structure last found
	UnsignedInt m_rfStatusFrame;			///< when
	Bool m_rfBegun;										///< the start of this reinforcement was announced
	/// Tiberium Project @bugfix (4/12) the frame (+1) its soldiers began to come out of a transport or a building: it stands
	/// among them once they are all out and stand, or 3 s on (0: none)
	UnsignedInt m_regroupSince;
	/// Tiberium Project @bugfix (12.02) the formation's facing at m_lastGoal (a soldier stopped on the way sent on to his place)
	Real m_goalCos;
	Real m_goalSin;
};
