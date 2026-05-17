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

using AudioTrackID = int32_t;    // Index into track array
using AudioVoiceID = int32_t;    // Index into voice array

#define AUDIO_INVALID_TRACK     (-1)
#define AUDIO_INVALID_VOICE     (-1)

//-----------------------------------------------------------------------------
// Audio Track - loaded sound data
//-----------------------------------------------------------------------------

struct AudioTrack
{
    // PCM data
    uint8_t* pData;
    uint32_t dataSize;
    WAVEFORMATEX format;
    
    // Track properties
    int32_t durationMs;
    int32_t volume;          // 0-100
    int32_t priority;
    int32_t audibleRadius;
    bool loop;
    
    // Resource info
    char* name;
    uint32_t nameHash;
    
    // Playback state
    uint32_t numPlaying;
    uint32_t lastPlayedTime;
};

//-----------------------------------------------------------------------------
// Audio Voice - active playback instance
//-----------------------------------------------------------------------------

struct AudioVoice
{
    IXAudio2SourceVoice* pVoice;
    AudioTrackID trackID;
    bool inUse;
    bool is3D;
    float x, y, z;          // 3D position
    void* userData;         // Game object pointer
};

//-----------------------------------------------------------------------------
// Callback Types
//-----------------------------------------------------------------------------

using AudioCallback = bool(*)(AudioVoiceID voiceID, void* userData);

//-----------------------------------------------------------------------------
// AudioSystem Namespace
//-----------------------------------------------------------------------------

namespace AudioSystem
{
    //-------------------------------------------------------------------------
    // Lifecycle
    //-------------------------------------------------------------------------
    
    bool Initialize();
    void Shutdown();
    bool IsInitialized();
    
    //-------------------------------------------------------------------------
    // Track Management (loading sounds)
    //-------------------------------------------------------------------------
    
    // Load a track from memory (WAV data)
    AudioTrackID LoadTrack(const uint8_t* pWavData, uint32_t wavSize);
    
    // Set track properties
    void SetTrackProperties(AudioTrackID track, int32_t volume, int32_t priority, 
                            int32_t audibleRadius, bool loop);
    
    // Set track name/hash for lookup
    void SetTrackName(AudioTrackID track, const char* name, uint32_t hash);
    
    // Release a track
    void ReleaseTrack(AudioTrackID track);
    
    // Get track info
    AudioTrack* GetTrack(AudioTrackID track);
    int32_t GetTrackDuration(AudioTrackID track);
    int32_t GetTrackVolume(AudioTrackID track);
    const char* GetTrackName(AudioTrackID track);
    uint32_t GetTrackHash(AudioTrackID track);
    
    // Find track by name/hash
    AudioTrackID FindTrackByName(const char* name);
    AudioTrackID FindTrackByHash(uint32_t hash);
    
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
    bool IsQueuePlaying();
    
    //-------------------------------------------------------------------------
    // Playback (3D positioned sounds)
    //-------------------------------------------------------------------------
    
    // Play at position
    AudioVoiceID Play3D(AudioTrackID track, int32_t x, int32_t y, int32_t z);
    AudioVoiceID Play3DWithCallback(AudioTrackID track, int32_t x, int32_t y, int32_t z,
                                     AudioCallback callback, void* userData);
    
    // Update 3D position of playing voice
    void SetVoicePosition(AudioVoiceID voice, int32_t x, int32_t y, int32_t z);
    
    // Set listener (player) position and orientation
    void SetListenerPosition(int32_t x, int32_t y, int32_t z);
    void SetListenerOrientation(int32_t fx, int32_t fy, int32_t fz);
    
    //-------------------------------------------------------------------------
    // Voice Control
    //-------------------------------------------------------------------------
    
    void StopVoice(AudioVoiceID voice);
    void PauseVoice(AudioVoiceID voice);
    void ResumeVoice(AudioVoiceID voice);
    
    bool IsVoicePlaying(AudioVoiceID voice);
    void* GetVoiceUserData(AudioVoiceID voice);
    void SetVoiceUserData(AudioVoiceID voice, void* userData);
    
    // Volume/pan for individual voice
    void SetVoiceVolume(AudioVoiceID voice, int32_t volume);
    void SetVoicePan(AudioVoiceID voice, int32_t pan);
    void SetVoiceFrequency(AudioVoiceID voice, int32_t freq);
    
    //-------------------------------------------------------------------------
    // Global Control
    //-------------------------------------------------------------------------
    
    void StopAll();
    void PauseAll();
    void ResumeAll();
    
    void SetMasterVolume(int32_t volume);
    int32_t GetMasterVolume();
    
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
    
    int32_t GetActiveVoiceCount();
    int32_t GetLoadedTrackCount();

} // namespace AudioSystem
