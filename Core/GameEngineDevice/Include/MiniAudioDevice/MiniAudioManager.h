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

// FILE: MiniAudioManager.h //////////////////////////////////////////////////////////////////////////
// MiniAudioManager implementation
// Original Author: Stephan Vedder (feliwir), June 2026
// https://github.com/feliwir/CnC_Generals_Zero_Hour
// Adapted for GeneralsX Core architecture
#pragma once

#include "Common/AsciiString.h"
#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include <miniaudio.h>
#include <string>
#include <unordered_map>
#include <vector>

enum { MAXPROVIDERS = 64 };

// Abram's Personal Test @performance A sound file decoded to PCM once and shared by every sound that
// plays it. Decoding on every play stalled the game thread each time a sound started.
struct MiniAudioCachedSample
{
	std::vector<ma_uint8> m_pcm;
	ma_format m_format;
	ma_uint32 m_channels;
	ma_uint32 m_sampleRate;
	ma_uint64 m_frameCount;
	Int m_refCount;          // sounds currently playing this sample; it is only freed at zero
	UnsignedInt m_lastUsed;  // value of the cache clock when it was last played, for LRU eviction

	MiniAudioCachedSample() :
		m_format(ma_format_unknown),
		m_channels(0),
		m_sampleRate(0),
		m_frameCount(0),
		m_refCount(0),
		m_lastUsed(0)
	{ }
};

enum PlayingAudioType
{
	PAT_Sample,
	PAT_3DSample,
	PAT_Stream,
	PAT_INVALID
};

struct PlayingAudio
{
	ma_sound* m_sound;
	ma_audio_buffer* m_audioBuffer;
	MiniAudioCachedSample* m_cachedSample;
	// Tiberium Project @feature (4/12) music streams from its file, read whole but decoded as it plays (Miles streamed
	// music too: no long decode on the game thread, and a few MB, not hundreds), and can go on into a looping follow-up
	ma_decoder* m_decoder;
	void* m_fileData;
	ma_decoder* m_followDecoder;
	void* m_followData;
	PlayingAudioType m_type;
	RefCountPtr<DynamicAudioEventRTS> m_audioEventRTS;
	Bool m_requestStop;
	Int m_framesFaded;
	// Tiberium Project @bugfix (17.14) a voice whose next loop waits out its delay as a new request: let go at once (a stop
	// request lets a sound effect's file play out, as Miles has it)
	Bool m_retire;
	// Tiberium Project @feature (17.16) a stop request's own handling (SAGE's FADE_ON_KILL and the rest) done
	Bool m_killHandled;
	// Tiberium Project @feature (17.19) how long it may not be cut for a new sound of its kind (SAGE's NonInterruptibleTime), s
	Real m_nonInterruptibleSec;

	PlayingAudio() :
		m_sound(NULL),
		m_audioBuffer(NULL),
		m_cachedSample(NULL),
		m_decoder(NULL),
		m_fileData(NULL),
		m_followDecoder(NULL),
		m_followData(NULL),
		m_type(PAT_INVALID),
		m_audioEventRTS(NULL),
		m_requestStop(false),
		m_framesFaded(0),
		m_retire(false),
		m_killHandled(false),
		m_nonInterruptibleSec(0.0f)
	{ }
};

class MiniAudioManager : public AudioManager
{
public:
#if defined(_DEBUG) || defined(_INTERNAL)
	virtual void audioDebugDisplay(DebugDisplayInterface *dd, void *, FILE *fp = NULL);
	virtual AudioHandle addAudioEvent(const AudioEventRTS *eventToAdd);
#endif

	// from AudioDevice
	virtual void init();
	virtual void postProcessLoad();
	virtual void reset();
	virtual void update();

	MiniAudioManager();
	virtual ~MiniAudioManager();

	virtual AsciiString nextMusicTrack(void);
	virtual AsciiString prevMusicTrack(void);
	virtual Bool isMusicPlaying(void) const;
	virtual Bool hasMusicTrackCompleted(const AsciiString& trackName, Int numberOfTimes) const;
	virtual AsciiString getMusicTrackName(void) const;

	virtual void openDevice(void);
	virtual void closeDevice(void);
	virtual void *getDevice(void) { return &m_engine; }

	virtual void stopAudio(AudioAffect which);
	virtual void pauseAudio(AudioAffect which);
	virtual void resumeAudio(AudioAffect which);
	virtual void pauseAmbient(Bool shouldPause);

	virtual void killAudioEventImmediately(AudioHandle audioEvent);

	virtual void stopAllAmbientsBy(Object *objID);
	virtual void stopAllAmbientsBy(Drawable *drawID);

	///< Return whether the current audio is playing or not.
	///< NOTE NOTE NOTE !!DO NOT USE THIS IN FOR GAMELOGIC PURPOSES!! NOTE NOTE NOTE
	virtual Bool isCurrentlyPlaying(AudioHandle handle);
	virtual Bool setPlayingAudioPosition(AudioHandle handle, const Coord3D *pos) override;	///< Tiberium Project @feature (08.25)
	virtual Real getPlayingSeconds(AudioHandle handle, Bool *inFollowUp = nullptr) override;	///< Tiberium Project @feature the sound's cursor
	virtual Bool setMusicFollowUp(AudioHandle handle, const AsciiString &eventName, Bool loop) override;	///< Tiberium Project @feature (4/12)

	virtual void notifyOfAudioCompletion(UnsignedInt audioCompleted, UnsignedInt flags);
	virtual PlayingAudio *findPlayingAudioFrom(UnsignedInt audioCompleted, UnsignedInt flags);

	virtual UnsignedInt getProviderCount(void) const;
	virtual AsciiString getProviderName(UnsignedInt providerNum) const;
	virtual UnsignedInt getProviderIndex(AsciiString providerName) const;
	virtual void selectProvider(UnsignedInt providerNdx);
	virtual void unselectProvider(void);
	virtual UnsignedInt getSelectedProvider(void) const;
	virtual void setSpeakerType(UnsignedInt speakerType);
	virtual UnsignedInt getSpeakerType(void);

	virtual void *getHandleForBink(void);
	virtual void releaseHandleForBink(void);

	virtual void friend_forcePlayAudioEventRTS(const AudioEventRTS *eventToPlay);

	virtual UnsignedInt getNum2DSamples(void) const;
	virtual UnsignedInt getNum3DSamples(void) const;
	virtual UnsignedInt getNumStreams(void) const;
	virtual UnsignedInt getNumAvailable2DSamples() const;
	virtual UnsignedInt getNumAvailable3DSamples() const;

	virtual Bool doesViolateLimit(AudioEventRTS *event) const;
	virtual Bool isPlayingLowerPriority(AudioEventRTS *event) const;
	virtual Bool isPlayingAlready(AudioEventRTS *event) const;
	virtual Bool isObjectPlayingVoice(UnsignedInt objID) const;
	Bool killLowestPrioritySoundImmediately(AudioEventRTS *event);
	AudioEventRTS *findLowestPrioritySound(AudioEventRTS *event);

	virtual void adjustVolumeOfPlayingAudio(AsciiString eventName, Real newVolume);

	virtual void removePlayingAudio(AsciiString eventName);
	virtual void removeAllDisabledAudio(void);

	virtual void processRequestList(void);
	virtual void processPlayingList(void);
	virtual void processFadingList(void);
	virtual void processStoppedList(void);

	Bool shouldProcessRequestThisFrame(AudioRequest *req) const;
	void adjustRequest(AudioRequest *req);
	Bool checkForSample(AudioRequest *req);

	virtual void setHardwareAccelerated(Bool accel);
	virtual void setSpeakerSurround(Bool surround);

	virtual void setPreferredProvider(AsciiString provider) { m_pref3DProvider = provider; }
	virtual void setPreferredSpeaker(AsciiString speakerType) { m_prefSpeaker = speakerType; }

	virtual Real getFileLengthMS(AsciiString strToLoad) const;

	virtual void closeAnySamplesUsingFile(const void *fileToClose);

protected:
	// 3-D functions
	virtual void setDeviceListenerPosition(void);
	const Coord3D *getCurrentPositionFromEvent(AudioEventRTS *event);
	Bool isOnScreen(const Coord3D *pos) const;
	Real getEffectiveVolume(AudioEventRTS *event) const;

	// Looping functions
	Bool startNextLoop(PlayingAudio *looping);
	// Tiberium Project @bugfix (17.14) a file started on a voice that has played its last: its range, place, pitch and volume
	Bool playFileOn(PlayingAudio *playing, const AsciiString &fileName);

	void playStream(AudioEventRTS *event, ma_sound *sound);

protected:
	void buildProviderList(void);
	void createListener(void);
	void initDelayFilter(void);
	Bool isValidProvider(void);
	void initSamplePools(void);
	void processRequest(AudioRequest *req);

	void playAudioEvent(AudioRequest *req);
	void stopAudioEvent(AudioHandle handle);
	void pauseAudioEvent(AudioHandle handle);

	PlayingAudio *allocatePlayingAudio(void);
	void releaseMiniAudioHandles(PlayingAudio *release);
	void releasePlayingAudio(PlayingAudio *release);

	void stopAllAudioImmediately(void);
	void freeAllMiniAudioHandles(void);

	void adjustPlayingVolume(PlayingAudio *audio);

	// Abram's Personal Test @performance Decoded sample cache (see MiniAudioCachedSample).
	MiniAudioCachedSample *acquireSample(const AsciiString &fileName);
	void releaseSample(MiniAudioCachedSample *sample);
	void trimSampleCache(void);
	void clearSampleCache(void);
	void selectGroupAndFlags(AudioEventRTS *event, const AudioEventInfo *info, ma_sound_group **group, ma_uint32 *flags);
	Bool createSoundForFile(const AsciiString &fileName, ma_uint32 flags, ma_sound_group *group, PlayingAudio *audio);
	// Tiberium Project @feature (4/12) music streamed from its file (falls back to the sample cache where MiniAudio can't
	// decode the file); a sound for an event of either kind
	Bool createStreamForFile(const AsciiString &fileName, ma_uint32 flags, ma_sound_group *group, PlayingAudio *audio);
	Bool createSoundForEvent(const AudioEventInfo *info, const AsciiString &fileName, ma_uint32 flags, ma_sound_group *group, PlayingAudio *audio);
	Bool handleFinishedAudio(PlayingAudio *playing);

	void stopAllSpeech(void);

protected:
	ma_device_info* m_playbackDevices;
	ma_uint32 m_playbackDeviceCount;
	UnsignedInt m_selectedPlaybackDevice;
	UnsignedInt m_lastSelectedPlaybackDevice;
	UnsignedInt m_selectedSpeakerType;

	AsciiString m_pref3DProvider;
	AsciiString m_prefSpeaker;

	ma_engine m_engine;
	ma_context m_context;
	ma_resource_manager m_resourceManager;
	ma_log m_log;
	ma_sound_group m_musicGroup;
	ma_sound_group m_soundGroup;
	ma_sound_group m_sound3DGroup;
	ma_sound_group m_speechGroup;

	// Currently Playing stuff. Useful if we have to preempt it.
	// This should rarely if ever happen, as we mirror this in Sounds, and attempt to
	// keep preemption from taking place here.
	std::list<PlayingAudio *> m_playingSounds;

	// Currently fading stuff. At this point, we just want to let it finish fading, when it is
	// done it should be added to the completed list, then "freed" and the counts should be updated
	// on the next update
	std::list<PlayingAudio *> m_fadingAudio;

	// Stuff that is done playing (either because it has finished or because it was killed)
	// This stuff should be cleaned up during the next update cycle. This includes updating counts
	// in the sound engine
	std::list<PlayingAudio *> m_stoppedAudio;

	void *m_binkHandle;

	typedef std::unordered_map<std::string, MiniAudioCachedSample *> SampleCacheMap;
	SampleCacheMap m_sampleCache;
	size_t m_sampleCacheBytes;
	UnsignedInt m_sampleCacheClock;

#if defined(_DEBUG) || defined(_INTERNAL)
	typedef std::set<AsciiString> SetAsciiString;
	typedef SetAsciiString::iterator SetAsciiStringIt;
	SetAsciiString m_allEventsLoaded;
	void dumpAllAssetsUsed();
#endif
};
