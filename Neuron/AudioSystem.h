/*
 * AudioSystem.h
 *
 * Unified audio system using XAudio2.
 * Provides track loading, playback, 3D positioning, and voice management.
 */
#pragma once

#include <xaudio2.h>
#include <x3daudio.h>
#include "pieTypes.h"

#pragma comment(lib, "xaudio2.lib")

//-----------------------------------------------------------------------------
// Audio Constants
//-----------------------------------------------------------------------------

#define AUDIO_MAX_VOICES        64
#define AUDIO_MAX_TRACKS        512
#define AUDIO_SAMPLE_RATE       22050

#define AUDIO_VOL_MIN           0
#define AUDIO_VOL_MAX           100
#define AUDIO_PAN_MIN           0
#define AUDIO_PAN_MAX           100

//-----------------------------------------------------------------------------
// Audio Handle Types
//-----------------------------------------------------------------------------

using AudioTrackID = SDWORD;    // Index into track array
using AudioVoiceID = SDWORD;    // Index into voice array

#define AUDIO_INVALID_TRACK     (-1)
#define AUDIO_INVALID_VOICE     (-1)

//-----------------------------------------------------------------------------
// Audio Track - loaded sound data
//-----------------------------------------------------------------------------

struct AudioTrack
{
    // PCM data
    uint8_t* pData;
    UDWORD dataSize;
    WAVEFORMATEX format;
    
    // Track properties
    SDWORD durationMs;
    SDWORD volume;          // 0-100
    SDWORD priority;
    SDWORD audibleRadius;
    BOOL loop;
    
    // Resource info
    char* name;
    UDWORD nameHash;
    
    // Playback state
    UDWORD numPlaying;
    UDWORD lastPlayedTime;
};

//-----------------------------------------------------------------------------
// Audio Voice - active playback instance
//-----------------------------------------------------------------------------

struct AudioVoice
{
    IXAudio2SourceVoice* pVoice;
    AudioTrackID trackID;
    BOOL inUse;
    BOOL is3D;
    float x, y, z;          // 3D position
    void* userData;         // Game object pointer
};

//-----------------------------------------------------------------------------
// Callback Types
//-----------------------------------------------------------------------------

using AudioCallback = BOOL(*)(AudioVoiceID voiceID, void* userData);

//-----------------------------------------------------------------------------
// AudioSystem Namespace
//-----------------------------------------------------------------------------

namespace AudioSystem
{
    //-------------------------------------------------------------------------
    // Lifecycle
    //-------------------------------------------------------------------------
    
    BOOL Initialize();
    void Shutdown();
    BOOL IsInitialized();
    
    //-------------------------------------------------------------------------
    // Track Management (loading sounds)
    //-------------------------------------------------------------------------
    
    // Load a track from memory (WAV data)
    AudioTrackID LoadTrack(const uint8_t* pWavData, UDWORD wavSize);
    
    // Set track properties
    void SetTrackProperties(AudioTrackID track, SDWORD volume, SDWORD priority, 
                            SDWORD audibleRadius, BOOL loop);
    
    // Set track name/hash for lookup
    void SetTrackName(AudioTrackID track, const char* name, UDWORD hash);
    
    // Release a track
    void ReleaseTrack(AudioTrackID track);
    
    // Get track info
    AudioTrack* GetTrack(AudioTrackID track);
    SDWORD GetTrackDuration(AudioTrackID track);
    SDWORD GetTrackVolume(AudioTrackID track);
    const char* GetTrackName(AudioTrackID track);
    UDWORD GetTrackHash(AudioTrackID track);
    
    // Find track by name/hash
    AudioTrackID FindTrackByName(const char* name);
    AudioTrackID FindTrackByHash(UDWORD hash);
    
    // Get available track slot
    AudioTrackID GetAvailableTrackID();
    
    //-------------------------------------------------------------------------
    // Playback (2D sounds)
    //-------------------------------------------------------------------------
    
    // Play a track (returns voice ID)
    AudioVoiceID Play(AudioTrackID track);
    AudioVoiceID PlayWithCallback(AudioTrackID track, AudioCallback callback, void* userData);
    
    // Play queued (for speech/sequential sounds)
    AudioVoiceID PlayQueued(AudioTrackID track);
    BOOL IsQueuePlaying();
    
    //-------------------------------------------------------------------------
    // Playback (3D positioned sounds)
    //-------------------------------------------------------------------------
    
    // Play at position
    AudioVoiceID Play3D(AudioTrackID track, SDWORD x, SDWORD y, SDWORD z);
    AudioVoiceID Play3DWithCallback(AudioTrackID track, SDWORD x, SDWORD y, SDWORD z,
                                     AudioCallback callback, void* userData);
    
    // Update 3D position of playing voice
    void SetVoicePosition(AudioVoiceID voice, SDWORD x, SDWORD y, SDWORD z);
    
    // Set listener (player) position and orientation
    void SetListenerPosition(SDWORD x, SDWORD y, SDWORD z);
    void SetListenerOrientation(SDWORD fx, SDWORD fy, SDWORD fz);
    
    //-------------------------------------------------------------------------
    // Voice Control
    //-------------------------------------------------------------------------
    
    void StopVoice(AudioVoiceID voice);
    void PauseVoice(AudioVoiceID voice);
    void ResumeVoice(AudioVoiceID voice);
    
    BOOL IsVoicePlaying(AudioVoiceID voice);
    void* GetVoiceUserData(AudioVoiceID voice);
    void SetVoiceUserData(AudioVoiceID voice, void* userData);
    
    // Volume/pan for individual voice
    void SetVoiceVolume(AudioVoiceID voice, SDWORD volume);
    void SetVoicePan(AudioVoiceID voice, SDWORD pan);
    void SetVoiceFrequency(AudioVoiceID voice, SDWORD freq);
    
    //-------------------------------------------------------------------------
    // Global Control
    //-------------------------------------------------------------------------
    
    void StopAll();
    void PauseAll();
    void ResumeAll();
    
    void SetMasterVolume(SDWORD volume);
    SDWORD GetMasterVolume();
    
    //-------------------------------------------------------------------------
    // Update (call once per frame)
    //-------------------------------------------------------------------------
    
    void Update();
    
    //-------------------------------------------------------------------------
    // Callbacks
    //-------------------------------------------------------------------------
    
    void SetGlobalStopCallback(AudioCallback callback);
    
    //-------------------------------------------------------------------------
    // Stats
    //-------------------------------------------------------------------------
    
    SDWORD GetActiveVoiceCount();
    SDWORD GetLoadedTrackCount();

} // namespace AudioSystem
