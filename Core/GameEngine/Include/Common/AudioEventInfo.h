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

// FILE: AudioEventInfo.h /////////////////////////////////////////////////////////////////////////
// AudioEventInfo structure
// Author: John K. McDonald, March 2002

#pragma once

#include "Common/AsciiString.h"
#include "Common/GameMemory.h"
#include "Common/STLTypedefs.h"

// DEFINES
#define NO_INTENSIVE_AUDIO_DEBUG

// FORWARD DECLARATIONS ///////////////////////////////////////////////////////////////////////////
struct FieldParse;

// USEFUL DECLARATIONS ////////////////////////////////////////////////////////////////////////////
enum AudioType CPP_11(: Int)
{
	AT_Music,
	AT_Streaming,
	AT_SoundEffect
};

extern const char* const theAudioPriorityNames[];
enum AudioPriority CPP_11(: Int)
{
	AP_LOWEST,
	AP_LOW,
	AP_NORMAL,
	AP_HIGH,
	AP_CRITICAL,
	// Tiberium Project @feature (17.17) SAGE's sixth, between HIGH and CRITICAL (Kane's Wrath's unit responses, C&C4's announcer
	// among others): last, so that the values saves and maps hold keep their meaning; compare by audioPriorityRank
	AP_HIGHEST,

	AP_COUNT
};

// Tiberium Project @feature (17.17) a priority's place in the order: AP_HIGHEST between AP_HIGH and AP_CRITICAL
inline Int audioPriorityRank( AudioPriority priority )
{
	return priority == AP_HIGHEST ? (Int)AP_CRITICAL : ( priority == AP_CRITICAL ? (Int)AP_CRITICAL + 1 : (Int)priority );
}

extern const char *const theSoundTypeNames[];
enum SoundType CPP_11(: Int)
{
	ST_UI										= 0x0001,
	ST_WORLD								= 0x0002,
	ST_SHROUDED							= 0x0004,
	ST_GLOBAL								= 0x0008,
	ST_VOICE								= 0x0010,
	ST_PLAYER								= 0x0020,
	ST_ALLIES								= 0x0040,
	ST_ENEMIES							= 0x0080,
	ST_EVERYONE							= 0x0100,
};

extern const char *const theAudioControlNames[];
enum AudioControl CPP_11(: Int)
{
	AC_LOOP									= 0x0001,
	AC_RANDOM								= 0x0002,
	AC_ALL									= 0x0004,
	AC_POSTDELAY						= 0x0008,
	AC_INTERRUPT						= 0x0010,
	// Tiberium Project @feature (17.16) SAGE's own, for C&C4's and Kane's Wrath's sound events: how a sound effect ends when
	// asked to stop (else it plays its file out and then its decay, as Zero Hour's do): faded out over the audio settings'
	// TimeToFadeAudio, or its file cut and its decay at once; and a fade in as it starts
	AC_FADE_ON_KILL					= 0x0020,
	AC_FADE_ON_START				= 0x0040,
	AC_IMMEDIATE_DECAY_ON_KILL		= 0x0080,
	AC_ALLOW_KILL_MID_FILE			= 0x0100,
	// Tiberium Project @feature (17.20) SAGE's: a sound about an object or a place in the player's view goes unplayed (C&C4's
	// announcer's unit lost and unit under attack, its Crawlers' deploy voice when they deploy at once)
	AC_DONT_PLAY_IF_ON_SCREEN		= 0x0200,
};

// Tiberium Project @feature (17.18) SAGE's SubmixSlider: which of the options' volume sliders a sound effect follows. DEFAULT
// (0, as a pooled event starts): its kind's, the sound or 3D sound slider. Zero Hour has three sliders, so SAGE's ambient one
// is the sound slider here and its movie one the voice slider, as the videos'
enum AudioSubmixSlider CPP_11(: Int)
{
	SUBMIX_DEFAULT,
	SUBMIX_SOUNDFX,
	SUBMIX_VOICE,
	SUBMIX_MUSIC,
	SUBMIX_AMBIENT,
	SUBMIX_MOVIE,

	SUBMIX_COUNT
};
extern const char *const theAudioSubmixSliderNames[];

class DynamicAudioEventInfo;

struct AudioEventInfo : public MemoryPoolObject
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( AudioEventInfo, "AudioEventInfo" )

public:
	AsciiString m_audioName;	// This name matches the name of the AudioEventRTS
	AsciiString m_filename;		// For music tracks, this is the filename of the track

	Real m_volume;						// Desired volume of this audio
	Real m_volumeShift;				// Desired volume shift of the audio
	Real m_minVolume;					// Clamped minimum value, useful when muting sound effects
	Real m_pitchShiftMin;			// minimum pitch shift value
	Real m_pitchShiftMax;			// maximum pitch shift value
	Int m_delayMin;						// minimum delay before we'll fire up another one of these
	Int m_delayMax;						// maximum delay before we'll fire up another one of these
	Int m_limit;							// Limit to the number of these sounds that can be fired up simultaneously
	Int m_loopCount;					// number of times to loop this sound

	AudioPriority m_priority;	// Priority of this sound
	UnsignedInt m_type;								// Type of sound
	UnsignedInt m_control;						// control of sound

	std::vector<AsciiString> m_soundsMorning;	// Sounds to play in the wee hours of the morning
	std::vector<AsciiString> m_sounds;				// Default sounds to play
	std::vector<AsciiString> m_soundsNight;		// Sounds to play at night
	std::vector<AsciiString> m_soundsEvening;	// Sounds to play in the evening

	std::vector<AsciiString> m_attackSounds;
	std::vector<AsciiString> m_decaySounds;

	// Tiberium Project @feature the events played with this one, each by its own settings (AlsoPlay: C&C4's
	// Multisounds, a unit's voice line with the servo sound under it)
	std::vector<AsciiString> m_alsoPlay;

	Real m_lowPassFreq;			// When performing low pass filters, what is the maximum frequency heard, expressed as a percentage?
	Real m_minDistance;			// less than this distance and the sound behaves as though it is at minDistance
	Real m_maxDistance;			// greater than this distance and the sound behaves as though it is muted

	AudioType m_soundType;	// This should be either Music, Streaming or SoundEffect

	Int m_submixSlider;			///< Tiberium Project @feature (17.18) the volume slider it follows (an AudioSubmixSlider)
	// Tiberium Project @feature (17.19) SAGE's NonInterruptibleTime, ms (0: none): for that long after it starts (drawn between
	// the two) an INTERRUPT sound at its limit is not cut for a new one of its kind, which then goes unplayed
	Int m_nonInterruptibleMin;
	Int m_nonInterruptibleMax;
	// Tiberium Project @feature (17.20) SAGE's PlayPercent as the share not played (0: always played, as an event starts), its
	// PerFileVolumeShift and PerFilePitchShift (drawn for each file it plays; 0: none) and InitialDelay (ms, before its first)
	Int m_skipPercent;
	Real m_perFileVolumeShift;
	Real m_perFilePitchShiftMin;
	Real m_perFilePitchShiftMax;
	Int m_initialDelayMin;
	Int m_initialDelayMax;
	// Tiberium Project @feature (17.20) SAGE's file weights, each of m_sounds's chance in turn (empty: all alike, as Zero Hour's),
	// and its LoopTime, ms: a loop asked to stop that long after it starts playing, as its owner would (0: none)
	std::vector<Int> m_soundWeights;
	Int m_loopTimeMs;


  // DynamicAudioEventInfo interfacing functions
  virtual Bool isLevelSpecific() const { return false; } ///< If true, this sound is only defined on the current level and can be deleted when that level ends
  virtual DynamicAudioEventInfo * getDynamicAudioEventInfo() { return nullptr; }  ///< If this object is REALLY a DynamicAudioEventInfo, return a pointer to the derived class
  virtual const DynamicAudioEventInfo * getDynamicAudioEventInfo() const { return nullptr; } ///< If this object is REALLY a DynamicAudioEventInfo, return a pointer to the derived class

  /// Is this a permanent sound? That is, if I start this sound up, will it ever end
  /// "on its own" or only if I explicitly kill it?
  // Tiberium Project @feature (17.20) a loop with a LoopTime ends on its own
  Bool isPermanentSound() const { return BitIsSet( m_control, AC_LOOP ) && (m_loopCount == 0 ) && m_loopTimeMs <= 0;  }

	static const FieldParse m_audioEventInfo[];		///< the parse table for INI definition
	const FieldParse *getFieldParse() const { return m_audioEventInfo; }
};
