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

// AISkirmishPlayer.h
// Computerized opponent
// Author: Michael S. Booth, January 2002

#pragma once

#include "Common/GameMemory.h"
#include "GameLogic/AIPlayer.h"

#include <map>
#include <set>
#include <vector>

class BuildListInfo;
class CommandSet;
class Object;
class ProductionUpdateInterface;
class UpgradeTemplate;
class SpecialPowerTemplate;
class Team;
class ThingTemplate;


/**
 * The computer-controlled opponent.
 */
class AISkirmishPlayer : public AIPlayer
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( AISkirmishPlayer, "AISkirmishPlayer"  )

public:	 // AISkirmish specific methods.

	AISkirmishPlayer( Player *p );							///< constructor
	virtual Bool computeSuperweaponTarget(const SpecialPowerTemplate *power, Coord3D *pos, Int playerNdx, Real weaponRadius) override; ///< Calculates best pos for weapon given radius.

public:	// AIPlayer interface methods.

	virtual void update() override;											///< simulates the behavior of a player

	virtual void newMap() override;											///< New map loaded call.

	/// Invoked when a unit I am training comes into existence
	virtual void onUnitProduced( Object *factory, Object *unit ) override;

	virtual void buildSpecificAITeam(TeamPrototype *teamProto, Bool priorityBuild) override; ///< Builds this team immediately.

	virtual void buildSpecificAIBuilding(const AsciiString &thingName) override; ///< Builds this building as soon as possible.

	virtual void buildAIBaseDefense(Bool flank) override; ///< Builds base defense on front or flank of base.

	virtual void buildAIBaseDefenseStructure(const AsciiString &thingName, Bool flank) override; ///< Builds base defense on front or flank of base.

	virtual void recruitSpecificAITeam(TeamPrototype *teamProto, Real recruitRadius) override; ///< Builds this team immediately.

	virtual Bool isSkirmishAI() override {return true;}

	virtual Bool checkBridges(Object *unit, Waypoint *way) override;

	virtual Player *getAiEnemy() override;	///< Solo AI attacks based on scripting.  Only skirmish auto-acquires an enemy at this point.  jba.

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

	virtual void doBaseBuilding() override;
	virtual void checkReadyTeams() override;
	virtual void checkQueuedTeams() override;
	virtual void doTeamBuilding() override;
	virtual Object *findDozer(const Coord3D *pos) override;
	virtual void queueDozer() override;

protected:

	virtual Bool selectTeamToBuild() override;			///< determine the next team to build
	virtual Bool selectTeamToReinforce( Int minPriority ) override;			///< determine the next team to reinforce
	virtual Bool startTraining( WorkOrder *order, Bool busyOK, AsciiString teamName) override;	///< find a production building that can handle the order, and start building

	virtual Bool isAGoodIdeaToBuildTeam( TeamPrototype *proto ) override;		///< return true if team should be built
	virtual void processBaseBuilding() override;		///< do base-building behaviors
	virtual void processTeamBuilding() override;		///< do team-building behaviors

protected:
	void adjustBuildList(BuildListInfo *list);
	Int getMyEnemyPlayerIndex();
	void acquireEnemy();

	// Tiberium Project @feature the AI's own command of its army and factories (AISkirmishCommander.cpp):
	// it defends its base, sends what its scripts leave idle at its enemy in waves and keeps them pushing,
	// keeps idle factories building, and deploys C&C4's Crawlers
	void commandArmy();
	void commandProduction();
	Bool getCommandBase( Coord3D *pos ) const;
	// Tiberium Project @feature the AI's use of its player powers (their AIUse): Kane's Wrath's buildings'
	// and C&C4's Support Crawler's, one every few seconds, leaving money for its building
	void commandPowers();
	Bool findPowerTarget( const SpecialPowerTemplate *power, UnsignedInt options, Coord3D *pos, Object **target );

	std::map<ObjectID, UnsignedInt> m_idleSince;			///< when each of its fighting units fell idle
	std::map<ObjectID, UnsignedInt> m_factoryIdleSince;	///< when each of its factories ran out of work
	UnsignedInt m_nextArmyFrame;		///< when it next looks over its army
	UnsignedInt m_nextProductionFrame;	///< when it next looks over its factories
	UnsignedInt m_lastWaveFrame;		///< when it last sent a wave at its enemy
	Int m_wavesSent;					///< how many it has sent (each wants more strength)
	UnsignedInt m_nextPowerFrame;		///< Tiberium Project: when it next looks over its powers

	// Tiberium Project @feature (12.16) the control nodes it goes for (C&C4's hubs and Uplink Towers, taken by standing
	// by them): which of its units are on the way to each, since when
	struct NodeMission
	{
		std::vector<ObjectID> units;
		UnsignedInt started;
	};
	std::map<ObjectID, NodeMission> m_nodeMissions;
	/// the nodes its takers died at: how often in a row, and when it tries again (with more)
	struct NodeLosses
	{
		Int count;
		UnsignedInt retry;
	};
	std::map<ObjectID, NodeLosses> m_nodeLosses;
	// Tiberium Project @feature (12.16) its base where its scripts stop building it (a side with a Tiberium start)
	void commandBase();
	UnsignedInt m_nextBaseFrame;		///< when it next looks over its base
	UnsignedInt m_baseBusySince;		///< when its base was last being built or waiting on a request of its scripts
	void takeNodes( const Coord3D &base, std::vector<Object *> &freeHome, std::vector<Object *> &freeAfield,
		std::vector<Object *> &idleHome, UnsignedInt now );
	// Tiberium Project @feature (12.02) its garrisons (Kane's Wrath's AI's Garrison state): the building each of its units is
	// sent into or holds, since when, and whether it is inside yet
	struct GarrisonMission
	{
		ObjectID unit;
		UnsignedInt started;
		Bool inside;
	};
	std::map<ObjectID, GarrisonMission> m_garrisons;
	void garrisonBuildings( const Coord3D &base, std::vector<Object *> &freeHome, std::vector<Object *> &freeAfield,
		std::vector<Object *> &idleHome, UnsignedInt now );
	// Tiberium Project @feature (12.16) its squads short of soldiers (Kane's Wrath's), sent to a structure of its own that
	// brings their dead back (SquadReinforceUpdate); such a structure built for them when it has none
	struct RefillMission
	{
		ObjectID structure;
		UnsignedInt started;
		UnsignedInt team;			///< (TeamID) its team when sent: a script that takes it into another has a use for it
	};
	std::map<ObjectID, RefillMission> m_refills;		///< each squad on its way to (or at) the structure refilling it
	std::map<ObjectID, UnsignedInt> m_refillRetry;	///< a squad whose refill failed: when it may go again
	void refillSquads( const Coord3D &base, const std::vector<Object *> &structures, std::vector<Object *> &freeHome,
		std::vector<Object *> &freeAfield, std::vector<Object *> &idleHome, UnsignedInt now );
	void buildForSquads( const std::vector<Object *> &soldiers, const std::vector<Object *> &structures, UnsignedInt now );
	Bool askToBuild( const ThingTemplate *plan, const Coord3D &center, Coord3D *at );
	// Tiberium Project @feature (12.16) another factory when its money piles up (a side with a Tiberium start)
	void buildForSurplus( const std::vector<Object *> &structures, Int dozers, UnsignedInt now );
	Bool structureComing( const ThingTemplate *plan ) const;		///< Tiberium Project (12.16) being built or asked for
	BuildListInfo *unbuiltEntry( const ThingTemplate *plan );		///< Tiberium Project (12.16) its build list's, not yet asked for
	UnsignedInt m_richSince;		///< since when its money has stayed over the surplus (0: it has not)
public:
	/// Tiberium Project @feature (12.16) the Crawler a skirmish AI calls next (its start's after a loss, or its Crawler
	/// power's): the class whose fighting units are worth most against its enemy's army, by its difficulty as its factories
	/// pick (TiberiumStart asks); -1 where it cannot weigh them, its caller's own pick then
	static Int chooseCrawler( Player *player, const std::vector<const ThingTemplate *> &crawlers );
protected:
	// Tiberium Project @feature (12.16) its fights afield, by C&C4's unit managers' rules (a side with a Tiberium start):
	// what is losing falls back, its injured come home, what would die before long is decommissioned
	void commandFights( const Coord3D &base, const std::vector<Object *> &soldiers, const std::vector<Object *> &structures,
		const std::vector<Object *> &producers, const std::vector<Object *> &deployers, const std::set<const Team *> &gathering,
		std::set<ObjectID> &injured, UnsignedInt now );
	/// a unit's health (a squad's soldiers' together) at its last two looks: how fast it is losing it; and since when it
	/// is being mended (0: it is not)
	struct HealthSeen
	{
		Real health;
		Real before;
		UnsignedInt frame;
		UnsignedInt beforeFrame;
		UnsignedInt injuredSince;
	};
	std::map<ObjectID, HealthSeen> m_healthSeen;
	// Tiberium Project @feature (12.16) its construction yards (Kane's Wrath's build-then-place base, BaseConstructionUpdate):
	// each builds a structure of its build list as its dozers do, and places it at the list's spot once it is ready
	struct YardOrder
	{
		ObjectID yard;
		AsciiString plan;				///< the build list's entry it is for: its structure, at its spot
		Coord3D at;
		UnsignedInt readySince;	///< since when it is ready and not yet placed (0: it is not ready)
		UnsignedInt nextTry;		///< when it next looks for a place for it
	};
	std::vector<YardOrder> m_yardOrders;
	std::vector<YardOrder> m_yardNoRoom;		///< spots it found no room about lately (no yard): its dozers' until nextTry
	Object *findYard( const ThingTemplate *plan, Bool idle ) const;
	Bool yardHolds( const BuildListInfo *info ) const;
	Bool buildWithYard( const ThingTemplate *plan, BuildListInfo *info );
	void placeFromYards();
	Bool findYardSpot( Object *yard, const ThingTemplate *plan, const BuildListInfo *info, Coord3D *spot, Bool *inReach = nullptr );
	// Tiberium Project @feature (12.16) C&C4's opening (SkirmishOpeningMove, by its class and difficulty): what its first
	// Crawler builds before anything else, its tech included
	void runOpening( const std::vector<Object *> &producers, UnsignedInt now );
	// Tiberium Project @feature (12.02) its army's upgrades: the next one a factory sells that it can buy now, queued; the
	// factories whose last work from it was one (with money to spare, they build a unit next)
	const UpgradeTemplate *nextArmyUpgrade( Object *factory, ProductionUpdateInterface *pu, const CommandSet *const *pages, Int pageCount );
	std::set<ObjectID> m_upgradedLast;
	ObjectID m_openingFactory;		///< the factory its opening is for (INVALID_ID: none yet)
	Int m_openingChoice;					///< which of its kind's AIOpening lines (-1: none)
	Int m_openingStep;						///< its next order
	Bool m_openingDone;						///< over, or none to follow

protected:
	Int m_curFrontBaseDefense; // First is 0.
	Int m_curFlankBaseDefense; // First is 0.
	Real m_curFrontLeftDefenseAngle;
	Real m_curFrontRightDefenseAngle;
	Real m_curLeftFlankLeftDefenseAngle;
	Real m_curLeftFlankRightDefenseAngle;
	Real m_curRightFlankLeftDefenseAngle;
	Real m_curRightFlankRightDefenseAngle;

	UnsignedInt m_frameToCheckEnemy;
	Player			*m_currentEnemy;

};
