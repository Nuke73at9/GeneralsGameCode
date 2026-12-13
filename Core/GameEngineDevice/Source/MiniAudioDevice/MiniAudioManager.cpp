/*
**	Command & Conquer Generals(tm)
**	Copyright 2026 Stephan Vedder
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
//                                                                            //
//  (c) 2001-2003 Electronic Arts Inc.                                       //
//                                                                            //
////////////////////////////////////////////////////////////////////////////////

// FILE: MiniAudioManager.cpp
/*---------------------------------------------------------------------------*/
/* Project:    RTS3                                                          */
/* File name:  MiniAudioManager.cpp                                          */
/* Created:    Stephan Vedder (feliwir), June 2026                           */
/*             Adapted for GeneralsX Core architecture                       */
/* Desc:       Implementation for the MiniAudioManager, interfacing with    */
/*             the miniaudio Sound System.                                   */
/* Reference:  https://github.com/feliwir/CnC_Generals_Zero_Hour            */
/*---------------------------------------------------------------------------*/

#include "Lib/BaseType.h"
#define MINIAUDIO_IMPLEMENTATION
#include "MiniAudioDevice/MiniAudioManager.h"
#include "MiniAudioDevice/MiniAudioStream.h"

#include "Common/AudioAffect.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/AudioRequest.h"
#include "Common/AudioRandomValue.h"	// Tiberium Project (17.19) a voice's time not to be cut
#include "Common/AudioSettings.h"
#include "Common/AsciiString.h"
#include "Common/AudioEventInfo.h"
#include "Common/FileSystem.h"
#include "Common/GameCommon.h"
#include "Common/GameSounds.h"
#include "Common/CRCDebug.h"
#include "Common/GlobalData.h"
#include "Common/TiberiumTest.h"

#include "GameClient/DebugDisplay.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameClient/VideoPlayer.h"
#include "GameClient/View.h"

#include <atomic>

#include "GameLogic/GameLogic.h"
#include "GameLogic/TerrainLogic.h"
// GeneralsX @bugfix fbraz3 24/06/2026 Save and restore FPU precision mode when calling audio manager entrypoints.
#include "GameLogic/FPUControl.h"

#include "Common/file.h"
#include "VideoDevice/FFmpeg/FFmpegFile.h"

extern "C" {
#include <libavcodec/avcodec.h>
}

#include <chrono>

#ifdef _INTERNAL
//#pragma optimize("", off)
#endif

enum { INFINITE_LOOP_COUNT = 1000000 };

// Tiberium Project @bugfix the audio's own clock: the real milliseconds since the last audio update. A
// sound's delay and a fade (TimeToFadeAudio, in frames of the original game's 30 a second) used to count
// one frame per update, and the game updates once per drawn frame: at 165 frames a second a one-second
// fade of the music lasted a fifth of one, and a delayed voice came five times early.
static Real s_audioUpdateMs = MSEC_PER_LOGICFRAME_REAL;

static void advanceAudioClock()
{
	static std::chrono::steady_clock::time_point s_last;
	static Bool s_started = FALSE;
	const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
	Real ms = MSEC_PER_LOGICFRAME_REAL;
	if (s_started)
		ms = (Real)std::chrono::duration<double, std::milli>(now - s_last).count();
	s_last = now;
	s_started = TRUE;
	// a hitch (a load, a breakpoint) counts as a moment, not as the whole fade gone
	s_audioUpdateMs = ms < 0.0f ? 0.0f : (ms > 250.0f ? 250.0f : ms);
}

// Callback functions for miniaudio's virtual file system
static ma_result vfsFileOpen(ma_vfs *pVFS, const char *filename, ma_uint32 mode, ma_vfs_file *pFile);
static ma_result vfsFileClose(ma_vfs *pVFS, ma_vfs_file file);
static ma_result vfsFileInfo(ma_vfs *pVFS, ma_vfs_file file, ma_file_info *pInfo);
static ma_result vfsFileRead(ma_vfs *pVFS, ma_vfs_file file, void *pBuffer, size_t bytesToRead, size_t *pBytesRead);
static ma_result vfsFileTell(ma_vfs *pVFS, ma_vfs_file file, ma_int64 *pCursor);
static ma_result vfsFileSeek(ma_vfs *pVFS, ma_vfs_file file, ma_int64 offset, ma_seek_origin origin);

//-------------------------------------------------------------------------------------------------
MiniAudioManager::MiniAudioManager() :
	m_playbackDeviceCount(0),
	m_selectedPlaybackDevice(PROVIDER_ERROR),
	m_selectedSpeakerType(0),
	m_lastSelectedPlaybackDevice(PROVIDER_ERROR),
	m_binkHandle(NULL),
	m_pref3DProvider(AsciiString::TheEmptyString),
	m_prefSpeaker(AsciiString::TheEmptyString),
	m_sampleCacheBytes(0),
	m_sampleCacheClock(0)
{
}

//-------------------------------------------------------------------------------------------------
MiniAudioManager::~MiniAudioManager()
{
	DEBUG_ASSERTCRASH(m_binkHandle == NULL, ("Leaked a Bink handle. Chuybregts"));
	releaseHandleForBink();
	closeDevice();

	DEBUG_ASSERTCRASH(this == TheAudio, ("Umm...\n"));
	TheAudio = NULL;
}

//-------------------------------------------------------------------------------------------------
#if defined(_DEBUG) || defined(_INTERNAL)
AudioHandle MiniAudioManager::addAudioEvent(const AudioEventRTS *eventToAdd)
{
	ScopedFPUGuard fpuGuard;
	if (TheGlobalData->m_preloadReport) {
		if (!eventToAdd->getEventName().isEmpty()) {
			m_allEventsLoaded.insert(eventToAdd->getEventName());
		}
	}

	return AudioManager::addAudioEvent(eventToAdd);
}
#endif

#if defined(_DEBUG) || defined(_INTERNAL)
//-------------------------------------------------------------------------------------------------
void MiniAudioManager::audioDebugDisplay(DebugDisplayInterface *dd, void *, FILE *fp)
{
	std::list<PlayingAudio *>::iterator it;

	Coord3D lookPos;
	TheTacticalView->getPosition(&lookPos);
	lookPos.z = TheTerrainLogic->getGroundHeight(lookPos.x, lookPos.y);
	const Coord3D *mikePos = TheAudio->getListenerPosition();
	Coord3D distanceVector = TheTacticalView->get3DCameraPosition();
	distanceVector.sub(mikePos);

	if (dd)
	{
		dd->printf("MiniAudio version: %s    ", ma_version_string());
		dd->printf("Sound: %s    ", (isOn(AudioAffect_Sound) ? "Yes" : "No"));
		dd->printf("3DSound: %s    ", (isOn(AudioAffect_Sound3D) ? "Yes" : "No"));
		dd->printf("Speech: %s    ", (isOn(AudioAffect_Speech) ? "Yes" : "No"));
		dd->printf("Music: %s\n", (isOn(AudioAffect_Music) ? "Yes" : "No"));
		dd->printf("Channels Available: ");
		dd->printf("%d Sounds    ", m_sound->getAvailableSamples());
		dd->printf("Volume: ");
		dd->printf("Sound: %d    ", REAL_TO_INT(m_soundVolume * 100.0f));
		dd->printf("3DSound: %d    ", REAL_TO_INT(m_sound3DVolume * 100.0f));
		dd->printf("Speech: %d    ", REAL_TO_INT(m_speechVolume * 100.0f));
		dd->printf("Music: %d\n", REAL_TO_INT(m_musicVolume * 100.0f));
		dd->printf("Current 3D Provider: %s    ", TheAudio->getProviderName(getSelectedProvider()).str());
		dd->printf("Current Speaker Type: %s\n", TheAudio->translateUnsignedIntToSpeakerType(TheAudio->getSpeakerType()).str());
		dd->printf("Looking at: (%d,%d,%d) -- Microphone at: (%d,%d,%d)\n",
			(Int)lookPos.x, (Int)lookPos.y, (Int)lookPos.z, (Int)mikePos->x, (Int)mikePos->y, (Int)mikePos->z);
		dd->printf("Camera distance from microphone: %d -- Zoom Volume: %d%%\n",
			(Int)distanceVector.length(), (Int)(TheAudio->getZoomVolume() * 100.0f));
		dd->printf("-----------------------------------------------------------\n");
		dd->printf("Playing Audio:\n");

		int i = 0;
		for (it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
			PlayingAudio *playing = *it;
			if (!playing || !playing->m_audioEventRTS) continue;
			AsciiString fn = playing->m_audioEventRTS->getFilename();
			fn = fn.reverseFind('\\') + 1;
			Real volume = 100.0f * getEffectiveVolume(playing->m_audioEventRTS);
			dd->printf("%2d: %-20s - (%s) Volume: %d\n", i++,
				playing->m_audioEventRTS->getEventName().str(), fn.str(), REAL_TO_INT(volume));
		}
	}

	if (fp)
	{
		fprintf(fp, "MiniAudio version: %s\n", ma_version_string());
	}
}
#endif

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::init()
{
	ScopedFPUGuard fpuGuard;
	AudioManager::init();
#ifdef INTENSE_DEBUG
	return;
#endif
	openDevice();
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::postProcessLoad()
{
	AudioManager::postProcessLoad();
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::reset()
{
#if defined(_DEBUG) || defined(_INTERNAL)
	dumpAllAssetsUsed();
	m_allEventsLoaded.clear();
#endif

	AudioManager::reset();
	stopAllAudioImmediately();
	// GeneralsX @bugfix coolswood 18/07/2026 Restart sound groups in reset() to fix silent audio after loadGame.
	// stopAllAudioImmediately() releases individual PlayingAudio entries but does not touch the four
	// ma_sound_group nodes. If a prior pauseAudio() had stopped them (e.g. via the ESC menu used to pick
	// "Load"), they remain stopped across loadGame(). New sounds attach to the stopped groups via
	// ma_sound_init_from_data_source() and are then silently reaped by processPlayingList() because
	// ma_sound_is_playing() returns false — the user observes "no sound until ESC toggled", since the
	// pause/unpause cycle finally calls resumeAudio() -> ma_sound_group_start(). Restart the groups here
	// so audio works immediately after a save load. Guarded by the per-type *On flags: if the device
	// never opened (openDevice bailed out), the groups were never ma_sound_group_init'd, so touching
	// them would be unsafe.
	if (m_soundOn || m_sound3DOn || m_speechOn || m_musicOn) {
		resumeAudio(AudioAffect_All);
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::update()
{
	ScopedFPUGuard fpuGuard;

	AudioManager::update();
	advanceAudioClock();
	setDeviceListenerPosition();
	processRequestList();
	processPlayingList();
	processFadingList();
	processStoppedList();
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::stopAudio(AudioAffect which)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	if (BitIsSet(which, AudioAffect_Sound))
		ma_sound_group_stop(&m_soundGroup);
	if (BitIsSet(which, AudioAffect_Sound3D))
		ma_sound_group_stop(&m_sound3DGroup);
	if (BitIsSet(which, AudioAffect_Speech))
		ma_sound_group_stop(&m_speechGroup);
	if (BitIsSet(which, AudioAffect_Music))
		ma_sound_group_stop(&m_musicGroup);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::pauseAudio(AudioAffect which)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	if (BitIsSet(which, AudioAffect_Sound))
		ma_sound_group_stop(&m_soundGroup);
	if (BitIsSet(which, AudioAffect_Sound3D))
		ma_sound_group_stop(&m_sound3DGroup);
	if (BitIsSet(which, AudioAffect_Speech))
		ma_sound_group_stop(&m_speechGroup);
	if (BitIsSet(which, AudioAffect_Music))
		ma_sound_group_stop(&m_musicGroup);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::resumeAudio(AudioAffect which)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	if (BitIsSet(which, AudioAffect_Sound))
		ma_sound_group_start(&m_soundGroup);
	if (BitIsSet(which, AudioAffect_Sound3D))
		ma_sound_group_start(&m_sound3DGroup);
	if (BitIsSet(which, AudioAffect_Speech))
		ma_sound_group_start(&m_speechGroup);
	if (BitIsSet(which, AudioAffect_Music))
		ma_sound_group_start(&m_musicGroup);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::pauseAmbient(Bool shouldPause)
{
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::stopAllAmbientsBy(Object *obj)
{
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::stopAllAmbientsBy(Drawable *draw)
{
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @bugfix (17.14) the file of the part an event plays next (its attack, a sound or its decay), as Miles opens it
static AsciiString fileOfNextPortion(AudioEventRTS *event)
{
	switch (event->getNextPlayPortion())
	{
	case PP_Attack: return event->getAttackFilename();
	case PP_Decay: return event->getDecayFilename();
	default: return event->getFilename();
	}
}

// Tiberium Project @bugfix (17.14) a sound effect's pitch shift (PitchShift, drawn as the sound was asked for), as Miles sets it on
// each file it plays; MiniAudio played every sound at its recorded pitch
static void setPitchShift(ma_sound *sound, AudioEventRTS *event)
{
	const Real shift = event->getPitchShift();
	if (sound != NULL && shift > 0.0f && shift != 1.0f)
		ma_sound_set_pitch(sound, shift);
}

// Tiberium Project @feature (17.14, the test) each file a sound effect starts, with its part and pitch, when the test logs sounds
static void logPortion(AudioEventRTS *event, const AsciiString &fileName, Real volume)
{
	if (!TiberiumTest::logsSounds())
		return;
	static const char *const PARTS[] = { "attack", "sound", "decay", "done" };
	const Int part = (Int)event->getNextPlayPortion();
	TiberiumTest::log("frame %u: audio: %s plays its %s %s (pitch %.3f, volume %.3f)", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
		event->getEventName().str(), part >= 0 && part < 4 ? PARTS[part] : "?", fileName.str(), (double)event->getPitchShift(), (double)volume);
}

void MiniAudioManager::playAudioEvent(AudioRequest *req)
{
	AudioEventRTS *event = req->m_pendingEvent.Peek();
	if (!event) {
		return;
	}

	const AudioEventInfo *info = event->getAudioEventInfo();
	if (!info) {
		return;
	}

	// Tiberium Project @bugfix (17.14) its attack first where it has one (Miles's openFile by the part to play)
	AsciiString fileToPlay = info->m_soundType == AT_SoundEffect ? fileOfNextPortion(event) : event->getFilename();
	DEBUG_LOG(("MINIAUDIO: playAudioEvent '%s' type=%d file='%s'\n",
		event->getEventName().str(), info->m_soundType, fileToPlay.str()));

	std::list<PlayingAudio *>::iterator it;

	AudioHandle handleToKill = event->getHandleToKill();
	PlayingAudio *audio = allocatePlayingAudio();
	audio->m_audioEventRTS = req->m_pendingEvent;
	// Tiberium Project @bugfix (17.14) a stop asked for while the sound waited to start: it plays once, as Miles has it
	audio->m_requestStop = req->m_requestStop;
	// Tiberium Project @feature (17.19) its time not to be cut (SAGE's NonInterruptibleTime), drawn as it starts
	if (info->m_nonInterruptibleMax > 0)
		audio->m_nonInterruptibleSec = GameAudioRandomValueReal((Real)info->m_nonInterruptibleMin, (Real)info->m_nonInterruptibleMax) / 1000.0f;

	// Kill existing sound if handleToKill is set
	Bool foundSoundToReplace = FALSE;
	if (handleToKill) {
		for (it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
			PlayingAudio *playing = (*it);
			if (!playing) continue;
			if (playing->m_audioEventRTS && playing->m_audioEventRTS->getPlayingHandle() == handleToKill)
			{
				// Tiberium Project @feature (the test, 17.17) a sound that takes another's voice (its own kind's at its limit, or
				// one of lower priority when none is free), logged
				if (TiberiumTest::logsSounds())
					TiberiumTest::log("frame %u: audio: %s takes the voice of %s", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
						event->getEventName().str(), playing->m_audioEventRTS->getEventName().str());
				releasePlayingAudio(playing);
				m_playingSounds.erase(it);
				foundSoundToReplace = TRUE;
				break;
			}
		}
	}

	// Tiberium Project @bugfix (17.22) a sound effect's voice found as Miles finds it (MilesAudioManager::playAudioEvent): the
	// sound it was to replace gone already, it goes unplayed, so that its limit holds; none free of its kind (the audio
	// settings' SampleCount3D or SampleCount2D), the one of lowest priority below its own gives way, and with none it goes
	// unplayed. MiniAudio has no voices of its own to run out of, so a sound that interrupts (let through before any voice
	// is counted) and each of several asked for in one frame played past the count: 137 3D sounds at once of 25 in a big
	// Kane's Wrath battle, while sounds that do not interrupt went unplayed for want of a voice
	if (info->m_soundType == AT_SoundEffect) {
		const Bool positional = event->isPositionalAudio();
		Bool voice = !handleToKill || foundSoundToReplace;
		if (voice && (positional ? getNumAvailable3DSamples() : getNumAvailable2DSamples()) == 0)
			voice = killLowestPrioritySoundImmediately(event) && (positional ? getNumAvailable3DSamples() : getNumAvailable2DSamples()) > 0;
		if (!voice) {
			if (TiberiumTest::logsSounds())
				TiberiumTest::log("frame %u: audio: %s culled (%s)", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
					event->getEventName().str(), !handleToKill || foundSoundToReplace ? (positional ? "no 3D voice to take" : "no 2D voice to take")
					: "the sound it was to replace has gone");
			releasePlayingAudio(audio);
			return;
		}
	}

	ma_sound_group *groupToUse = NULL;
	ma_uint32 flags = 0;
	selectGroupAndFlags(event, info, &groupToUse, &flags);

	// Abram's Personal Test @performance The file is decoded once and then shared from the sample cache.
	// Tiberium Project @feature (4/12) music streams instead (createSoundForEvent)
	if (!createSoundForEvent(info, fileToPlay, flags, groupToUse, audio)) {
		if (info->m_soundType == AT_Music && TiberiumTest::isActive())
			TiberiumTest::log("audio: music '%s' (%s) could not be played", event->getEventName().str(), fileToPlay.str());
		releasePlayingAudio(audio);
		return;
	}
	ma_sound *sound = audio->m_sound;
	ma_result result = MA_SUCCESS;

	switch (info->m_soundType)
	{
	case AT_Music:
	case AT_Streaming:
	{
		if ((info->m_soundType == AT_Streaming) && event->getUninterruptible()) {
			stopAllSpeech();
		}
		audio->m_type = PAT_Stream;
		if ((info->m_soundType == AT_Streaming) && event->getUninterruptible()) {
			setDisallowSpeech(TRUE);
		}
		break;
	}

	case AT_SoundEffect:
	{
		if (event->isPositionalAudio()) {
			audio->m_type = PAT_3DSample;
			if (event->getAudioEventInfo()->m_type & ST_GLOBAL) {
				ma_sound_set_min_distance(sound, TheAudio->getAudioSettings()->m_globalMinRange);
				ma_sound_set_max_distance(sound, TheAudio->getAudioSettings()->m_globalMaxRange);
			}
			else {
				ma_sound_set_min_distance(sound, event->getAudioEventInfo()->m_minDistance);
				ma_sound_set_max_distance(sound, event->getAudioEventInfo()->m_maxDistance);
			}
			const Coord3D *pos = event->getCurrentPosition();
			if (pos) {
				ma_sound_set_position(sound, pos->x, pos->y, pos->z);
			}

		}
		else {
			audio->m_type = PAT_Sample;

		}
		setPitchShift(sound, event);
		logPortion(event, fileToPlay, getEffectiveVolume(event));
		// Tiberium Project @feature (17.16) SAGE's FADE_ON_START: in over the audio settings' fade time (TimeToFadeAudio)
		if (info->m_control & AC_FADE_ON_START) {
			const Real fadeMs = getAudioSettings()->m_fadeAudioFrames * MSEC_PER_LOGICFRAME_REAL;
			if (fadeMs > 0.0f)
				ma_sound_set_fade_in_milliseconds(sound, 0.0f, 1.0f, (ma_uint64)fadeMs);
		}
		break;
	}
	}

	// GeneralsX @bugfix Mr. Meeseeks 19/06/2026 - Initialize volume using adjustPlayingVolume
	adjustPlayingVolume(audio);

	result = ma_sound_start(sound);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to start sound: %d for '%s'\n", result, fileToPlay.str()));
		releasePlayingAudio(audio);
		return;
	}

	m_playingSounds.push_back(audio);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::stopAudioEvent(AudioHandle handle)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	std::list<PlayingAudio *>::iterator it;

	// Handle special music stop commands
	if (handle == AHSV_StopTheMusic || handle == AHSV_StopTheMusicFade) {
		for (it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
			PlayingAudio *audio = (*it);
			if (!audio || !audio->m_audioEventRTS) continue;

			const AudioEventInfo *stopInfo = audio->m_audioEventRTS->getAudioEventInfo();
			if (stopInfo && stopInfo->m_soundType == AT_Music)
			{
				if (handle == AHSV_StopTheMusicFade)
					m_fadingAudio.push_back(audio);
				else
					releasePlayingAudio(audio);
				m_playingSounds.erase(it);
				break;
			}
		}
	}

	// Tiberium Project @bugfix (17.14) one still waiting to start is stopped there, as Miles does: a sound effect still plays
	// once (no loop), anything else is dropped
	for (auto rit = m_audioRequests.begin(); rit != m_audioRequests.end(); ++rit) {
		AudioRequest *req = (*rit);
		if (req && req->m_request == AR_Play && req->m_pendingEvent && req->m_pendingEvent->getPlayingHandle() == handle) {
			if (req->m_pendingEvent->getAudioEventInfo() && req->m_pendingEvent->getAudioEventInfo()->m_soundType == AT_SoundEffect) {
				req->m_requestStop = true;
			} else {
				deleteInstance(req);
				m_audioRequests.erase(rit);
			}
			return;
		}
	}

	// Find and mark the audio event for stopping
	for (it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *audio = (*it);
		if (!audio || !audio->m_audioEventRTS) continue;
		if (audio->m_audioEventRTS->getPlayingHandle() == handle) {
			audio->m_requestStop = true;
			if (TiberiumTest::logsSounds())
				TiberiumTest::log("frame %u: audio: %s asked to stop", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
					audio->m_audioEventRTS->getEventName().str());
			break;
		}
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::killAudioEventImmediately(AudioHandle audioEvent)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	// First look for it in the request list.
	std::list<AudioRequest *>::iterator ait;
	for (ait = m_audioRequests.begin(); ait != m_audioRequests.end(); ait++)
	{
		AudioRequest *req = (*ait);
		if (req && req->m_request == AR_Play && req->m_handleToInteractOn == audioEvent)
		{
			deleteInstance(req);
			ait = m_audioRequests.erase(ait);
			return;
		}
	}

	std::list<PlayingAudio *>::iterator it;
	for (it = m_playingSounds.begin(); it != m_playingSounds.end(); it++)
	{
		PlayingAudio *audio = (*it);
		if (!audio) continue;
		if (audio->m_audioEventRTS && audio->m_audioEventRTS->getPlayingHandle() == audioEvent)
		{
			releasePlayingAudio(audio);
			m_playingSounds.erase(it);
			return;
		}
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::pauseAudioEvent(AudioHandle handle)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	// TODO: implement individual sound pause
}

//-------------------------------------------------------------------------------------------------
PlayingAudio *MiniAudioManager::allocatePlayingAudio(void)
{
	PlayingAudio *aud = NEW PlayingAudio;
	return aud;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::releaseMiniAudioHandles(PlayingAudio *release)
{
	// Uninit sound BEFORE audio buffer — sound holds reference to buffer
	if (release->m_sound) {
		ma_sound_uninit(release->m_sound);
		free(release->m_sound);
		release->m_sound = NULL;
	}
	if (release->m_audioBuffer) {
		ma_audio_buffer_uninit(release->m_audioBuffer);
		free(release->m_audioBuffer);
		release->m_audioBuffer = NULL;
	}
	// Tiberium Project @feature (4/12) a streamed piece of music and its follow-up: the sound no longer reads them
	if (release->m_decoder) {
		ma_decoder_uninit(release->m_decoder);
		free(release->m_decoder);
		release->m_decoder = NULL;
	}
	if (release->m_followDecoder) {
		ma_decoder_uninit(release->m_followDecoder);
		free(release->m_followDecoder);
		release->m_followDecoder = NULL;
	}
	free(release->m_fileData);
	release->m_fileData = NULL;
	free(release->m_followData);
	release->m_followData = NULL;
	// The audio thread no longer reads the sample once the sound and buffer are gone.
	if (release->m_cachedSample) {
		releaseSample(release->m_cachedSample);
		release->m_cachedSample = NULL;
	}
	release->m_type = PAT_INVALID;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::releasePlayingAudio(PlayingAudio *release)
{
	if (!release) return;

	const AudioEventInfo *releaseInfo = release->m_audioEventRTS
		? release->m_audioEventRTS->getAudioEventInfo() : nullptr;

	if (releaseInfo && releaseInfo->m_soundType == AT_SoundEffect && release->m_sound) {
		if (release->m_type == PAT_Sample) {

		}
		else if (release->m_type == PAT_3DSample) {

		}
		// PAT_Stream and PAT_INVALID don't notify
	}

	releaseMiniAudioHandles(release);
	delete release;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::stopAllAudioImmediately(void)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	std::list<PlayingAudio *>::iterator it;
	PlayingAudio *playing;

	for (it = m_playingSounds.begin(); it != m_playingSounds.end(); ) {
		playing = *it;
		it = m_playingSounds.erase(it); // advance before release
		if (playing) releasePlayingAudio(playing);
	}

	for (it = m_fadingAudio.begin(); it != m_fadingAudio.end(); ) {
		playing = *it;
		it = m_fadingAudio.erase(it);
		if (playing) releasePlayingAudio(playing);
	}

	for (it = m_stoppedAudio.begin(); it != m_stoppedAudio.end(); ) {
		playing = *it;
		it = m_stoppedAudio.erase(it);
		if (playing) releasePlayingAudio(playing);
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::freeAllMiniAudioHandles(void)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	ma_engine_stop(&m_engine);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::adjustPlayingVolume(PlayingAudio *audio)
{
	if (!audio || !audio->m_audioEventRTS || !audio->m_sound) return;

	Real desiredVolume = audio->m_audioEventRTS->getVolume() * audio->m_audioEventRTS->getVolumeShift();
	// Tiberium Project @feature (17.18) a sound effect's own slider where it names one (SubmixSlider)
	if (audio->m_type == PAT_Sample) {
		ma_sound_set_volume(audio->m_sound, getSoundEffectSliderVolume(audio->m_audioEventRTS->getAudioEventInfo(), FALSE) * desiredVolume);
	}
	else if (audio->m_type == PAT_3DSample) {
		ma_sound_set_volume(audio->m_sound, getSoundEffectSliderVolume(audio->m_audioEventRTS->getAudioEventInfo(), TRUE) * desiredVolume);
	}
	else if (audio->m_type == PAT_Stream) {
		const AudioEventInfo *info = audio->m_audioEventRTS->getAudioEventInfo();
		if (info && info->m_soundType == AT_Music)
			ma_sound_set_volume(audio->m_sound, m_musicVolume * desiredVolume);
		else
			ma_sound_set_volume(audio->m_sound, m_speechVolume * desiredVolume);
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::stopAllSpeech(void)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	std::list<PlayingAudio *>::iterator it;
	for (it = m_playingSounds.begin(); it != m_playingSounds.end(); ) {
		PlayingAudio *playing = (*it);
		if (!playing) { ++it; continue; }

		if (playing->m_audioEventRTS && playing->m_audioEventRTS->getAudioEventInfo() &&
			playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_Streaming) {
			it = m_playingSounds.erase(it);
			releasePlayingAudio(playing);
		}
		else {
			++it;
		}
	}
}

//-------------------------------------------------------------------------------------------------
AsciiString MiniAudioManager::nextMusicTrack(void)
{
	AsciiString trackName;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getAudioEventInfo() &&
			playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_Music) {
			trackName = playing->m_audioEventRTS->getEventName();
		}
	}
	TheAudio->removeAudioEvent(AHSV_StopTheMusic);
	trackName = nextTrackName(trackName);
	AudioEventRTS newTrack(trackName);
	TheAudio->addAudioEvent(&newTrack);
	return trackName;
}

//-------------------------------------------------------------------------------------------------
AsciiString MiniAudioManager::prevMusicTrack(void)
{
	AsciiString trackName;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getAudioEventInfo() &&
			playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_Music) {
			trackName = playing->m_audioEventRTS->getEventName();
		}
	}
	TheAudio->removeAudioEvent(AHSV_StopTheMusic);
	trackName = prevTrackName(trackName);
	AudioEventRTS newTrack(trackName);
	TheAudio->addAudioEvent(&newTrack);
	return trackName;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isMusicPlaying(void) const
{
	return ma_sound_group_is_playing(&m_musicGroup) == MA_TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::hasMusicTrackCompleted(const AsciiString &trackName, Int numberOfTimes) const
{
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
AsciiString MiniAudioManager::getMusicTrackName(void) const
{
	for (auto ait = m_audioRequests.begin(); ait != m_audioRequests.end(); ++ait) {
		if ((*ait)->m_request != AR_Play || !(*ait)->m_pendingEvent) continue;
		if ((*ait)->m_pendingEvent->getAudioEventInfo()->m_soundType == AT_Music)
			return (*ait)->m_pendingEvent->getEventName();
	}
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getAudioEventInfo() &&
			playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_Music) {
			return playing->m_audioEventRTS->getEventName();
		}
	}
	return AsciiString::TheEmptyString;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::openDevice(void)
{
	if (!TheGlobalData->m_audioOn) {
		return;
	}

	ma_result result;
	ma_resource_manager_config resourceManagerConfig;
	ma_context_config contextConfig;
	ma_engine_config engineConfig;
	static ma_vfs_callbacks vfs = {};
	vfs.onOpen = vfsFileOpen;
	vfs.onClose = vfsFileClose;
	vfs.onInfo = vfsFileInfo;
	vfs.onRead = vfsFileRead;
	vfs.onTell = vfsFileTell;
	vfs.onSeek = vfsFileSeek;

	resourceManagerConfig = ma_resource_manager_config_init();
	resourceManagerConfig.pVFS = (ma_vfs *)&vfs;
	result = ma_resource_manager_init(&resourceManagerConfig, &m_resourceManager);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to initialize resource manager: %d\n", result));
		setOn(false, AudioAffect_All);
		return;
	}

	result = ma_log_init(NULL, &m_log);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to initialize log: %d\n", result));
		setOn(false, AudioAffect_All);
		return;
	}

	auto on_log = [](void *pUserData, ma_uint32 logLevel, const char *message) {
		DEBUG_LOG(("miniaudio [%s]: %s", ma_log_level_to_string(logLevel), message));
	};
	ma_log_register_callback(&m_log, ma_log_callback_init(on_log, NULL));

	contextConfig = ma_context_config_init();
	contextConfig.pLog = &m_log;

	result = ma_context_init(NULL, 0, &contextConfig, &m_context);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to initialize context: %d\n", result));
		setOn(false, AudioAffect_All);
		return;
	}

	result = ma_context_get_devices(&m_context, &m_playbackDevices, &m_playbackDeviceCount, NULL, NULL);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to enumerate devices: %d\n", result));
		ma_context_uninit(&m_context);
		setOn(false, AudioAffect_All);
		return;
	}

	engineConfig = ma_engine_config_init();
	engineConfig.pResourceManager = &m_resourceManager;

	result = ma_engine_init(&engineConfig, &m_engine);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to initialize engine: %d\n", result));
		setOn(false, AudioAffect_All);
		return;
	}

	ma_sound_group_init(&m_engine, 0, NULL, &m_musicGroup);
	ma_sound_group_init(&m_engine, 0, NULL, &m_soundGroup);
	ma_sound_group_init(&m_engine, 0, NULL, &m_sound3DGroup);
	ma_sound_group_init(&m_engine, 0, NULL, &m_speechGroup);

	fprintf(stderr, "AUDIO: MiniAudio backend loaded - version %s, device: %s, playback devices: %d\n",
		ma_version_string(),
		m_playbackDeviceCount > 0 ? m_playbackDevices[0].name : "default",
		m_playbackDeviceCount);

	TheAudio->refreshCachedVariables();
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::closeDevice(void)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	// Stop all audio first to prevent use-after-free in audio callbacks
	stopAllAudioImmediately();

	ma_sound_group_uninit(&m_speechGroup);
	ma_sound_group_uninit(&m_sound3DGroup);
	ma_sound_group_uninit(&m_soundGroup);
	ma_sound_group_uninit(&m_musicGroup);
	ma_engine_uninit(&m_engine);
	ma_resource_manager_uninit(&m_resourceManager);
	ma_context_uninit(&m_context);
	ma_log_uninit(&m_log);

	clearSampleCache();
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isCurrentlyPlaying(AudioHandle handle)
{
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getPlayingHandle() == handle)
			return true;
	}
	for (auto ait = m_audioRequests.begin(); ait != m_audioRequests.end(); ++ait) {
		AudioRequest *req = *ait;
		if (req && req->m_pendingEvent && req->m_pendingEvent->getPlayingHandle() == handle)
			return true;
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (08.25) a playing positional sound moved: the device takes its event's place every frame
// (getCurrentPositionFromEvent), so the event's own place is all there is to change
Bool MiniAudioManager::setPlayingAudioPosition(AudioHandle handle, const Coord3D *pos)
{
	if (pos == nullptr)
		return FALSE;
	for (std::list<PlayingAudio *>::iterator it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getPlayingHandle() == handle) {
			if (!playing->m_audioEventRTS->isPositionalAudio())
				return FALSE;
			playing->m_audioEventRTS->setPosition(pos);
			return TRUE;
		}
	}

	// (a sound asked for this frame, not playing yet: its event takes the place, as it was to start there)
	for (std::list<AudioRequest *>::iterator ait = m_audioRequests.begin(); ait != m_audioRequests.end(); ++ait) {
		AudioRequest *req = *ait;
		if (req && req->m_pendingEvent && req->m_pendingEvent->getPlayingHandle() == handle) {
			if (!req->m_pendingEvent->isPositionalAudio())
				return FALSE;
			req->m_pendingEvent->setPosition(pos);
			return TRUE;
		}
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature how far a playing sound has got (its cursor), or -1 when it isn't playing yet or any more;
// of a stream gone on into its follow-up, how far the follow-up has got
Real MiniAudioManager::getPlayingSeconds(AudioHandle handle, Bool *inFollowUp)
{
	if (inFollowUp != NULL)
		*inFollowUp = FALSE;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_sound && playing->m_audioEventRTS && playing->m_audioEventRTS->getPlayingHandle() == handle) {
			if (playing->m_decoder != NULL) {
				// (the chain's current part, set by the audio thread: a pointer, read whole)
				ma_data_source *current = ma_data_source_get_current(playing->m_decoder);
				if (current == NULL)
					return -1.0f;
				ma_uint64 frames = 0;
				ma_uint32 rate = 0;
				if (ma_data_source_get_cursor_in_pcm_frames(current, &frames) != MA_SUCCESS
					|| ma_data_source_get_data_format(current, NULL, NULL, &rate, NULL, 0) != MA_SUCCESS || rate == 0)
					return -1.0f;
				if (inFollowUp != NULL)
					*inFollowUp = current == (ma_data_source *)playing->m_followDecoder;
				return (Real)((double)frames / (double)rate);
			}
			float cursor = 0.0f;
			if (ma_sound_get_cursor_in_seconds(playing->m_sound, &cursor) == MA_SUCCESS)
				return (Real)cursor;
			return -1.0f;
		}
	}
	return -1.0f;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (4/12) a music file read whole into memory (the audio thread reads only that, never the file
// system) and a decoder over it, f32 at the file's own channels and rate
namespace
{
	Bool openMusicDecoder(const AsciiString &fileName, ma_decoder **decoderOut, void **dataOut)
	{
		File *file = TheFileSystem->openFile(fileName.str(), File::READ | File::BINARY);
		if (file == NULL)
			return FALSE;
		const Int size = file->size();
		void *data = size > 0 ? malloc((size_t)size) : NULL;
		const Bool read = data != NULL && file->read(data, size) == size;
		file->close();
		if (!read) {
			free(data);
			return FALSE;
		}
		ma_decoder *decoder = (ma_decoder *)malloc(sizeof(ma_decoder));
		ma_decoder_config config = ma_decoder_config_init(ma_format_f32, 0, 0);
		if (decoder == NULL || ma_decoder_init_memory(data, (size_t)size, &config, decoder) != MA_SUCCESS) {
			free(decoder);
			free(data);
			return FALSE;
		}
		*decoderOut = decoder;
		*dataOut = data;
		return TRUE;
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (4/12) a streamed piece of music goes on into the follow-up's file when it ends, and the
// follow-up loops if asked, read on by the audio thread with no gap (measured: the samples match the two files decoded one
// after the other, through the junction and the loop). The follow-up is made whole before the piece is pointed at it.
Bool MiniAudioManager::setMusicFollowUp(AudioHandle handle, const AsciiString &eventName, Bool loop)
{
	ScopedFPUGuard fpuGuard;
	PlayingAudio *playing = NULL;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if (*it && (*it)->m_sound && (*it)->m_audioEventRTS && (*it)->m_audioEventRTS->getPlayingHandle() == handle) {
			playing = *it;
			break;
		}
	}
	if (playing == NULL || playing->m_decoder == NULL || playing->m_followDecoder != NULL || playing->m_requestStop
		|| ma_sound_at_end(playing->m_sound) || eventName.isEmpty())
		return FALSE;

	AudioEventRTS follow(eventName);
	getInfoForAudioEvent(&follow);
	if (follow.getAudioEventInfo() == NULL || follow.getAudioEventInfo()->m_soundType != AT_Music)
		return FALSE;
	follow.generateFilename();
	const AsciiString fileName = follow.getFilename();
	if (fileName.isEmpty())
		return FALSE;

	ma_decoder *decoder = NULL;
	void *data = NULL;
	if (!openMusicDecoder(fileName, &decoder, &data))
		return FALSE;
	// the same format, channels and rate as the piece: the sound converts only what it was made for
	ma_format formatA = ma_format_unknown, formatB = ma_format_unknown;
	ma_uint32 channelsA = 0, channelsB = 0, rateA = 0, rateB = 0;
	ma_data_source_get_data_format(playing->m_decoder, &formatA, &channelsA, &rateA, NULL, 0);
	ma_data_source_get_data_format(decoder, &formatB, &channelsB, &rateB, NULL, 0);
	if (formatA != formatB || channelsA != channelsB || rateA != rateB) {
		DEBUG_LOG(("MiniAudio: '%s' can't follow on: another format\n", fileName.str()));
		ma_decoder_uninit(decoder);
		free(decoder);
		free(data);
		return FALSE;
	}

	if (loop)
		ma_data_source_set_next(decoder, decoder);	// at its end the chain goes on into it again, from its start
	playing->m_followDecoder = decoder;
	playing->m_followData = data;
	std::atomic_thread_fence(std::memory_order_release);
	ma_data_source_set_next(playing->m_decoder, decoder);
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::notifyOfAudioCompletion(UnsignedInt audioCompleted, UnsignedInt flags)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	PlayingAudio *playing = findPlayingAudioFrom(audioCompleted, flags);
	if (!playing) return;
	if (!playing->m_audioEventRTS || !playing->m_audioEventRTS->getAudioEventInfo()) return;

	if (getDisallowSpeech() && playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_Streaming)
		setDisallowSpeech(FALSE);

	if (playing->m_audioEventRTS->getAudioEventInfo()->m_control & AC_LOOP) {
		if (playing->m_audioEventRTS->getNextPlayPortion() == PP_Attack)
			playing->m_audioEventRTS->setNextPlayPortion(PP_Sound);
		if (playing->m_audioEventRTS->getNextPlayPortion() == PP_Sound) {
			playing->m_audioEventRTS->decreaseLoopCount();
			if (startNextLoop(playing)) return;
		}
	}
}

//-------------------------------------------------------------------------------------------------
PlayingAudio *MiniAudioManager::findPlayingAudioFrom(UnsignedInt audioCompleted, UnsignedInt flags)
{
	ma_sound *sound = (ma_sound *)audioCompleted;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_sound == sound)
			return playing;
	}
	return NULL;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getProviderCount(void) const
{
	return m_playbackDeviceCount;
}

//-------------------------------------------------------------------------------------------------
AsciiString MiniAudioManager::getProviderName(UnsignedInt providerNum) const
{
	if (isOn(AudioAffect_Sound3D) && providerNum < m_playbackDeviceCount)
		return m_playbackDevices[providerNum].name;
	return AsciiString::TheEmptyString;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getProviderIndex(AsciiString providerName) const
{
	for (UnsignedInt i = 0; i < m_playbackDeviceCount; ++i) {
		if (providerName == m_playbackDevices[i].name)
			return i;
	}
	return PROVIDER_ERROR;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::selectProvider(UnsignedInt providerNdx) {}
void MiniAudioManager::unselectProvider(void) {}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getSelectedProvider(void) const
{
	return m_selectedPlaybackDevice;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::setSpeakerType(UnsignedInt speakerType) {}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getSpeakerType(void)
{
	return 0;
}

//-------------------------------------------------------------------------------------------------
void *MiniAudioManager::getHandleForBink(void)
{
	if (!m_binkHandle) {
		m_binkHandle = NEW MiniAudioStream;
		// Give the stream access to the engine
		static_cast<MiniAudioStream *>(m_binkHandle)->setEngine(&m_engine);
	}
	return m_binkHandle;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::releaseHandleForBink(void)
{
	if (m_binkHandle) {
		delete (MiniAudioStream *)m_binkHandle;
		m_binkHandle = NULL;
	}
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getNum2DSamples(void) const { return 0; }
UnsignedInt MiniAudioManager::getNum3DSamples(void) const { return 0; }
UnsignedInt MiniAudioManager::getNumStreams(void) const { return 0; }

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::doesViolateLimit(AudioEventRTS *event) const
{
	Int limit = event->getAudioEventInfo()->m_limit;
	if (limit == 0) return false;

	Int totalCount = 0;
	Int totalRequestCount = 0;
	// Tiberium Project @feature (17.19) the oldest that an interrupting sound may cut: past its NonInterruptibleTime (SAGE's;
	// none set, the oldest of all, as before)
	AudioHandle interruptible = 0;

	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if (!(*it)->m_audioEventRTS) continue;
		if ((*it)->m_audioEventRTS->getEventName() == event->getEventName()) {
			if (totalCount == 0)
				event->setHandleToKill((*it)->m_audioEventRTS->getPlayingHandle());
			if (interruptible == 0) {
				float played = 0.0f;
				if ((*it)->m_nonInterruptibleSec > 0.0f && (*it)->m_sound != NULL)
					ma_sound_get_cursor_in_seconds((*it)->m_sound, &played);
				if ((*it)->m_nonInterruptibleSec <= 0.0f || played >= (*it)->m_nonInterruptibleSec)
					interruptible = (*it)->m_audioEventRTS->getPlayingHandle();
			}
			++totalCount;
		}
	}
	for (auto arIt = m_audioRequests.begin(); arIt != m_audioRequests.end(); ++arIt) {
		AudioRequest *req = (*arIt);
		if (req && req->m_pendingEvent &&
			req->m_pendingEvent->getEventName() == event->getEventName()) {
			totalRequestCount++;
			totalCount++;
		}
	}

	if (event->getAudioEventInfo()->m_control & AC_INTERRUPT) {
		if (totalRequestCount < limit) {
			Int totalPlayingCount = totalCount - totalRequestCount;
			if (totalRequestCount + totalPlayingCount < limit) {
				event->setHandleToKill(0);
				return false;
			}
			// Tiberium Project @feature (17.19) none past its time not to be cut: this one goes unplayed
			if (interruptible == 0)
				return true;
			event->setHandleToKill(interruptible);
			return false;
		}
	}

	if (totalCount < limit) {
		event->setHandleToKill(0);
		return false;
	}
	return true;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isPlayingAlready(AudioEventRTS *event) const
{
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if (!(*it)->m_audioEventRTS) continue;
		if ((*it)->m_audioEventRTS->getEventName() == event->getEventName())
			return true;
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isObjectPlayingVoice(UnsignedInt objID) const
{
	if (objID == 0) return false;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if (!(*it)->m_audioEventRTS) continue;
		const AudioEventInfo *info = (*it)->m_audioEventRTS->getAudioEventInfo();
		if (info && (*it)->m_audioEventRTS->getObjectID() == objID && (info->m_type & ST_VOICE))
			return true;
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
AudioEventRTS *MiniAudioManager::findLowestPrioritySound(AudioEventRTS *event)
{
	AudioPriority priority = event->getAudioEventInfo()->m_priority;
	if (priority == AP_LOWEST) return NULL;

	AudioEventRTS *lowestPriorityEvent = NULL;
	AudioPriority lowestPriority = AP_LOWEST;

	// Tiberium Project @bugfix (4/12) a sample only gives way to one of its own kind (3D for a positional sound, else 2D),
	// as Miles kept them in lists of their own: the music and the speech are streams and never give way. Taken from the
	// whole list, a big battle's sounds stopped the music every few seconds (it started its loop again each time)
	const PlayingAudioType kind = event->isPositionalAudio() ? PAT_3DSample : PAT_Sample;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if ((*it)->m_type != kind) continue;
		AudioEventRTS *itEvent = (*it)->m_audioEventRTS.Peek();
		if (!itEvent) continue;
		const AudioEventInfo *itInfo = itEvent->getAudioEventInfo();
		if (!itInfo) continue;
		AudioPriority itPriority = itInfo->m_priority;
		// Tiberium Project @feature (17.17) by rank (SAGE's HIGHEST below CRITICAL)
		if (audioPriorityRank(itPriority) < audioPriorityRank(priority)) {
			if (!lowestPriorityEvent || audioPriorityRank(lowestPriority) > audioPriorityRank(itPriority)) {
				lowestPriorityEvent = itEvent;
				lowestPriority = itPriority;
				if (lowestPriority == AP_LOWEST) return lowestPriorityEvent;
			}
		}
	}
	return lowestPriorityEvent;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isPlayingLowerPriority(AudioEventRTS *event) const
{
	AudioPriority priority = event->getAudioEventInfo()->m_priority;
	if (priority == AP_LOWEST) return false;

	// Tiberium Project @bugfix (4/12) only a sample of the event's own kind (findLowestPrioritySound)
	const PlayingAudioType kind = event->isPositionalAudio() ? PAT_3DSample : PAT_Sample;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if ((*it)->m_type != kind) continue;
		if (!(*it)->m_audioEventRTS) continue;
		const AudioEventInfo *info = (*it)->m_audioEventRTS->getAudioEventInfo();
		// Tiberium Project @bugfix (17.22) only asks, as Miles does: the sound of lowest priority gives way as the new one
		// starts (playAudioEvent), not the first lower one found here, which may have ended by then
		if (info && audioPriorityRank(info->m_priority) < audioPriorityRank(priority))	// (17.17 by rank)
			return true;
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::killLowestPrioritySoundImmediately(AudioEventRTS *event)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	AudioEventRTS *lowestPriorityEvent = findLowestPrioritySound(event);
	if (!lowestPriorityEvent) return FALSE;

	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = (*it);
		if (!playing) continue;
		if (playing->m_audioEventRTS && playing->m_audioEventRTS.Peek() == lowestPriorityEvent) {
			// Tiberium Project @feature (the test, 17.22) the voice taken, logged as at a limit (playAudioEvent)
			if (TiberiumTest::logsSounds())
				TiberiumTest::log("frame %u: audio: %s takes the voice of %s", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
					event->getEventName().str(), lowestPriorityEvent->getEventName().str());
			releasePlayingAudio(playing);
			m_playingSounds.erase(it);
			return TRUE;
		}
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::adjustVolumeOfPlayingAudio(AsciiString eventName, Real newVolume)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getEventName() == eventName) {
			playing->m_audioEventRTS->setVolume(newVolume);
			adjustPlayingVolume(playing);
		}
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::removePlayingAudio(AsciiString eventName)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getEventName() == eventName) {
			it = m_playingSounds.erase(it);
			releasePlayingAudio(playing);
		}
		else { ++it; }
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::removeAllDisabledAudio(void)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ) {
		PlayingAudio *playing = *it;
		if (playing && playing->m_audioEventRTS && playing->m_audioEventRTS->getVolume() == 0.0f) {
			it = m_playingSounds.erase(it);
			releasePlayingAudio(playing);
		}
		else { ++it; }
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::processRequestList(void)
{
	for (auto it = m_audioRequests.begin(); it != m_audioRequests.end(); ) {
		AudioRequest *req = (*it);
		if (req == NULL) { continue; }

		if (!shouldProcessRequestThisFrame(req)) {
			adjustRequest(req);
			++it;
			continue;
		}

		if (!req->m_requiresCheckForSample || checkForSample(req))
			processRequest(req);

		deleteInstance(req);
		it = m_audioRequests.erase(it);
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::processPlayingList(void)
{
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ) {
		PlayingAudio *playing = (*it);
		if (!playing) {
			it = m_playingSounds.erase(it);
			continue;
		}

		// Check if sound was explicitly marked to stop
		// Tiberium Project @bugfix (17.14) a stream stops at once; a sound effect plays its file out and then its decay, with
		// no loop more (AudioRequest's "let the audio play and finish but stop looping", as Miles has it); a voice retired for a
		// delayed loop goes at once. MiniAudio cut every sound at once and played no decay
		const Bool playsOut = playing->m_type == PAT_Sample || playing->m_type == PAT_3DSample;
		if (playing->m_retire || (playing->m_requestStop && !playsOut) || playing->m_sound == NULL) {
			if (playing->m_sound) ma_sound_stop(playing->m_sound);
			it = m_playingSounds.erase(it);
			releasePlayingAudio(playing);
			continue;
		}

		// Tiberium Project @feature (17.20) SAGE's LoopTime: a loop asked to stop once it has played that long, as its owner would
		// (C&C4's fireball flame, played by an FX list, had none: it looped on for good); OpenAL the same
		if (playsOut && !playing->m_requestStop && playing->m_audioEventRTS && playing->m_audioEventRTS->passLoopTime(s_audioUpdateMs)) {
			playing->m_requestStop = true;
			if (TiberiumTest::logsSounds())
				TiberiumTest::log("frame %u: audio: %s has looped its time", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
					playing->m_audioEventRTS->getEventName().str());
		}

		// Tiberium Project @feature (17.16) SAGE's other ways a sound effect ends when asked to stop: faded out, looping on as it
		// fades (FADE_ON_KILL), or its file cut and its decay at once (IMMEDIATE_DECAY_ON_KILL, ALLOW_KILL_MID_FILE)
		if (playing->m_requestStop && !playing->m_killHandled && playing->m_audioEventRTS && playing->m_audioEventRTS->getAudioEventInfo()) {
			playing->m_killHandled = true;
			const Int control = playing->m_audioEventRTS->getAudioEventInfo()->m_control;
			if (control & AC_FADE_ON_KILL) {
				if (TiberiumTest::logsSounds())
					TiberiumTest::log("frame %u: audio: %s fades out", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
						playing->m_audioEventRTS->getEventName().str());
				playing->m_framesFaded = 0;
				m_fadingAudio.push_back(playing);
				it = m_playingSounds.erase(it);
				continue;
			}
			if (control & (AC_IMMEDIATE_DECAY_ON_KILL | AC_ALLOW_KILL_MID_FILE)) {
				if (TiberiumTest::logsSounds())
					TiberiumTest::log("frame %u: audio: %s cut for its decay", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
						playing->m_audioEventRTS->getEventName().str());
				if (playing->m_audioEventRTS->getNextPlayPortion() == PP_Attack)
					playing->m_audioEventRTS->setNextPlayPortion(PP_Sound);
				ma_sound_stop(playing->m_sound);
			}
		}

		// Check if sound has finished playing
		if (playing->m_sound && !ma_sound_is_playing(playing->m_sound)) {
			// Tiberium Project: a test run tells how far a music track got (a track cut short shows here)
			if (TiberiumTest::isActive() && playing->m_audioEventRTS && playing->m_audioEventRTS->getAudioEventInfo()
				&& playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_Music)
			{
				float cursor = 0.0f, length = 0.0f;
				ma_sound_get_cursor_in_seconds(playing->m_sound, &cursor);
				ma_sound_get_length_in_seconds(playing->m_sound, &length);
				// (a stream gone on into its follow-up: the follow-up's)
				ma_data_source *current = playing->m_decoder != NULL ? ma_data_source_get_current(playing->m_decoder) : NULL;
				const Bool inFollowUp = current != NULL && current == (ma_data_source *)playing->m_followDecoder;
				if (inFollowUp) {
					ma_data_source_get_cursor_in_seconds(current, &cursor);
					ma_data_source_get_length_in_seconds(current, &length);
				}
				TiberiumTest::log("audio: music '%s'%s stopped at %.1f of %.1f seconds%s", playing->m_audioEventRTS->getEventName().str(),
					inFollowUp ? " (its follow-up)" : "", cursor, length, ma_sound_at_end(playing->m_sound) ? "" : " (not at its end)");
			}
			// Abram's Personal Test @bugfix Run the completion logic (looping, speech lock) like the
			// Miles backend does from its completion callback. Looping sounds used to stop after one play.
			if (handleFinishedAudio(playing)) {
				++it;
				continue;
			}
			it = m_playingSounds.erase(it);
			releasePlayingAudio(playing);
			continue;
		}

		if (m_volumeHasChanged) {
			adjustPlayingVolume(playing);
		}

		// Update 3D position for positional sounds
		if (playing->m_type == PAT_3DSample && playing->m_audioEventRTS) {
			const Coord3D *pos = getCurrentPositionFromEvent(playing->m_audioEventRTS.Peek());
			if (pos && playing->m_sound) {
				ma_sound_set_position(playing->m_sound, pos->x, pos->y, pos->z);
			}
		}

		++it;
	}

	// Tiberium Project @feature (17.22, the test) the voices in use, the most in each second of the game, with the sound log on
	if (TiberiumTest::logsSounds() && TheGameLogic != NULL) {
		static UnsignedInt s_second = 0, s_most3D = 0, s_most2D = 0, s_mostStreams = 0, s_mostFading = 0;
		UnsignedInt n3D = 0, n2D = 0, nStreams = 0;
		for (auto c = m_playingSounds.begin(); c != m_playingSounds.end(); ++c) {
			if (*c == NULL)
				continue;
			if ((*c)->m_type == PAT_3DSample)
				++n3D;
			else if ((*c)->m_type == PAT_Sample)
				++n2D;
			else if ((*c)->m_type == PAT_Stream)
				++nStreams;
		}
		s_most3D = max(s_most3D, n3D);
		s_most2D = max(s_most2D, n2D);
		s_mostStreams = max(s_mostStreams, nStreams);
		s_mostFading = max(s_mostFading, (UnsignedInt)m_fadingAudio.size());
		const UnsignedInt second = TheGameLogic->getFrame() / LOGICFRAMES_PER_SECOND;
		if (second != s_second) {
			TiberiumTest::log("audio: second %u: most voices in use 3D %u of %d, 2D %u of %d, streams %u, fading %u", s_second, s_most3D,
				getAudioSettings()->m_sampleCount3D, s_most2D, getAudioSettings()->m_sampleCount2D, s_mostStreams, s_mostFading);
			s_second = second;
			s_most3D = n3D;
			s_most2D = n2D;
			s_mostStreams = nStreams;
			s_mostFading = (UnsignedInt)m_fadingAudio.size();
		}
	}

	if (m_volumeHasChanged) {
		m_volumeHasChanged = false;

		// GeneralsX @bugfix Push speech volume changes because movie audio bypasses the audio mixer
		if (TheVideoPlayer) {
			TheVideoPlayer->setVolume(getVolume(AudioAffect_Speech));
		}
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::processFadingList(void)
{
	for (auto it = m_fadingAudio.begin(); it != m_fadingAudio.end(); ) {
		PlayingAudio *playing = *it;
		if (!playing) {
			it = m_fadingAudio.erase(it);
			continue;
		}

		// m_framesFaded counts milliseconds here (the fade's frames are the original game's, 30 a second)
		const Real fadeMs = getAudioSettings()->m_fadeAudioFrames * MSEC_PER_LOGICFRAME_REAL;
		if (playing->m_framesFaded >= fadeMs) {
			if (TiberiumTest::logsSounds() && playing->m_audioEventRTS)
				TiberiumTest::log("frame %u: audio: %s faded out", TheGameLogic != NULL ? TheGameLogic->getFrame() : 0u,
					playing->m_audioEventRTS->getEventName().str());
			playing->m_requestStop = true;
			it = m_fadingAudio.erase(it);
			releasePlayingAudio(playing);
			continue;
		}

		// Tiberium Project @feature (17.16) a looping sound effect fading out after a stop request (FADE_ON_KILL) loops on
		// while it fades; one that has played out goes
		if (playing->m_sound && !ma_sound_is_playing(playing->m_sound) && playing->m_audioEventRTS
			&& playing->m_audioEventRTS->getAudioEventInfo() && playing->m_audioEventRTS->getAudioEventInfo()->m_soundType == AT_SoundEffect) {
			Bool more = FALSE;
			if ((playing->m_audioEventRTS->getAudioEventInfo()->m_control & AC_LOOP) && playing->m_audioEventRTS->hasMoreLoops()) {
				playing->m_audioEventRTS->generateFilename();
				playing->m_audioEventRTS->setNextPlayPortion(PP_Sound);
				more = playFileOn(playing, playing->m_audioEventRTS->getFilename());
			}
			if (!more) {
				it = m_fadingAudio.erase(it);
				releasePlayingAudio(playing);
				continue;
			}
		}

		playing->m_framesFaded += max((Int)1, (Int)(s_audioUpdateMs + 0.5f));
		Real volume = getEffectiveVolume(playing->m_audioEventRTS.Peek());
		volume *= fadeMs > 0.0f ? max(0.0f, 1.0f - playing->m_framesFaded / fadeMs) : 0.0f;

		if (playing->m_sound)
			ma_sound_set_volume(playing->m_sound, volume);

		++it;
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::processStoppedList(void)
{
	for (auto it = m_stoppedAudio.begin(); it != m_stoppedAudio.end(); ) {
		PlayingAudio *playing = *it;
		it = m_stoppedAudio.erase(it);
		if (playing) releasePlayingAudio(playing);
	}
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::shouldProcessRequestThisFrame(AudioRequest *req) const
{
	if (!req->m_pendingEvent) return true;
	if (req->m_pendingEvent->getDelay() < MSEC_PER_LOGICFRAME_REAL) return true;
	return false;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::adjustRequest(AudioRequest *req)
{
	if (!req->m_pendingEvent) return;
	req->m_pendingEvent->decrementDelay(s_audioUpdateMs);	// Tiberium Project @bugfix real time, not a frame
	req->m_requiresCheckForSample = true;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::checkForSample(AudioRequest *req)
{
	if (!req->m_pendingEvent) return true;
	if (req->m_pendingEvent->getAudioEventInfo() == NULL)
		getInfoForAudioEvent(req->m_pendingEvent.Peek());
	if (req->m_pendingEvent->getAudioEventInfo()->m_type != AT_SoundEffect)
		return true;
	return m_sound->canPlayNow(req->m_pendingEvent.Peek());
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::setHardwareAccelerated(Bool accel)
{
	AudioManager::setHardwareAccelerated(accel);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::setSpeakerSurround(Bool surround)
{
	AudioManager::setSpeakerSurround(surround);
}

//-------------------------------------------------------------------------------------------------
// Abram's Personal Test @performance Decoded sample cache.
//
// Every play used to open the file, decode all of it with FFmpeg and copy the PCM into a new buffer,
// on the game thread. Unit and weapon sounds play many times a second, which made both the game and
// the audio stutter. Now a file is decoded once; sounds read the cached PCM through ma_audio_buffer
// without copying it. Unused samples are dropped, oldest first, when the cache grows past its budget.
//-------------------------------------------------------------------------------------------------
namespace
{
	const size_t SAMPLE_CACHE_BUDGET_BYTES = 256 * 1024 * 1024;

	ma_format toMiniAudioFormat(AVSampleFormat format)
	{
		switch (av_get_packed_sample_fmt(format))
		{
		case AV_SAMPLE_FMT_U8: return ma_format_u8;
		case AV_SAMPLE_FMT_S16: return ma_format_s16;
		case AV_SAMPLE_FMT_S32: return ma_format_s32;
		case AV_SAMPLE_FMT_FLT: return ma_format_f32;
		default: return ma_format_unknown;
		}
	}

	std::string sampleCacheKey(const AsciiString &fileName)
	{
		std::string key(fileName.str());
		for (size_t i = 0; i < key.size(); ++i) {
			char c = key[i];
			if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
			else if (c == '/') c = '\\';
			key[i] = c;
		}
		return key;
	}

	// Decodes a whole file to interleaved PCM. Returns false when nothing could be decoded.
	Bool decodeFileToSample(const AsciiString &fileName, MiniAudioCachedSample *sample)
	{
		File *file = TheFileSystem->openFile(fileName.str());
		if (!file) {
			DEBUG_LOG(("MiniAudio: Failed to open file: %s\n", fileName.str()));
			return FALSE;
		}

		FFmpegFile *ffmpegFile = NEW FFmpegFile();
		if (!ffmpegFile->open(file)) {
			DEBUG_LOG(("MiniAudio: Failed to open FFmpeg file: %s\n", fileName.str()));
			delete ffmpegFile;
			return FALSE;
		}

		Bool formatError = FALSE;
		auto onFrame = [&](AVFrame *frame, int stream_idx, int stream_type, void *user_data) {
			if (stream_type != AVMEDIA_TYPE_AUDIO || formatError) return;

			const AVSampleFormat avFormat = static_cast<AVSampleFormat>(frame->format);
			const ma_format format = toMiniAudioFormat(avFormat);
			const ma_uint32 channels = (ma_uint32)frame->ch_layout.nb_channels;
			if (format == ma_format_unknown || channels == 0) {
				formatError = TRUE;
				return;
			}
			if (sample->m_format == ma_format_unknown) {
				sample->m_format = format;
				sample->m_channels = channels;
				sample->m_sampleRate = (ma_uint32)frame->sample_rate;
			}
			else if (sample->m_format != format || sample->m_channels != channels) {
				formatError = TRUE;
				return;
			}

			const int bytesPerSample = av_get_bytes_per_sample(avFormat);
			const size_t frameBytes = (size_t)frame->nb_samples * channels * bytesPerSample;
			if (frameBytes == 0) return;

			const size_t offset = sample->m_pcm.size();
			sample->m_pcm.resize(offset + frameBytes);
			ma_uint8 *dst = sample->m_pcm.data() + offset;

			if (av_sample_fmt_is_planar(avFormat)) {
				// Interleave the planes into the buffer in one pass.
				for (int s = 0; s < frame->nb_samples; ++s) {
					for (ma_uint32 c = 0; c < channels; ++c) {
						memcpy(dst, frame->data[c] + (size_t)s * bytesPerSample, bytesPerSample);
						dst += bytesPerSample;
					}
				}
			}
			else {
				memcpy(dst, frame->data[0], frameBytes);
			}
		};

		ffmpegFile->setFrameCallback(onFrame);
		ffmpegFile->setUserData(NULL);
		while (ffmpegFile->decodePacket()) {}
		delete ffmpegFile;

		if (formatError) {
			DEBUG_LOG(("MiniAudio: Unsupported or changing sample format in: %s\n", fileName.str()));
			return FALSE;
		}
		if (sample->m_pcm.empty() || sample->m_sampleRate == 0) {
			DEBUG_LOG(("MiniAudio: No audio data decoded from: %s\n", fileName.str()));
			return FALSE;
		}

		sample->m_frameCount = sample->m_pcm.size() / ma_get_bytes_per_frame(sample->m_format, sample->m_channels);
		sample->m_pcm.shrink_to_fit();
		return TRUE;
	}
}

//-------------------------------------------------------------------------------------------------
MiniAudioCachedSample *MiniAudioManager::acquireSample(const AsciiString &fileName)
{
	if (fileName.isEmpty())
		return NULL;

	const std::string key = sampleCacheKey(fileName);
	SampleCacheMap::iterator found = m_sampleCache.find(key);
	if (found != m_sampleCache.end()) {
		found->second->m_refCount++;
		found->second->m_lastUsed = ++m_sampleCacheClock;
		return found->second;
	}

	MiniAudioCachedSample *sample = NEW MiniAudioCachedSample;
	if (!decodeFileToSample(fileName, sample)) {
		delete sample;
		return NULL;
	}

	sample->m_refCount = 1;
	sample->m_lastUsed = ++m_sampleCacheClock;
	m_sampleCache[key] = sample;
	m_sampleCacheBytes += sample->m_pcm.size();
	trimSampleCache();
	return sample;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::releaseSample(MiniAudioCachedSample *sample)
{
	if (sample == NULL)
		return;
	DEBUG_ASSERTCRASH(sample->m_refCount > 0, ("MiniAudio sample released more often than acquired"));
	if (sample->m_refCount > 0)
		sample->m_refCount--;
	trimSampleCache();
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::trimSampleCache(void)
{
	while (m_sampleCacheBytes > SAMPLE_CACHE_BUDGET_BYTES) {
		SampleCacheMap::iterator oldest = m_sampleCache.end();
		for (SampleCacheMap::iterator it = m_sampleCache.begin(); it != m_sampleCache.end(); ++it) {
			if (it->second->m_refCount != 0)
				continue;
			if (oldest == m_sampleCache.end() || it->second->m_lastUsed < oldest->second->m_lastUsed)
				oldest = it;
		}
		if (oldest == m_sampleCache.end())
			return; // everything left is playing

		m_sampleCacheBytes -= oldest->second->m_pcm.size();
		delete oldest->second;
		m_sampleCache.erase(oldest);
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::clearSampleCache(void)
{
	for (SampleCacheMap::iterator it = m_sampleCache.begin(); it != m_sampleCache.end(); ++it) {
		DEBUG_ASSERTCRASH(it->second->m_refCount == 0, ("MiniAudio sample still playing when the cache was cleared"));
		delete it->second;
	}
	m_sampleCache.clear();
	m_sampleCacheBytes = 0;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::selectGroupAndFlags(AudioEventRTS *event, const AudioEventInfo *info, ma_sound_group **group, ma_uint32 *flags)
{
	*group = NULL;
	*flags = MA_SOUND_FLAG_NO_SPATIALIZATION | MA_SOUND_FLAG_NO_PITCH;
	if (info == NULL)
		return;

	switch (info->m_soundType)
	{
	case AT_Music:
		*group = &m_musicGroup;
		break;
	case AT_Streaming:
		*group = &m_speechGroup;
		break;
	case AT_SoundEffect:
		if (event != NULL && event->isPositionalAudio()) {
			*group = &m_sound3DGroup;
			*flags = 0; // Allow spatialization for 3D
		}
		else {
			*group = &m_soundGroup;
			// Tiberium Project @bugfix (17.14) its pitch shift applies (setPitchShift)
			*flags = MA_SOUND_FLAG_NO_SPATIALIZATION;
		}
		break;
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (4/12) a piece of music plays as a stream: its file read whole (a few MB), decoded by MiniAudio
// as it plays. Decoding a long track whole stalled the game thread (0.6 s and 160 MB for C&C4's longest, measured).
Bool MiniAudioManager::createStreamForFile(const AsciiString &fileName, ma_uint32 flags, ma_sound_group *group, PlayingAudio *audio)
{
	ma_decoder *decoder = NULL;
	void *data = NULL;
	if (!openMusicDecoder(fileName, &decoder, &data))
		return FALSE;

	ma_sound *sound = (ma_sound *)malloc(sizeof(ma_sound));
	if (ma_sound_init_from_data_source(&m_engine, decoder, flags, group, sound) != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to init a stream for '%s'\n", fileName.str()));
		free(sound);
		ma_decoder_uninit(decoder);
		free(decoder);
		free(data);
		return FALSE;
	}

	audio->m_sound = sound;
	audio->m_decoder = decoder;
	audio->m_fileData = data;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::createSoundForEvent(const AudioEventInfo *info, const AsciiString &fileName, ma_uint32 flags,
	ma_sound_group *group, PlayingAudio *audio)
{
	// (a file MiniAudio can't decode, Ogg say, still plays from the sample cache through FFmpeg)
	if (info != NULL && info->m_soundType == AT_Music && createStreamForFile(fileName, flags, group, audio))
		return TRUE;
	return createSoundForFile(fileName, flags, group, audio);
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::createSoundForFile(const AsciiString &fileName, ma_uint32 flags, ma_sound_group *group, PlayingAudio *audio)
{
	MiniAudioCachedSample *sample = acquireSample(fileName);
	if (sample == NULL)
		return FALSE;

	// The buffer only references the cached PCM; the cache keeps it alive while m_refCount > 0.
	ma_audio_buffer *audioBuffer = (ma_audio_buffer *)malloc(sizeof(ma_audio_buffer));
	ma_audio_buffer_config abConfig = ma_audio_buffer_config_init(sample->m_format, sample->m_channels,
		sample->m_frameCount, sample->m_pcm.data(), NULL);
	ma_result result = ma_audio_buffer_init(&abConfig, audioBuffer);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to create audio buffer: %d for '%s'\n", result, fileName.str()));
		free(audioBuffer);
		releaseSample(sample);
		return FALSE;
	}
	audioBuffer->ref.sampleRate = sample->m_sampleRate;

	ma_sound *sound = (ma_sound *)malloc(sizeof(ma_sound));
	result = ma_sound_init_from_data_source(&m_engine, audioBuffer, flags, group, sound);
	if (result != MA_SUCCESS) {
		DEBUG_LOG(("MiniAudio: Failed to init sound: %d for '%s'\n", result, fileName.str()));
		ma_audio_buffer_uninit(audioBuffer);
		free(audioBuffer);
		free(sound);
		releaseSample(sample);
		return FALSE;
	}

	audio->m_sound = sound;
	audio->m_audioBuffer = audioBuffer;
	audio->m_cachedSample = sample;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::handleFinishedAudio(PlayingAudio *playing)
{
	if (!playing->m_audioEventRTS || !playing->m_audioEventRTS->getAudioEventInfo())
		return FALSE;

	const AudioEventInfo *info = playing->m_audioEventRTS->getAudioEventInfo();

	if (getDisallowSpeech() && info->m_soundType == AT_Streaming)
		setDisallowSpeech(FALSE);

	if (info->m_control & AC_LOOP) {
		if (playing->m_audioEventRTS->getNextPlayPortion() == PP_Attack)
			playing->m_audioEventRTS->setNextPlayPortion(PP_Sound);
		if (playing->m_audioEventRTS->getNextPlayPortion() == PP_Sound) {
			playing->m_audioEventRTS->decreaseLoopCount();
			if (startNextLoop(playing))
				return TRUE;
		}
	}

	// Tiberium Project @bugfix (17.14) a sound effect goes on to its next part, an attack's sound or a sound's decay, on the
	// same voice (Miles's notifyOfAudioCompletion); MiniAudio played neither an event's attack nor its decay
	if (info->m_soundType == AT_SoundEffect && (playing->m_type == PAT_Sample || playing->m_type == PAT_3DSample)) {
		playing->m_audioEventRTS->advanceNextPlayPortion();
		if (playing->m_audioEventRTS->getNextPlayPortion() != PP_Done
			&& playFileOn(playing, fileOfNextPortion(playing->m_audioEventRTS.Peek())))
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
Real MiniAudioManager::getFileLengthMS(AsciiString strToLoad) const
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	if (strToLoad.isEmpty()) return 0.0f;

	static ma_vfs_callbacks vfs = {};
	vfs.onOpen = vfsFileOpen;
	vfs.onClose = vfsFileClose;
	vfs.onInfo = vfsFileInfo;
	vfs.onRead = vfsFileRead;
	vfs.onTell = vfsFileTell;
	vfs.onSeek = vfsFileSeek;

	ma_decoder decoder;
	ma_decoder_config config = ma_decoder_config_init_default();
	ma_result result = ma_decoder_init_vfs((ma_vfs *)&vfs, strToLoad.str(), &config, &decoder);
	if (result != MA_SUCCESS) return 0.0f;

	ma_uint64 lengthInFrames;
	result = ma_decoder_get_length_in_pcm_frames(&decoder, &lengthInFrames);
	if (result != MA_SUCCESS) {
		ma_decoder_uninit(&decoder);
		return 0.0f;
	}

	ma_uint32 sampleRate = decoder.outputSampleRate;
	if (sampleRate == 0) sampleRate = 44100;
	float lengthMS = (float)lengthInFrames / (float)sampleRate * 1000.0f;

	ma_decoder_uninit(&decoder);
	return lengthMS;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::closeAnySamplesUsingFile(const void *fileToClose)
{
	// GeneralsX @bugfix meerzulee 19/07/2026 FP env guard for audio entry point (see #215)
	ScopedFPUGuard fpuGuard;
	// miniaudio manages file lifecycle internally after decoding
}


//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::startNextLoop(PlayingAudio *looping)
{
	if (looping->m_requestStop) return false;
	if (!looping->m_audioEventRTS->hasMoreLoops()) return false;

	looping->m_audioEventRTS->generateFilename();

	if (looping->m_audioEventRTS->getDelay() > MSEC_PER_LOGICFRAME_REAL) {
		// Tiberium Project @bugfix (17.14) let go at once (a stop request now lets a sound effect play out)
		looping->m_retire = true;

		AudioRequest *req = allocateAudioRequest();
		req->m_pendingEvent = looping->m_audioEventRTS;
		req->m_requiresCheckForSample = true;
		appendAudioRequest(req);
		return true;
	}

	// Abram's Personal Test @bugfix Re-create the sound from the sample cache. ma_sound_init_from_file
	// decoded the whole file again and initialized a new sound over the old one while the old audio
	// buffer was still attached.
	return playFileOn(looping, looping->m_audioEventRTS->getFilename());
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @bugfix (17.14) a file started on a voice that has played its last (a loop's next pass, an attack's sound, a
// sound's decay): its range and place for a 3D sound, its pitch shift and volume, as each Miles sample has them
Bool MiniAudioManager::playFileOn(PlayingAudio *playing, const AsciiString &fileName)
{
	AudioEventRTS *event = playing->m_audioEventRTS.Peek();
	const AudioEventInfo *info = event->getAudioEventInfo();
	const PlayingAudioType type = playing->m_type;
	releaseMiniAudioHandles(playing);
	playing->m_type = type;
	if (fileName.isEmpty())
		return false;

	ma_sound_group *group = NULL;
	ma_uint32 flags = 0;
	selectGroupAndFlags(event, info, &group, &flags);
	if (!createSoundForEvent(info, fileName, flags, group, playing))
		return false;

	if (type == PAT_3DSample) {
		if (info->m_type & ST_GLOBAL) {
			ma_sound_set_min_distance(playing->m_sound, TheAudio->getAudioSettings()->m_globalMinRange);
			ma_sound_set_max_distance(playing->m_sound, TheAudio->getAudioSettings()->m_globalMaxRange);
		}
		else {
			ma_sound_set_min_distance(playing->m_sound, info->m_minDistance);
			ma_sound_set_max_distance(playing->m_sound, info->m_maxDistance);
		}
		const Coord3D *pos = getCurrentPositionFromEvent(event);
		if (pos) {
			ma_sound_set_position(playing->m_sound, pos->x, pos->y, pos->z);
		}
	}
	if (info->m_soundType == AT_SoundEffect) {
		setPitchShift(playing->m_sound, event);
		logPortion(event, fileName, getEffectiveVolume(event));
	}

	// GeneralsX @bugfix Mr. Meeseeks 19/06/2026 - Initialize loop volume using adjustPlayingVolume
	adjustPlayingVolume(playing);
	ma_sound_start(playing->m_sound);
	return true;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::playStream(AudioEventRTS *event, ma_sound *sound)
{
	ma_sound_start(sound);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::setDeviceListenerPosition(void)
{
	ma_engine_listener_set_position(&m_engine, 0,
		m_listenerPosition.x, m_listenerPosition.y, m_listenerPosition.z);
	ma_engine_listener_set_direction(&m_engine, 0,
		m_listenerOrientation.x, m_listenerOrientation.y, m_listenerOrientation.z);
}

//-------------------------------------------------------------------------------------------------
const Coord3D *MiniAudioManager::getCurrentPositionFromEvent(AudioEventRTS *event)
{
	if (!event->isPositionalAudio()) return NULL;
	return event->getCurrentPosition();
}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isOnScreen(const Coord3D *pos) const
{
	static ICoord2D dummy;
	return TheTacticalView->worldToScreen(pos, &dummy);
}

//-------------------------------------------------------------------------------------------------
Real MiniAudioManager::getEffectiveVolume(AudioEventRTS *event) const
{
	if (!event) return 0.0f;
	Real volume = event->getVolume() * event->getVolumeShift();
	const AudioEventInfo *evInfo = event->getAudioEventInfo();
	if (evInfo && evInfo->m_soundType == AT_Music)           volume *= m_musicVolume;
	else if (evInfo && evInfo->m_soundType == AT_Streaming)  volume *= m_speechVolume;
	else                                                     volume *= getSoundEffectSliderVolume(evInfo, event->isPositionalAudio());	// (17.18)
	return volume;
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::buildProviderList(void) {}
void MiniAudioManager::createListener(void) {}
void MiniAudioManager::initDelayFilter(void) {}

//-------------------------------------------------------------------------------------------------
Bool MiniAudioManager::isValidProvider(void)
{
	return (m_selectedPlaybackDevice < m_playbackDeviceCount);
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::initSamplePools(void) {}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::processRequest(AudioRequest *req)
{
	switch (req->m_request)
	{
	case AR_Play:   playAudioEvent(req); break;
	case AR_Pause:  pauseAudioEvent(req->m_handleToInteractOn); break;
	case AR_Stop:   stopAudioEvent(req->m_handleToInteractOn); break;
	}
}

//-------------------------------------------------------------------------------------------------
void MiniAudioManager::friend_forcePlayAudioEventRTS(const AudioEventRTS *eventToPlay)
{
	if (!eventToPlay->getAudioEventInfo()) {
		getInfoForAudioEvent(eventToPlay);
		if (!eventToPlay->getAudioEventInfo()) {
			DEBUG_CRASH(("MiniAudio: No info for forced audio event '%s'\n", eventToPlay->getEventName().str()));
			return;
		}
	}

	switch (eventToPlay->getAudioEventInfo()->m_soundType)
	{
	case AT_Music:     if (!isOn(AudioAffect_Music))  return; break;
	case AT_SoundEffect:
		if (!isOn(AudioAffect_Sound) || !isOn(AudioAffect_Sound3D)) return;
		break;
	case AT_Streaming: if (!isOn(AudioAffect_Speech)) return; break;
	}

	AudioRequest *req = allocateAudioRequest();
	req->m_pendingEvent.Assign_No_Add_Ref(newInstance(DynamicAudioEventRTS)(*eventToPlay));
	req->m_pendingEvent->generateFilename();
	req->m_pendingEvent->generatePlayInfo();

	for (auto it = m_adjustedVolumes.begin(); it != m_adjustedVolumes.end(); ++it) {
		if (it->first == req->m_pendingEvent->getEventName()) {
			req->m_pendingEvent->setVolume(it->second);
			break;
		}
	}

	playAudioEvent(req);
	releaseAudioRequest(req);
}

#if defined(_DEBUG) || defined(_INTERNAL)
//-------------------------------------------------------------------------------------------------
void MiniAudioManager::dumpAllAssetsUsed()
{
	if (!TheGlobalData->m_preloadReport) return;

	FILE *logfile = fopen("PreloadedAssets.txt", "a+");
	if (!logfile) return;

	fprintf(logfile, "\nAudio Asset Report - BEGIN\n");
	{
		std::list<AsciiString> missingEvents;
		std::list<AsciiString> usedFiles;

		for (auto it = m_allEventsLoaded.begin(); it != m_allEventsLoaded.end(); ++it) {
			AsciiString astr = *it;
			AudioEventInfo *aei = findAudioEventInfo(astr);
			if (!aei) { missingEvents.push_back(astr); continue; }

			for (auto asIt = aei->m_attackSounds.begin(); asIt != aei->m_attackSounds.end(); ++asIt)
				usedFiles.push_back(*asIt);
			for (auto asIt = aei->m_sounds.begin(); asIt != aei->m_sounds.end(); ++asIt)
				usedFiles.push_back(*asIt);
			for (auto asIt = aei->m_decaySounds.begin(); asIt != aei->m_decaySounds.end(); ++asIt)
				usedFiles.push_back(*asIt);
			if (!aei->m_filename.isEmpty())
				usedFiles.push_back(aei->m_filename);
		}

		fprintf(logfile, "\nMissing events - BEGIN\n");
		for (auto &s : missingEvents) fprintf(logfile, "%s\n", s.str());
		fprintf(logfile, "\nMissing events - END\n");

		fprintf(logfile, "\nFiles Used - BEGIN\n");
		for (auto &s : usedFiles) fprintf(logfile, "%s\n", s.str());
		fprintf(logfile, "\nFiles Used - END\n");
	}
	fprintf(logfile, "\nAudio Asset Report - END\n");
	fclose(logfile);
}
#endif

//-------------------------------------------------------------------------------------------------
// VFS callbacks — allow miniaudio to load files from the game's virtual file system
//-------------------------------------------------------------------------------------------------

struct VFSFileHandle { File *file; };

static ma_result vfsFileOpen(ma_vfs *pVFS, const char *filename, ma_uint32 mode, ma_vfs_file *pFile)
{
	VFSFileHandle *handle = new VFSFileHandle;
	handle->file = TheFileSystem->openFile(filename);
	if (!handle->file) {
		delete handle;
		return MA_ERROR;
	}
	*pFile = (ma_vfs_file)handle;
	return MA_SUCCESS;
}

static ma_result vfsFileClose(ma_vfs *pVFS, ma_vfs_file file)
{
	VFSFileHandle *handle = (VFSFileHandle *)file;
	if (handle) {
		if (handle->file) handle->file->close();
		delete handle;
	}
	return MA_SUCCESS;
}

static ma_result vfsFileInfo(ma_vfs *pVFS, ma_vfs_file file, ma_file_info *pInfo)
{
	VFSFileHandle *handle = (VFSFileHandle *)file;
	if (!handle || !handle->file) return MA_ERROR;
	pInfo->sizeInBytes = handle->file->size();
	return MA_SUCCESS;
}

static ma_result vfsFileRead(ma_vfs *pVFS, ma_vfs_file file, void *pBuffer, size_t bytesToRead, size_t *pBytesRead)
{
	VFSFileHandle *handle = (VFSFileHandle *)file;
	if (!handle || !handle->file) return MA_ERROR;
	Int bytesRead = handle->file->read(pBuffer, (Int)bytesToRead);
	if (pBytesRead) *pBytesRead = (size_t)(bytesRead < 0 ? 0 : bytesRead);
	return MA_SUCCESS;
}

static ma_result vfsFileTell(ma_vfs *pVFS, ma_vfs_file file, ma_int64 *pCursor)
{
	VFSFileHandle *handle = (VFSFileHandle *)file;
	if (!handle || !handle->file) return MA_ERROR;
	*pCursor = (ma_int64)handle->file->position();
	return MA_SUCCESS;
}

static ma_result vfsFileSeek(ma_vfs *pVFS, ma_vfs_file file, ma_int64 offset, ma_seek_origin origin)
{
	VFSFileHandle *handle = (VFSFileHandle *)file;
	if (!handle || !handle->file) return MA_ERROR;

	File::seekMode seekType;
	switch (origin) {
	case ma_seek_origin_start:   seekType = File::START;   break;
	case ma_seek_origin_current: seekType = File::CURRENT; break;
	case ma_seek_origin_end:     seekType = File::END;     break;
	default: return MA_ERROR;
	}

	handle->file->seek((Int)offset, seekType);
	return MA_SUCCESS;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getNumAvailable2DSamples() const
{
	// GeneralsX @bugfix Mr. Meeseeks 27/06/2026 Fix available samples calculation to prevent voicelines culling
	UnsignedInt max2D = getAudioSettings()->m_sampleCount2D;
	UnsignedInt playing = 0;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if ((*it) && (*it)->m_type == PAT_Sample) {
			playing++;
		}
	}
	return (max2D > playing) ? (max2D - playing) : 0;
}

//-------------------------------------------------------------------------------------------------
UnsignedInt MiniAudioManager::getNumAvailable3DSamples() const
{
	// GeneralsX @bugfix Mr. Meeseeks 01/07/2026 Fix available samples calculation to only count 3D samples
	UnsignedInt max3D = getAudioSettings()->m_sampleCount3D;
	UnsignedInt playing = 0;
	for (auto it = m_playingSounds.begin(); it != m_playingSounds.end(); ++it) {
		if ((*it) && (*it)->m_type == PAT_3DSample) {
			playing++;
		}
	}
	return (max3D > playing) ? (max3D - playing) : 0;
}
