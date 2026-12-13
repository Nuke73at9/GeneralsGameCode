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

// FILE: GameClient/Eva.h /////////////////////////////////////////////////////////////////////////
// Author: John K. McDonald, Jr.
// DO NOT DISTRIBUTE

#pragma once

#include "Common/SubsystemInterface.h"
#include "Common/AudioEventRTS.h"

class Player;
class INI;

//------------------------------------------------------------------------------------ Eva Messages
// Keep in sync with TheEvaMessageNames AND Eva::s_shouldPlayFuncs
enum EvaMessage CPP_11(: Int)
{
  EVA_Invalid = -1,

	EVA_LowPower,
	EVA_InsufficientFunds,
	EVA_SuperweaponDetected_Own_ParticleCannon,
	EVA_SuperweaponDetected_Own_Nuke,
	EVA_SuperweaponDetected_Own_ScudStorm,
  EVA_SuperweaponDetected_Ally_ParticleCannon,
  EVA_SuperweaponDetected_Ally_Nuke,
  EVA_SuperweaponDetected_Ally_ScudStorm,
  EVA_SuperweaponDetected_Enemy_ParticleCannon,
  EVA_SuperweaponDetected_Enemy_Nuke,
  EVA_SuperweaponDetected_Enemy_ScudStorm,
	EVA_SuperweaponLaunched_Own_ParticleCannon,
	EVA_SuperweaponLaunched_Own_Nuke,
	EVA_SuperweaponLaunched_Own_ScudStorm,
  EVA_SuperweaponLaunched_Ally_ParticleCannon,
  EVA_SuperweaponLaunched_Ally_Nuke,
  EVA_SuperweaponLaunched_Ally_ScudStorm,
  EVA_SuperweaponLaunched_Enemy_ParticleCannon,
  EVA_SuperweaponLaunched_Enemy_Nuke,
  EVA_SuperweaponLaunched_Enemy_ScudStorm,
  EVA_SuperweaponReady_Own_ParticleCannon,
  EVA_SuperweaponReady_Own_Nuke,
  EVA_SuperweaponReady_Own_ScudStorm,
  EVA_SuperweaponReady_Ally_ParticleCannon,
  EVA_SuperweaponReady_Ally_Nuke,
  EVA_SuperweaponReady_Ally_ScudStorm,
  EVA_SuperweaponReady_Enemy_ParticleCannon,
  EVA_SuperweaponReady_Enemy_Nuke,
  EVA_SuperweaponReady_Enemy_ScudStorm,
	EVA_BuldingLost,
	EVA_BaseUnderAttack,
	EVA_AllyUnderAttack,
	EVA_BeaconDetected,
  EVA_EnemyBlackLotusDetected,
  EVA_EnemyJarmenKellDetected,
  EVA_EnemyColonelBurtonDetected,
  EVA_OwnBlackLotusDetected,
  EVA_OwnJarmenKellDetected,
  EVA_OwnColonelBurtonDetected,
	EVA_UnitLost,
	EVA_GeneralLevelUp,
	EVA_VehicleStolen,
	EVA_BuildingStolen,
	EVA_CashStolen,
	EVA_UpgradeComplete,
	EVA_BuildingBeingStolen,
	EVA_BuildingSabotaged,
	EVA_SuperweaponLaunched_Own_GPS_Scrambler,
  EVA_SuperweaponLaunched_Ally_GPS_Scrambler,
  EVA_SuperweaponLaunched_Enemy_GPS_Scrambler,
	EVA_SuperweaponLaunched_Own_Sneak_Attack,
  EVA_SuperweaponLaunched_Ally_Sneak_Attack,
  EVA_SuperweaponLaunched_Enemy_Sneak_Attack,
	EVA_BuildingCaptured,	///< Tiberium Project: the player's engineer took a building (Kane's Wrath's and C&C4's EnemyBuildingCaptured)
	// Tiberium Project @feature (14.03) C&C4's and Kane's Wrath's announcements Zero Hour has none for, said only where a mod's
	// Eva event gives them sounds (with their priority, repeat and expiry times); Zero Hour's Eva.ini names none of them
	EVA_UnitReady,
	EVA_UnitConstructionStarted,
	EVA_BuildingConstructionStarted,
	EVA_BuildingConstructionComplete,
	EVA_BuildCancelled,
	EVA_BuildOnHold,
	EVA_CannotBuildDueToCPLimit,
	EVA_StructureSold,
	EVA_UnitPromoted,
	EVA_UnitUnderAttack,
	EVA_HarvesterUnderAttack,
	EVA_HarvesterLost,
	EVA_LocalPlayerVictorious,
	EVA_LocalPlayerDefeated,
	EVA_AllyDefeated,
	EVA_EnemyDefeated,
	// Tiberium Project @feature (14.03) C&C4's Crawler, control node and stealth news, mostly asked for by an object's own
	// announcements (ThingTemplate EvaEvent, EvaHealthEvent; StealthUpdate's EnemyDetectionEvaEvent)
	EVA_CrawlerUnderAttack,
	EVA_CrawlerHeavyDamaged,
	EVA_CrawlerCritical,
	EVA_CrawlerDecommissioned,
	EVA_EnemyCrawlerDestroyed,
	EVA_AllyLostCrawler,
	EVA_DeploymentSuccessful,
	EVA_ControlNodeGained,
	EVA_ControlNodeLost,
	EVA_EnemyStealthUnitDiscovered,
	// Tiberium Project @feature (14.03) an enemy's object come into sight (C&C4's enemyObjectSighted: ThingTemplate EvaEvent
	// ENEMY_SIGHTED)
	EVA_GenericEnemyUnitSighted,
	EVA_EnemyCommandoDetected,
	EVA_EnemyCrawlerDetected,
	// Tiberium Project @feature (17.13) an upgrade's own line for the side (C&C4's engineers naming it: SideResearchSound), said
	// by the announcer with C&C4's own timing for its upgrade announcements (a mod's Eva event gives it)
	EVA_SideUpgradeComplete,

	EVA_COUNT,
	EVA_FIRST = 0,
};

extern const char *const TheEvaMessageNames[];

//------------------------------------------------------------------------------------ EvaCheckInfo
struct EvaSideSounds
{
	AsciiString m_side;
	std::vector<AsciiString> m_soundNames;

	static const FieldParse s_evaSideSounds[];		///< the parse table for INI definition
	const FieldParse *getFieldParse() const { return s_evaSideSounds; }
};

//------------------------------------------------------------------------------------ EvaCheckInfo
class EvaCheckInfo : public MemoryPoolObject
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE(EvaCheckInfo, "EvaCheckInfo")

public:
	EvaMessage									m_message;
	UnsignedInt									m_framesBetweenChecks;
	UnsignedInt									m_framesToExpire;
	UnsignedInt									m_priority;	// higher priority is more important, and will be played in preference to lower preference
	std::vector<EvaSideSounds>	m_evaSideSounds;

	EvaCheckInfo();

	static const FieldParse s_evaEventInfo[];		///< the parse table for INI definition
	const FieldParse *getFieldParse() const { return s_evaEventInfo; }
};
EMPTY_DTOR(EvaCheckInfo)

//---------------------------------------------------------------------------------------- EvaCheck
struct EvaCheck
{
	enum { TRIGGEREDON_NOT = (UnsignedInt)-1 };
	enum { NEXT_CHECK_NOW = 0 };

	const EvaCheckInfo *m_evaInfo;
	UnsignedInt m_triggeredOnFrame;
	UnsignedInt m_timeForNextCheck;
	Bool m_alreadyPlayed;
	AsciiString m_line;	///< Tiberium Project @feature (17.13) a line of its own to say in place of the side's (setShouldPlayLine)
	std::vector<Coord3D> m_places;	///< Tiberium Project @feature (17.20) where it was asked for (setShouldPlayAt; none: anywhere)

		EvaCheck();
};

//-------------------------------------------------------------------------------- ShouldPlayStruct
typedef Bool (*ShouldPlayFunc)( Player *localPlayer );

//--------------------------------------------------------------------------------------------- Eva
class Eva : public SubsystemInterface
{
	private:
		static const ShouldPlayFunc s_shouldPlayFuncs[];

		typedef std::vector<EvaCheckInfo *> EvaCheckInfoPtrVec;
		typedef EvaCheckInfoPtrVec::iterator EvaCheckInfoPtrVecIt;
		EvaCheckInfoPtrVec m_allCheckInfos;

		typedef std::vector<EvaCheck> EvaCheckVec;
		typedef EvaCheckVec::iterator EvaCheckVecIt;

		// This list contains things that either want to play,
		// or have played and are waiting till they are allowed to check again to play.
		EvaCheckVec m_checks;

		// This is the one speech we're allowed to be playing. If its playing, it always has priority
		AudioEventRTS m_evaSpeech;

		Player *m_localPlayer;

		// Variables for condition checks go here.
		Int m_previousBuildingCount;
		Int m_previousUnitCount;
		mutable EvaMessage m_messageBeingTested;	// Used by the generic hooks so they can figure out which flag to test.
		Bool m_shouldPlay[EVA_COUNT];	// These aren't all used, but some of them are.
		std::vector<AsciiString> m_linesFor[EVA_COUNT];	// Tiberium Project @feature (17.13) the lines asked for with a message, each its own
		// Tiberium Project @feature (17.20) the places a message was asked for at this frame (setShouldPlayAt), and whether it was
		// asked for anywhere too (setShouldPlay)
		std::vector<Coord3D> m_placesFor[EVA_COUNT];
		Bool m_anywhere[EVA_COUNT];

		Bool m_enabled;

	public:
		Eva();
		virtual ~Eva() override;

	public:		// From SubsystemInterface
		virtual void init() override;
		virtual void reset() override;
		virtual void update() override;

		static EvaMessage nameToMessage(const AsciiString& name);
		static AsciiString messageToName(EvaMessage message);

		EvaCheckInfo *newEvaCheckInfo(AsciiString name);
		const EvaCheckInfo *getEvaCheckInfo(AsciiString name);
		// Tiberium Project @feature the sides' sounds of an event defined again (a mod's Data\INI\Eva\*.ini),
		// put ahead of the ones it had so they are the ones played
		void addSideSounds(AsciiString name, const std::vector<EvaSideSounds> &sounds);

		void setShouldPlay(EvaMessage messageToPlay);
		// Tiberium Project @feature (17.20) a message about an object at a place (a unit lost, one under attack): a side's line that SAGE
		// marks DONT_PLAY_IF_ON_SCREEN (C&C4's) goes unsaid where every place it was asked for is in the player's view as it
		// comes to be said
		void setShouldPlayAt(EvaMessage messageToPlay, const Coord3D &where);
		// Tiberium Project @feature (17.13) a message said with a line of its own (an upgrade's engineer naming it, C&C4's
		// SideResearchSound), queued and timed as the message: never over another announcement
		// FALSE where no Eva event gives the message (the caller plays the line itself)
		Bool setShouldPlayLine(EvaMessage messageToPlay, const AsciiString &line);
		// Tiberium Project @feature (14.03) whether the side the player hears has a line for the message (a mod's message
		// asked for in place of Zero Hour's more general one only where the side has it: a harvester lost, not a unit)
		Bool hasSideSound(EvaMessage message) const;

		void setEvaEnabled(Bool enabled);

    // Parse EvaMessage enum name in INI
    static void parseEvaMessageFromIni( INI * ini, void *instance, void *store, const void* userData );

	protected: 	// Note: These are all protected. They should *NEVER* be made public. They are for internal use only
		Bool isTimeForCheck(EvaMessage messageToTest, UnsignedInt currentFrame) const;
		// Tiberium Project @feature (17.13) whether a message may be asked for with this line: only the same line waits (each
		// upgrade's line its own event, as C&C4's are)
		Bool isTimeForLine(EvaMessage messageToTest, const AsciiString &line) const;
		Bool messageShouldPlay(EvaMessage messageToTest, UnsignedInt currentFrame) const;

		// As soon as you want the logic of these to be public, make a logical representation and have these call that instead.
		static Bool shouldPlayLowPower( Player *localPlayer );
		static Bool shouldPlayGenericHandler( Player * );

		void playMessage(EvaMessage messageToTest, UnsignedInt currentFrame, const AsciiString &line = AsciiString::TheEmptyString);	// Tiberium Project (17.13) line
		void processPlayingMessages(UnsignedInt currentFrame);


};

extern Eva *TheEva;
