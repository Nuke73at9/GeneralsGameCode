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

// GameClient/Eva.cpp /////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "GameClient/ControlBar.h"
#include "GameClient/Eva.h"

#include "Common/GameUtility.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameLogic/GameLogic.h"
#include "Common/TiberiumTest.h"
#include "Common/AudioEventInfo.h"	// Tiberium Project (17.20) a line's DONT_PLAY_IF_ON_SCREEN
#include "Common/GameAudio.h"


//-------------------------------------------------------------------------------------------------
const char *const TheEvaMessageNames[] =
{
	"LOWPOWER",
	"INSUFFICIENTFUNDS",
	"SUPERWEAPONDETECTED_OWN_PARTICLECANNON",
	"SUPERWEAPONDETECTED_OWN_NUKE",
	"SUPERWEAPONDETECTED_OWN_SCUDSTORM",
  "SUPERWEAPONDETECTED_ALLY_PARTICLECANNON",
  "SUPERWEAPONDETECTED_ALLY_NUKE",
  "SUPERWEAPONDETECTED_ALLY_SCUDSTORM",
  "SUPERWEAPONDETECTED_ENEMY_PARTICLECANNON",
  "SUPERWEAPONDETECTED_ENEMY_NUKE",
  "SUPERWEAPONDETECTED_ENEMY_SCUDSTORM",
	"SUPERWEAPONLAUNCHED_OWN_PARTICLECANNON",
	"SUPERWEAPONLAUNCHED_OWN_NUKE",
	"SUPERWEAPONLAUNCHED_OWN_SCUDSTORM",
  "SUPERWEAPONLAUNCHED_ALLY_PARTICLECANNON",
  "SUPERWEAPONLAUNCHED_ALLY_NUKE",
  "SUPERWEAPONLAUNCHED_ALLY_SCUDSTORM",
  "SUPERWEAPONLAUNCHED_ENEMY_PARTICLECANNON",
  "SUPERWEAPONLAUNCHED_ENEMY_NUKE",
  "SUPERWEAPONLAUNCHED_ENEMY_SCUDSTORM",
  "SUPERWEAPONREADY_OWN_PARTICLECANNON",
  "SUPERWEAPONREADY_OWN_NUKE",
  "SUPERWEAPONREADY_OWN_SCUDSTORM",
  "SUPERWEAPONREADY_ALLY_PARTICLECANNON",
  "SUPERWEAPONREADY_ALLY_NUKE",
  "SUPERWEAPONREADY_ALLY_SCUDSTORM",
  "SUPERWEAPONREADY_ENEMY_PARTICLECANNON",
  "SUPERWEAPONREADY_ENEMY_NUKE",
  "SUPERWEAPONREADY_ENEMY_SCUDSTORM",
	"BUILDINGLOST",
	"BASEUNDERATTACK",
	"ALLYUNDERATTACK",
	"BEACONDETECTED",
  "ENEMYBLACKLOTUSDETECTED",
  "ENEMYJARMENKELLDETECTED",
  "ENEMYCOLONELBURTONDETECTED",
  "OWNBLACKLOTUSDETECTED",
  "OWNJARMENKELLDETECTED",
  "OWNCOLONELBURTONDETECTED",
	"UNITLOST",
	"GENERALLEVELUP",
	"VEHICLESTOLEN",
	"BUILDINGSTOLEN",
	"CASHSTOLEN",
	"UPGRADECOMPLETE",
	"BUILDINGBEINGSTOLEN",
	"BUILDINGSABOTAGED",
  "SUPERWEAPONLAUNCHED_OWN_GPS_SCRAMBLER",
  "SUPERWEAPONLAUNCHED_ALLY_GPS_SCRAMBLER",
  "SUPERWEAPONLAUNCHED_ENEMY_GPS_SCRAMBLER",
  "SUPERWEAPONLAUNCHED_OWN_SNEAK_ATTACK",
  "SUPERWEAPONLAUNCHED_ALLY_SNEAK_ATTACK",
  "SUPERWEAPONLAUNCHED_ENEMY_SNEAK_ATTACK",
	"BUILDINGCAPTURED",	// Tiberium Project
	"UNITREADY",	// Tiberium Project @feature (14.03)
	"UNITCONSTRUCTIONSTARTED",
	"BUILDINGCONSTRUCTIONSTARTED",
	"BUILDINGCONSTRUCTIONCOMPLETE",
	"BUILDCANCELLED",
	"BUILDONHOLD",
	"CANNOTBUILDDUETOCPLIMIT",
	"STRUCTURESOLD",
	"UNITPROMOTED",
	"UNITUNDERATTACK",
	"HARVESTERUNDERATTACK",
	"HARVESTERLOST",
	"LOCALPLAYERVICTORIOUS",
	"LOCALPLAYERDEFEATED",
	"ALLYDEFEATED",
	"ENEMYDEFEATED",
	"CRAWLERUNDERATTACK",	// Tiberium Project @feature (14.03) C&C4's Crawler, node and stealth news
	"CRAWLERHEAVYDAMAGED",
	"CRAWLERCRITICAL",
	"CRAWLERDECOMMISSIONED",
	"ENEMYCRAWLERDESTROYED",
	"ALLYLOSTCRAWLER",
	"DEPLOYMENTSUCCESSFUL",
	"CONTROLNODEGAINED",
	"CONTROLNODELOST",
	"ENEMYSTEALTHUNITDISCOVERED",
	"GENERICENEMYUNITSIGHTED",	// Tiberium Project @feature (14.03) an enemy's object come into sight
	"ENEMYCOMMANDODETECTED",
	"ENEMYCRAWLERDETECTED",
	"SIDEUPGRADECOMPLETE",	// Tiberium Project @feature (17.13) an upgrade's own line, said by the announcer

	//****************************************************************************
	//Kris: Don't forget to add another handler below -- it's ghey-ly implemented.
	//****************************************************************************
};
static_assert(ARRAY_SIZE(TheEvaMessageNames) == EVA_COUNT, "Incorrect array size");

//-------------------------------------------------------------------------------------------------
const ShouldPlayFunc Eva::s_shouldPlayFuncs[] =
{
	Eva::shouldPlayLowPower,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
  Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,	// Tiberium Project: BuildingCaptured
	Eva::shouldPlayGenericHandler,	// Tiberium Project @feature (14.03) the mod's announcements
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,	// Tiberium Project @feature (14.03) C&C4's Crawler, node and stealth news
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,	// Tiberium Project @feature (14.03) an enemy's object come into sight
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,
	Eva::shouldPlayGenericHandler,	// Tiberium Project @feature (17.13) SideUpgradeComplete
};


//------------------------------------------------------------------------------ INI::parseEvaEvent
void INI::parseEvaEvent( INI* ini )
{
	AsciiString name;

	// read the name
	const char* c = ini->getNextToken();
	name.set( c );

	EvaCheckInfo *check = TheEva->newEvaCheckInfo( name );
	if (!check) {
		// could be null because it already exists.
		// Tiberium Project @bugfix @feature an event defined again (a mod's Data\INI\Eva\*.ini, read after
		// Eva.ini) stopped here with its block unread, and the reader then took its fields for new blocks;
		// the block is read now, and its sides' sounds are put ahead of the event's own (a side's announcer)
		EvaCheckInfo *again = newInstance(EvaCheckInfo);
		ini->initFromINI( again, again->getFieldParse() );
		TheEva->addSideSounds( name, again->m_evaSideSounds );
		deleteInstance(again);
		return;
	}

	// parse the ini definition
	ini->initFromINI( check, check->getFieldParse() );
}

//----------------------------------------------------------------------------------- EvaSideSounds
static void parseSideSoundsList( INI *ini, void *instance, void *store, const void* userData )
{
	std::vector<EvaSideSounds> *sounds = (std::vector<EvaSideSounds>*) store;
	EvaSideSounds newSounds;

	ini->initFromINI( &newSounds, newSounds.getFieldParse() );

	// This could be made more efficient, but to be honest, it shouldn't be that slow.
	sounds->push_back(newSounds);
}

//----------------------------------------------------------------------------------- EvaSideSounds
const FieldParse EvaSideSounds::s_evaSideSounds[] =
{
	{ "Side",									INI::parseAsciiString,					nullptr,			offsetof( EvaSideSounds, m_side) },
	{ "Sounds",								INI::parseSoundsList,						nullptr,			offsetof( EvaSideSounds, m_soundNames) },
	{ nullptr, nullptr, nullptr, 0 },
};

//------------------------------------------------------------------------------------ EvaCheckInfo
EvaCheckInfo::EvaCheckInfo() :
	m_message(EVA_COUNT),
	m_priority(1), // lowest of all priorities
	m_framesBetweenChecks(900),	// 30 seconds at 30 fps
	m_framesToExpire(150) // 5 seconds at 30 fps
{


}

//-------------------------------------------------------------------------------------------------
const FieldParse EvaCheckInfo::s_evaEventInfo[] =
{
	{ "Priority",							INI::parseUnsignedInt,					nullptr,			offsetof( EvaCheckInfo, m_priority ) },
	{ "TimeBetweenChecksMS",	INI::parseDurationUnsignedInt,	nullptr,			offsetof( EvaCheckInfo, m_framesBetweenChecks ) },
	{ "ExpirationTimeMS",			INI::parseDurationUnsignedInt,	nullptr,			offsetof( EvaCheckInfo, m_framesToExpire) },
	{ "SideSounds",						parseSideSoundsList,						nullptr,			offsetof( EvaCheckInfo, m_evaSideSounds ) },
	{ nullptr, nullptr, nullptr, 0 },

};

//-------------------------------------------------------------------------------------------------
EvaCheck::EvaCheck() :
	m_evaInfo(nullptr),
	m_triggeredOnFrame(TRIGGEREDON_NOT),
	m_timeForNextCheck(NEXT_CHECK_NOW),
	m_alreadyPlayed(FALSE)
{

}

//-------------------------------------------------------------------------------------------------
Eva::Eva() :
	m_localPlayer(nullptr),
	m_previousBuildingCount(0),
	m_previousUnitCount(0),
	m_enabled(TRUE)
{

	for (Int i = 0; i < EVA_COUNT; ++i) {
		m_shouldPlay[i] = FALSE;
	}
}

//-------------------------------------------------------------------------------------------------
Eva::~Eva()
{
	EvaCheckInfoPtrVecIt it;
	for (it = m_allCheckInfos.begin(); it != m_allCheckInfos.end(); ++it) {
		deleteInstance(*it);
	}
}

//-------------------------------------------------------------------------------------------------
void Eva::init()
{
	// parse the INI here, etc.
	INI ini;
	ini.loadFileDirectory( "Data\\INI\\Eva", INI_LOAD_OVERWRITE, nullptr);
}

//-------------------------------------------------------------------------------------------------
void Eva::reset()
{
	m_previousUnitCount = 0;
	m_previousBuildingCount = 0;

	// remove all pending counters, etc, here.
	EvaCheckVecIt it;
	for (it = m_checks.begin(); it != m_checks.end(); /* empty */) {
		it = m_checks.erase(it);
	}

	// remove all things flagged as "need to play"
	for (Int i = 0; i < EVA_COUNT; ++i) {
		m_shouldPlay[i] = FALSE;
		m_linesFor[i].clear();	// Tiberium Project (17.13)
		m_placesFor[i].clear();	// Tiberium Project (17.20)
		m_anywhere[i] = FALSE;
	}

	// If we were previously disabled, re-enable ourselves.
	m_enabled = TRUE;
}

//-------------------------------------------------------------------------------------------------
void Eva::update()
{
	if (!m_enabled) {
		return;
	}

	m_localPlayer = rts::getObservedOrLocalPlayer();
	UnsignedInt frame = TheGameLogic->getFrame();

	// Don't update for the first few frames. This way, we don't have to deal with our initial power
	// being 0, etc.
	if (frame < 2) {
		return;
	}

	for (Int mesg = (Int)EVA_FIRST; mesg < (Int)EVA_COUNT; ++mesg) {
		// Tiberium Project @feature (17.13) a message asked for with lines of its own (setShouldPlayLine): each line its own
		// check, waiting only for the same line
		if (!m_linesFor[mesg].empty()) {
			if (messageShouldPlay((EvaMessage)mesg, frame)) {
				for (size_t i = 0; i < m_linesFor[mesg].size(); ++i) {
					if (isTimeForLine((EvaMessage)mesg, m_linesFor[mesg][i])) {
						playMessage((EvaMessage)mesg, frame, m_linesFor[mesg][i]);
					}
				}
			}
			continue;
		}
		// Tiberium Project @feature (17.20) asked for again while it waits unsaid: the waiting one stands for this one too, its
		// places with this one's (or anywhere)
		if (m_shouldPlay[mesg]) {
			for (EvaCheckVecIt wait = m_checks.begin(); wait != m_checks.end(); ++wait) {
				if (wait->m_evaInfo->m_message == (EvaMessage)mesg && !wait->m_alreadyPlayed && wait->m_line.isEmpty()) {
					if (m_anywhere[mesg])
						wait->m_places.clear();
					else if (!wait->m_places.empty())
						wait->m_places.insert(wait->m_places.end(), m_placesFor[mesg].begin(), m_placesFor[mesg].end());
					break;
				}
			}
		}
		if (isTimeForCheck((EvaMessage)mesg, frame)) {
			if (messageShouldPlay((EvaMessage)mesg, frame)) {
				playMessage((EvaMessage)mesg, frame);
			}
		}
	}

	processPlayingMessages(frame);
	m_localPlayer = nullptr;

	// Reset all of the flags that have been set to true that haven't actually been probed, because
	// they will need to trigger again to be valid messages.
	for (Int i = EVA_FIRST; i < EVA_COUNT; ++i) {
		m_shouldPlay[i] = FALSE;
		m_linesFor[i].clear();	// Tiberium Project (17.13)
		m_placesFor[i].clear();	// Tiberium Project (17.20)
		m_anywhere[i] = FALSE;
	}
}

//-------------------------------------------------------------------------------------------------
EvaMessage Eva::nameToMessage(const AsciiString& name)
{
	for (Int i = EVA_FIRST; i < EVA_COUNT; ++i) {
		if (name.compareNoCase(TheEvaMessageNames[i]) == 0) {
			return (EvaMessage) i;
		}
	}

	DEBUG_CRASH(("Invalid requested Eva message translation :%s: jkmcd", name.str()));
	return EVA_Invalid;
}

//-------------------------------------------------------------------------------------------------
AsciiString Eva::messageToName(EvaMessage message)
{
  if (message >= EVA_FIRST && message < EVA_COUNT)
		return TheEvaMessageNames[message];

	DEBUG_CRASH(("Invalid requested Eva message translation. jkmcd"));
	return AsciiString::TheEmptyString;
}

//-------------------------------------------------------------------------------------------------
EvaCheckInfo *Eva::newEvaCheckInfo(AsciiString name)
{
	EvaMessage mesg = nameToMessage(name);

	// Only return a new one if there isn't an existing one.
	EvaCheckInfoPtrVecIt it;
	for (it = m_allCheckInfos.begin(); it != m_allCheckInfos.end(); ++it) {
		if (*it && (*it)->m_message == mesg)
			return nullptr;
	}

	EvaCheckInfo *checkInfo = newInstance(EvaCheckInfo);
	m_allCheckInfos.push_back(checkInfo);
	checkInfo->m_message = mesg;
	return checkInfo;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the sides' sounds of an event defined again, ahead of the ones it had (the
// first of an event's sounds for the listener's side is the one played)
void Eva::addSideSounds(AsciiString name, const std::vector<EvaSideSounds> &sounds)
{
	const EvaMessage mesg = nameToMessage(name);
	for (EvaCheckInfoPtrVecIt it = m_allCheckInfos.begin(); it != m_allCheckInfos.end(); ++it) {
		if (*it && (*it)->m_message == mesg) {
			(*it)->m_evaSideSounds.insert((*it)->m_evaSideSounds.begin(), sounds.begin(), sounds.end());
			return;
		}
	}
}

//-------------------------------------------------------------------------------------------------
const EvaCheckInfo *Eva::getEvaCheckInfo(AsciiString name)
{
	EvaMessage mesg = nameToMessage(name);

	// Only return a new one if there isn't an existing one.
	EvaCheckInfoPtrVecIt it;
	for (it = m_allCheckInfos.begin(); it != m_allCheckInfos.end(); ++it) {
		if (*it && (*it)->m_message == mesg)
			return *it;
	}

	return nullptr;
}

//-------------------------------------------------------------------------------------------------
Bool Eva::setShouldPlayLine(EvaMessage messageToPlay, const AsciiString &line)
{
	if (messageToPlay < EVA_FIRST || messageToPlay >= EVA_COUNT || getEvaCheckInfo(messageToName(messageToPlay)) == nullptr)
		return FALSE;
	// (the announcer turned off by the map's script: said by no one, as its other messages)
	if (!m_enabled)
		return TRUE;
	m_linesFor[messageToPlay].push_back(line);
	setShouldPlay(messageToPlay);
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void Eva::setShouldPlay(EvaMessage messageToPlay)
{
	m_shouldPlay[messageToPlay] = TRUE;
	m_anywhere[messageToPlay] = TRUE;	// Tiberium Project (17.20)
	// Tiberium Project @feature (the test) which announcements the game asks for
	if( TiberiumTest::isActive() && messageToPlay >= EVA_FIRST && messageToPlay < EVA_COUNT )
		TiberiumTest::log( "frame %u: eva %s", TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0u, TheEvaMessageNames[messageToPlay] );

  // DEBUG_LOG( ( "Eva message %s play requested", messageToName( messageToPlay).str() ) );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.20)
//-------------------------------------------------------------------------------------------------
void Eva::setShouldPlayAt(EvaMessage messageToPlay, const Coord3D &where)
{
	if (messageToPlay < EVA_FIRST || messageToPlay >= EVA_COUNT)
		return;
	m_placesFor[messageToPlay].push_back(where);
	m_shouldPlay[messageToPlay] = TRUE;
	if( TiberiumTest::isActive() )
		TiberiumTest::log( "frame %u: eva %s at %.0f %.0f", TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0u,
			TheEvaMessageNames[messageToPlay], where.x, where.y );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (14.03) whether the side the player hears has a line for the message: the first of the
// event's sides that is the player's, as processPlayingMessages() picks it, with a sound
//-------------------------------------------------------------------------------------------------
Bool Eva::hasSideSound(EvaMessage message) const
{
	const Player *player = rts::getObservedOrLocalPlayer();
	if (player == nullptr)
		return FALSE;
	for (EvaCheckInfoPtrVec::const_iterator it = m_allCheckInfos.begin(); it != m_allCheckInfos.end(); ++it)
	{
		if (*it == nullptr || (*it)->m_message != message)
			continue;
		for (size_t i = 0; i < (*it)->m_evaSideSounds.size(); ++i)
		{
			if (player->getSide().compareNoCase((*it)->m_evaSideSounds[i].m_side) == 0)
				return !(*it)->m_evaSideSounds[i].m_soundNames.empty();
		}
		return FALSE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
void Eva::setEvaEnabled(Bool enabled)
{
	// clear out any waiting messages.
	for (Int i = EVA_FIRST; i < EVA_COUNT; ++i) {
		m_shouldPlay[i] = FALSE;
		m_linesFor[i].clear();	// Tiberium Project (17.13)
		m_placesFor[i].clear();	// Tiberium Project (17.20)
		m_anywhere[i] = FALSE;
	}
	m_enabled = enabled;
}

//-------------------------------------------------------------------------------------------------
Bool Eva::isTimeForCheck(EvaMessage messageToTest, UnsignedInt currentFrame) const
{
	EvaCheckVec::const_iterator it;
	for (it = m_checks.begin(); it != m_checks.end(); ++it) {
		if (it->m_evaInfo->m_message == messageToTest) {
			return FALSE;
		}
	}

	return TRUE;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.13)
//-------------------------------------------------------------------------------------------------
Bool Eva::isTimeForLine(EvaMessage messageToTest, const AsciiString &line) const
{
	EvaCheckVec::const_iterator it;
	for (it = m_checks.begin(); it != m_checks.end(); ++it) {
		if (it->m_evaInfo->m_message == messageToTest && it->m_line.compareNoCase(line) == 0) {
			return FALSE;
		}
	}

	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool Eva::messageShouldPlay(EvaMessage messageToTest, UnsignedInt currentFrame) const
{
	if (m_localPlayer == nullptr) {
		return FALSE;
	}

	static_assert(ARRAY_SIZE(s_shouldPlayFuncs) == EVA_COUNT, "Incorrect array size");

	m_messageBeingTested = messageToTest;
	return s_shouldPlayFuncs[messageToTest](m_localPlayer);
}

//-------------------------------------------------------------------------------------------------
Bool Eva::shouldPlayLowPower( Player *localPlayer )
{

	// @todo make eva sensitive to whether player can do anything about it...
	// "Low power, Low power, Low power, yadda yadda yadda..."
	//const ThingTemplate *chinaReactorTemplate = findTemplate(;
	//const ThingTemplate *americanReactorTemplate;
	//if ( chinaReactorTemplate && americanReactorTemplate )
	//{
	//	if ( ! (localPlayer->canBuild(chinaReactorTemplate) || localPlayer->canBuild(americanReactorTemplate)) )
	//		return FALSE
	//}


	return !localPlayer->getEnergy()->hasSufficientPower();
}

//-------------------------------------------------------------------------------------------------
Bool Eva::shouldPlayGenericHandler( Player * )
{
	if (TheEva->m_shouldPlay[TheEva->m_messageBeingTested]) {
		TheEva->m_shouldPlay[TheEva->m_messageBeingTested] = FALSE;
		return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
void Eva::playMessage(EvaMessage messageToTest, UnsignedInt currentFrame, const AsciiString &line)
{
	EvaCheck check;
	check.m_evaInfo = getEvaCheckInfo(Eva::messageToName(messageToTest));
	if (!check.m_evaInfo) {
		return;
	}

	check.m_timeForNextCheck = currentFrame + check.m_evaInfo->m_framesBetweenChecks;
	check.m_triggeredOnFrame = currentFrame;
	check.m_alreadyPlayed = FALSE;
	check.m_line = line;	// Tiberium Project (17.13) a line of its own, if asked with one
	if (!m_anywhere[messageToTest])	// Tiberium Project (17.20) where it was asked for, if only at places
		check.m_places = m_placesFor[messageToTest];

	m_checks.push_back(check);
}

//-------------------------------------------------------------------------------------------------
void Eva::processPlayingMessages(UnsignedInt currentFrame)
{
	// First pass, remove all the objects that can check after this frame.
	EvaCheckVecIt it;
	for (it = m_checks.begin(); it != m_checks.end(); /* empty */) {
		// These are requests that will be available next frame because they've played.
		if (it->m_timeForNextCheck <= currentFrame + 1 && it->m_alreadyPlayed) {
			it = m_checks.erase(it);
			continue;
		}

		// These are requests that never got a chance to play and have since expired.
		if (it->m_triggeredOnFrame + it->m_evaInfo->m_framesToExpire <= currentFrame && !it->m_alreadyPlayed) {
			it = m_checks.erase(it);
			continue;
		}

		++it;
	}

	// It's possible, although unlikely, that we removed everything in the list.
	if (m_checks.begin() == m_checks.end()) {
		return;
	}

	// If we're currently playing some audio, we're done.
	if (m_evaSpeech.isCurrentlyPlaying()) {
		return;
	}

	// Okay. No one is currently playing anything, so lets find an event and trigger it.
	EvaCheckVecIt storedIt = m_checks.end();

	UnsignedInt highestPriority = 0;
	for (it = m_checks.begin(); it != m_checks.end(); ++it) {
		if (it->m_evaInfo->m_priority > highestPriority && !it->m_alreadyPlayed) {
			storedIt = it;
			highestPriority = it->m_evaInfo->m_priority;
		}
	}

	// There wasn't anything waiting to play.
	if (storedIt == m_checks.end()) {
		return;
	}

	// We've got a winner!
	AsciiString side = rts::getObservedOrLocalPlayer()->getSide();
	Int numSides = storedIt->m_evaInfo->m_evaSideSounds.size();

  // clear it. If we can't find the side we want, don't play anything
  m_evaSpeech.setEventName(AsciiString::TheEmptyString);

	// Tiberium Project @feature (17.13) a line of its own in place of the side's (setShouldPlayLine)
	if (!storedIt->m_line.isEmpty()) {
		m_evaSpeech.setEventName(storedIt->m_line);
		numSides = 0;
	}

	for (Int i = 0; i < numSides; ++i) {
		if (side.compareNoCase(storedIt->m_evaInfo->m_evaSideSounds[i].m_side) == 0) {
			// Its this one.
			if (!storedIt->m_evaInfo->m_evaSideSounds[i].m_soundNames.empty()) {
				Int soundToPlay = GameClientRandomValue(0, storedIt->m_evaInfo->m_evaSideSounds[i].m_soundNames.size() - 1);
				m_evaSpeech.setEventName(storedIt->m_evaInfo->m_evaSideSounds[i].m_soundNames[soundToPlay]);
			}
      break;
		}
	}

	// Tiberium Project @feature (17.20) SAGE's DONT_PLAY_IF_ON_SCREEN on the line chosen: left unsaid where every place it was asked
	// for is in the player's view (C&C4's unit lost and under attack), its repeat not started, so another can be said
	if (!storedIt->m_places.empty() && m_evaSpeech.getEventName().isNotEmpty() && TheAudio != nullptr) {
		const AudioEventInfo *line = TheAudio->findAudioEventInfo(m_evaSpeech.getEventName());
		if (line != nullptr && BitIsSet(line->m_control, AC_DONT_PLAY_IF_ON_SCREEN)) {
			Bool seen = TRUE;
			for (size_t i = 0; i < storedIt->m_places.size() && seen; ++i)
				seen = TheAudio->isOnScreen(storedIt->m_places[i]);
			if (seen) {
				if (TiberiumTest::isActive())
					TiberiumTest::log("frame %u: eva %s left unsaid (on screen)", currentFrame, messageToName(storedIt->m_evaInfo->m_message).str());
				m_checks.erase(storedIt);
				return;
			}
		}
	}

	// Update the entry
	storedIt->m_alreadyPlayed = true;
	storedIt->m_timeForNextCheck = currentFrame + storedIt->m_evaInfo->m_framesBetweenChecks;

	// Now that we correctly filter messages, we need to set the player index for who should hear the
	// sound to the local player.
	m_evaSpeech.setPlayerIndex(m_localPlayer->getPlayerIndex());

	m_evaSpeech.setPlayingHandle(TheAudio->addAudioEvent(&m_evaSpeech));
}

//-------------------------------------------------------------------------------------------------
/** Parses the name of an Eva message from an INI file */
//-------------------------------------------------------------------------------------------------
/*static*/void Eva::parseEvaMessageFromIni( INI * ini, void *instance, void *store, const void* userData )
{
  const char *token = ini->getNextToken();

  EvaMessage message = nameToMessage( token );
  if ( message == EVA_Invalid )
  {
    // debug message already displayed
    throw ERROR_BAD_INI;
  }

  *((EvaMessage *)store) = message;
}

//-------------------------------------------------------------------------------------------------
Eva *TheEva = nullptr;

