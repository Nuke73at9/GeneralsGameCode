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

// FILE: INIAudioEventInfo.cpp ////////////////////////////////////////////////////////////////////////
// Author: Colin Day, July 2002
// Desc:   Parsing AudioEvent, MusicTrack and DialogEvent INI entries
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/INI.h"
#include "Common/GameAudio.h"
#include "Common/AudioEventInfo.h"

AudioEventInfo::~AudioEventInfo()
{

}
// @todo: Get these functions unified.

//-------------------------------------------------------------------------------------------------
void INI::parseMusicTrackDefinition( INI* ini )
{
	AsciiString name;
	AudioEventInfo *track;

	// read the name
	const char* c = ini->getNextToken();
	name.set( c );

	track = TheAudio->newAudioEventInfo( name );
	if (!track) {
		return;
	}

	AudioEventInfo *defaultInfo = TheAudio->findAudioEventInfo("DefaultMusicTrack");
	if (defaultInfo) {
		(*track) = (*defaultInfo);
		TheAudio->addTrackName( name );
	}

	track->m_audioName = name;
	track->m_soundType = AT_Music;

	// parse the ini definition
	ini->initFromINI( track, track->getFieldParse() );
}

//-------------------------------------------------------------------------------------------------
void INI::parseAudioEventDefinition( INI* ini )
{
	AsciiString name;
	AudioEventInfo *track;

	// read the name
	const char* c = ini->getNextToken();
	name.set( c );

	track = TheAudio->newAudioEventInfo( name );
	if (!track) {
		return;
	}

	AudioEventInfo *defaultInfo = TheAudio->findAudioEventInfo("DefaultSoundEffect");
	if (defaultInfo) {
		(*track) = (*defaultInfo);
	}

	track->m_audioName = name;
	track->m_soundType = AT_SoundEffect;

	// parse the ini definition
	ini->initFromINI( track, track->getFieldParse() );
}

//-------------------------------------------------------------------------------------------------
void INI::parseDialogDefinition( INI* ini )
{
	AsciiString name;
	AudioEventInfo *track;

	// read the name
	const char* c = ini->getNextToken();
	name.set( c );

	track = TheAudio->newAudioEventInfo( name );
	if (!track) {
		return;
	}

	AudioEventInfo *defaultInfo = TheAudio->findAudioEventInfo("DefaultDialog");
	if (defaultInfo) {
		(*track) = (*defaultInfo);
	}

	track->m_audioName = name;
	track->m_soundType = AT_Streaming;

	// parse the ini definition
	ini->initFromINI( track, track->getFieldParse() );
}


//-------------------------------------------------------------------------------------------------
static void parseDelay( INI* ini, void *instance, void *store, const void* /*userData*/ );
static void parseNonInterruptibleTime( INI* ini, void *instance, void *store, const void* /*userData*/ );
static void parsePlayPercent( INI* ini, void *instance, void *store, const void* /*userData*/ );
static void parsePerFilePitchShift( INI* ini, void *instance, void *store, const void* /*userData*/ );
static void parseInitialDelay( INI* ini, void *instance, void *store, const void* /*userData*/ );
static void parseSoundWeights( INI* ini, void *instance, void *store, const void* /*userData*/ );
static void parsePitchShift( INI* ini, void *instance, void *store, const void* /*userData*/ );

//-------------------------------------------------------------------------------------------------
const FieldParse AudioEventInfo::m_audioEventInfo[] =
{
	{ "Filename",							INI::parseAsciiString,		nullptr,								offsetof( AudioEventInfo, m_filename) },
	{ "Volume",								INI::parsePercentToReal,	nullptr,								offsetof( AudioEventInfo, m_volume ) },
	{ "VolumeShift",					INI::parsePercentToReal,	nullptr,								offsetof( AudioEventInfo, m_volumeShift ) },
	{ "MinVolume",						INI::parsePercentToReal,	nullptr,								offsetof( AudioEventInfo, m_minVolume ) },
	{ "PitchShift",						parsePitchShift,					nullptr,								0 },
	{ "Delay",								parseDelay,								nullptr,								0 },
	{ "Limit",								INI::parseInt,						nullptr,								offsetof( AudioEventInfo, m_limit ) },
	{ "LoopCount",						INI::parseInt,						nullptr,								offsetof( AudioEventInfo, m_loopCount ) },
	{ "Priority",							INI::parseIndexList,			theAudioPriorityNames,	offsetof( AudioEventInfo, m_priority ) },
	{ "Type",									INI::parseBitString32,		theSoundTypeNames,			offsetof( AudioEventInfo, m_type ) },
	{ "Control",							INI::parseBitString32,		theAudioControlNames,	offsetof( AudioEventInfo, m_control ) },
	{ "Sounds",								INI::parseSoundsList,			nullptr,								offsetof( AudioEventInfo, m_sounds ) },
	{ "SoundsNight",					INI::parseSoundsList,			nullptr,								offsetof( AudioEventInfo, m_soundsNight ) },
	{ "SoundsEvening",				INI::parseSoundsList,			nullptr,								offsetof( AudioEventInfo, m_soundsEvening ) },
	{ "SoundsMorning",				INI::parseSoundsList,			nullptr,								offsetof( AudioEventInfo, m_soundsMorning ) },
	{ "Attack",								INI::parseSoundsList,			nullptr,								offsetof( AudioEventInfo, m_attackSounds ) },
	{ "Decay",								INI::parseSoundsList,			nullptr,								offsetof( AudioEventInfo, m_decaySounds ) },
	{ "NonInterruptibleTime",	parseNonInterruptibleTime,	nullptr,							0 },	// Tiberium Project @feature (17.19)
	{ "PlayPercent",					parsePlayPercent,					nullptr,								0 },	// Tiberium Project @feature (17.20)
	{ "PerFileVolumeShift",		INI::parsePercentToReal,	nullptr,								offsetof( AudioEventInfo, m_perFileVolumeShift ) },
	{ "PerFilePitchShift",		parsePerFilePitchShift,		nullptr,								0 },
	{ "InitialDelay",					parseInitialDelay,				nullptr,								0 },
	{ "SoundWeights",					parseSoundWeights,				nullptr,								0 },	// Tiberium Project @feature (17.20)
	{ "LoopTime",							INI::parseInt,						nullptr,								offsetof( AudioEventInfo, m_loopTimeMs ) },	// Tiberium Project @feature (17.20) ms
	{ "SubmixSlider",					INI::parseIndexList,			theAudioSubmixSliderNames,	offsetof( AudioEventInfo, m_submixSlider ) },	// Tiberium Project @feature (17.18)
	{ "AlsoPlay",							INI::parseAsciiStringVector,	nullptr,							offsetof( AudioEventInfo, m_alsoPlay ) },	// Tiberium Project @feature
	{ "MinRange",							INI::parseReal,						nullptr,								offsetof( AudioEventInfo, m_minDistance) },
	{ "MaxRange",							INI::parseReal,						nullptr,								offsetof( AudioEventInfo, m_maxDistance) },
	{ "LowPassCutoff",				INI::parsePercentToReal,	nullptr,								offsetof( AudioEventInfo, m_lowPassFreq) },
	{ nullptr, nullptr, nullptr, 0 }
};

//-------------------------------------------------------------------------------------------------
static void parseDelay( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;

	Int min = ini->scanInt(ini->getNextToken());
	Int max = ini->scanInt(ini->getNextToken());

	DEBUG_ASSERTCRASH( min >= 0 && max >= min, ("Bad delay values for audio event %s", attribs->m_audioName.str()));
	attribs->m_delayMax = max;
	attribs->m_delayMin = min;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.19) "NonInterruptibleTime = min max", ms (SAGE's, AudioEventInfo.h)
static void parseNonInterruptibleTime( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;

	const Int lo = ini->scanInt(ini->getNextToken());
	const Int hi = ini->scanInt(ini->getNextToken());

	DEBUG_ASSERTCRASH( lo >= 0 && hi >= lo, ("Bad non-interruptible time for audio event %s", attribs->m_audioName.str()));
	attribs->m_nonInterruptibleMin = lo > 0 ? lo : 0;
	attribs->m_nonInterruptibleMax = hi > attribs->m_nonInterruptibleMin ? hi : attribs->m_nonInterruptibleMin;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.20) "PlayPercent = n": the share of requests that play (SAGE's), kept as the share that does not
static void parsePlayPercent( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;
	const Int percent = ini->scanInt(ini->getNextToken());
	attribs->m_skipPercent = percent >= 100 ? 0 : ( percent <= 0 ? 100 : 100 - percent );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.20) "PerFilePitchShift = low high", percent (SAGE's; as PitchShift, drawn for each file)
static void parsePerFilePitchShift( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;
	const Real lo = ini->scanReal(ini->getNextToken());
	const Real hi = ini->scanReal(ini->getNextToken());
	DEBUG_ASSERTCRASH( lo > -100 && hi >= lo, ("Bad per-file pitch shift values for audio event %s", attribs->m_audioName.str()));
	attribs->m_perFilePitchShiftMin = 1.0f + lo / 100;
	attribs->m_perFilePitchShiftMax = 1.0f + hi / 100;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.20) "InitialDelay = min max", ms (SAGE's: before the first file only)
static void parseInitialDelay( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;
	const Int lo = ini->scanInt(ini->getNextToken());
	const Int hi = ini->scanInt(ini->getNextToken());
	DEBUG_ASSERTCRASH( lo >= 0 && hi >= lo, ("Bad initial delay values for audio event %s", attribs->m_audioName.str()));
	attribs->m_initialDelayMin = lo > 0 ? lo : 0;
	attribs->m_initialDelayMax = hi > attribs->m_initialDelayMin ? hi : attribs->m_initialDelayMin;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (17.20) "SoundWeights = w1 w2 ...": each of the Sounds' weight in turn (SAGE's, its default 1000 for
// any past the list), the chance of its file being the one played
static void parseSoundWeights( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;
	attribs->m_soundWeights.clear();
	for (const char *token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull())
	{
		const Int weight = ini->scanInt(token);
		attribs->m_soundWeights.push_back(weight > 0 ? weight : 0);
	}
}

//-------------------------------------------------------------------------------------------------
static void parsePitchShift( INI* ini, void *instance, void *store, const void* /*userData*/ )
{
	AudioEventInfo *attribs = (AudioEventInfo*) store;

	Real min = ini->scanReal(ini->getNextToken());
	Real max = ini->scanReal(ini->getNextToken());

	DEBUG_ASSERTCRASH( min > -100 && max >= min, ("Bad pitch shift values for audio event %s", attribs->m_audioName.str()));
	attribs->m_pitchShiftMin = 1.0f + min/100;
	attribs->m_pitchShiftMax = 1.0f + max/100;
}

// STATIC DEFINIITIONS ////////////////////////////////////////////////////////////////////////////

// Tiberium Project @feature (17.18) SAGE's slider names (AudioSubmixSlider)
const char *const theAudioSubmixSliderNames[] =
{
	"DEFAULT",
	"SOUNDFX",
	"VOICE",
	"MUSIC",
	"AMBIENT",
	"MOVIE",
	nullptr
};
static_assert(ARRAY_SIZE(theAudioSubmixSliderNames) == SUBMIX_COUNT + 1, "Incorrect array size");

const char *const theAudioPriorityNames[] =
{
	"LOWEST",
	"LOW",
	"NORMAL",
	"HIGH",
	"CRITICAL",
	"HIGHEST",		// Tiberium Project @feature (17.17) SAGE's, ranked below CRITICAL (audioPriorityRank)
	nullptr
};
static_assert(ARRAY_SIZE(theAudioPriorityNames) == AP_COUNT + 1, "Incorrect array size");

const char *const theSoundTypeNames[] =
{
	"UI",
	"WORLD",
	"SHROUDED",
	"GLOBAL",
	"VOICE",
	"PLAYER",
	"ALLIES",
	"ENEMIES",
	"EVERYONE",
	nullptr
};

const char *const theAudioControlNames[] =
{
	"LOOP",
	"RANDOM",
	"ALL",
	"POSTDELAY",
	"INTERRUPT",
	"FADE_ON_KILL",				// Tiberium Project @feature (17.16) SAGE's (AudioEventInfo.h)
	"FADE_ON_START",
	"IMMEDIATE_DECAY_ON_KILL",
	"ALLOW_KILL_MID_FILE",
	"DONT_PLAY_IF_ON_SCREEN",	// Tiberium Project @feature (17.20) SAGE's (AudioEventInfo.h)
	nullptr
};

