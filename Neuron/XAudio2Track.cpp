/*
 * XAudio2Track.cpp
 *
 * Bridge between legacy track/tracklib API and the new AudioSystem.
 * Maintains backward compatibility while using the simplified AudioSystem underneath.
 */
#include "pch.h"
#include "AudioSystem.h"
#include "tracklib.h"
#include "LegacyAudio.h"
#include "GTime.h"

//-----------------------------------------------------------------------------
// Sample Mapping - maps AUDIO_SAMPLE to AudioVoiceID
//-----------------------------------------------------------------------------

#define MAX_SAMPLE_MAP 256

struct SampleMapping
{
    bool inUse;
    AudioVoiceID voiceID;
    AUDIO_SAMPLE* pSample;
};

static SampleMapping g_sampleMap[MAX_SAMPLE_MAP] = {};
static int32_t g_numSamples = 0;

// Player position
static int32_t g_playerX = 0, g_playerY = 0, g_playerZ = 0;

//-----------------------------------------------------------------------------
// Helper: Allocate sample mapping slot
//-----------------------------------------------------------------------------

static int32_t AllocateSampleSlot()
{
    for (int i = 0; i < MAX_SAMPLE_MAP; i++)
    {
        if (!g_sampleMap[i].inUse)
        {
            g_sampleMap[i].inUse = true;
            g_sampleMap[i].voiceID = AUDIO_INVALID_VOICE;
            g_sampleMap[i].pSample = nullptr;
            g_numSamples++;
            return i;
        }
    }
    return -1;
}

static void FreeSampleSlot(int32_t slot)
{
    if (slot >= 0 && slot < MAX_SAMPLE_MAP && g_sampleMap[slot].inUse)
    {
        g_sampleMap[slot].inUse = false;
        g_sampleMap[slot].voiceID = AUDIO_INVALID_VOICE;
        g_sampleMap[slot].pSample = nullptr;
        g_numSamples--;
    }
}

//-----------------------------------------------------------------------------
// Callback bridge
//-----------------------------------------------------------------------------

static bool AudioSystemCallback(AudioVoiceID voiceID, void* userData)
{
    // Find the sample mapping for this voice
    for (int i = 0; i < MAX_SAMPLE_MAP; i++)
    {
        if (g_sampleMap[i].inUse && g_sampleMap[i].voiceID == voiceID)
        {
            AUDIO_SAMPLE* pSample = g_sampleMap[i].pSample;
            if (pSample)
                sound_FinishedCallback(pSample);
            FreeSampleSlot(i);
            break;
        }
    }
    return true;
}

//-----------------------------------------------------------------------------
// Library Init/Shutdown
//-----------------------------------------------------------------------------

bool sound_InitLibrary(void)
{
    if (!AudioSystem::Initialize())
        return false;
    
    std::fill(std::begin(g_sampleMap), std::end(g_sampleMap), SampleMapping{});
    g_numSamples = 0;
    
    AudioSystem::SetGlobalStopCallback(AudioSystemCallback);
    
    DebugTrace("sound_InitLibrary: AudioSystem initialized\n");
    return true;
}

void sound_ShutdownLibrary(void)
{
    AudioSystem::Shutdown();
    std::fill(std::begin(g_sampleMap), std::end(g_sampleMap), SampleMapping{});
    g_numSamples = 0;
    DebugTrace("sound_ShutdownLibrary: complete\n");
}

//-----------------------------------------------------------------------------
// Track Loading - stores AudioTrackID in TRACK::pMem
//-----------------------------------------------------------------------------

bool sound_ReadTrackFromFile(TRACK* psTrack, char szFileName[])
{
    Fatal("sound_ReadTrackFromFile: not implemented");
    return false;
}

bool sound_ReadTrackFromBuffer(TRACK* psTrack, void* pBuffer, uint32_t udwSize)
{
    if (!psTrack || !pBuffer || udwSize == 0)
        return false;
    
    AudioTrackID trackID = AudioSystem::LoadTrack(static_cast<const uint8_t*>(pBuffer), udwSize);
    if (trackID == AUDIO_INVALID_TRACK)
        return false;
    
    // Store the AudioTrackID as a pointer value in pMem
    psTrack->pMem = reinterpret_cast<void*>(static_cast<intptr_t>(trackID + 1)); // +1 so 0 means invalid
    psTrack->iTime = AudioSystem::GetTrackDuration(trackID);
    psTrack->bCompressed = false;
    
    return true;
}

void sound_FreeTrack(const TRACK* psTrack)
{
    if (!psTrack || !psTrack->pMem)
        return;
    
    AudioTrackID trackID = static_cast<AudioTrackID>(reinterpret_cast<intptr_t>(psTrack->pMem)) - 1;
    if (trackID >= 0)
        AudioSystem::ReleaseTrack(trackID);
}

//-----------------------------------------------------------------------------
// Helper: Get AudioTrackID from TRACK
//-----------------------------------------------------------------------------

static AudioTrackID GetAudioTrackID(TRACK* psTrack)
{
    if (!psTrack || !psTrack->pMem)
        return AUDIO_INVALID_TRACK;
    return static_cast<AudioTrackID>(reinterpret_cast<intptr_t>(psTrack->pMem)) - 1;
}

//-----------------------------------------------------------------------------
// 2D Playback
//-----------------------------------------------------------------------------

bool sound_Play2DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample, bool bQueued)
{
    if (!psTrack || !psSample)
        return false;
    
    AudioTrackID trackID = GetAudioTrackID(psTrack);
    if (trackID == AUDIO_INVALID_TRACK)
        return false;
    
    // Set track properties before playing
    AudioSystem::SetTrackProperties(trackID, psTrack->iVol, psTrack->iPriority,
                                     psTrack->iAudibleRadius, psTrack->bLoop);
    
    // Allocate sample mapping
    int32_t slot = AllocateSampleSlot();
    if (slot < 0)
        return false;
    
    // Play
    AudioVoiceID voiceID = AudioSystem::Play(trackID);
    if (voiceID == AUDIO_INVALID_VOICE)
    {
        FreeSampleSlot(slot);
        return false;
    }
    
    // Store mapping
    g_sampleMap[slot].voiceID = voiceID;
    g_sampleMap[slot].pSample = psSample;
    psSample->iSample = slot;
    
    return true;
}

//-----------------------------------------------------------------------------
// 3D Playback
//-----------------------------------------------------------------------------

bool sound_Play3DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample)
{
    if (!psTrack || !psSample)
        return false;
    
    AudioTrackID trackID = GetAudioTrackID(psTrack);
    if (trackID == AUDIO_INVALID_TRACK)
        return false;
    
    // Set track properties
    AudioSystem::SetTrackProperties(trackID, psTrack->iVol, psTrack->iPriority,
                                     psTrack->iAudibleRadius, psTrack->bLoop);
    
    // Allocate sample mapping
    int32_t slot = AllocateSampleSlot();
    if (slot < 0)
        return false;
    
    // Play at 3D position
    AudioVoiceID voiceID = AudioSystem::Play3D(trackID, psSample->x, psSample->y, psSample->z);
    if (voiceID == AUDIO_INVALID_VOICE)
    {
        FreeSampleSlot(slot);
        return false;
    }
    
    // Store mapping
    g_sampleMap[slot].voiceID = voiceID;
    g_sampleMap[slot].pSample = psSample;
    psSample->iSample = slot;
    
    AudioSystem::SetVoiceUserData(voiceID, psSample->psObj);
    
    return true;
}

//-----------------------------------------------------------------------------
// Sample Control
//-----------------------------------------------------------------------------

void sound_StopSample(int32_t iSample)
{
    if (iSample < 0 || iSample >= MAX_SAMPLE_MAP || !g_sampleMap[iSample].inUse)
        return;
    
    AudioSystem::StopVoice(g_sampleMap[iSample].voiceID);
    FreeSampleSlot(iSample);
}

void sound_ResumeSample(AUDIO_SAMPLE* psSample)
{
    if (!psSample || psSample->iSample < 0)
        return;
    
    int32_t slot = psSample->iSample;
    if (slot >= 0 && slot < MAX_SAMPLE_MAP && g_sampleMap[slot].inUse)
        AudioSystem::ResumeVoice(g_sampleMap[slot].voiceID);
}

bool sound_SampleIsFinished(AUDIO_SAMPLE* psSample)
{
    if (!psSample || psSample->iSample < 0)
        return true;
    
    int32_t slot = psSample->iSample;
    if (slot >= 0 && slot < MAX_SAMPLE_MAP && g_sampleMap[slot].inUse)
        return !AudioSystem::IsVoicePlaying(g_sampleMap[slot].voiceID);
    return true;
}

//-----------------------------------------------------------------------------
// Sample Properties
//-----------------------------------------------------------------------------

void sound_SetSamplePan(AUDIO_SAMPLE* psSample, int32_t iPan)
{
    if (!psSample || psSample->iSample < 0)
        return;
    int32_t slot = psSample->iSample;
    if (slot >= 0 && slot < MAX_SAMPLE_MAP && g_sampleMap[slot].inUse)
        AudioSystem::SetVoicePan(g_sampleMap[slot].voiceID, iPan);
}

void sound_SetSampleFreq(AUDIO_SAMPLE* psSample, int32_t iFreq)
{
    if (!psSample || psSample->iSample < 0)
        return;
    int32_t slot = psSample->iSample;
    if (slot >= 0 && slot < MAX_SAMPLE_MAP && g_sampleMap[slot].inUse)
        AudioSystem::SetVoiceFrequency(g_sampleMap[slot].voiceID, iFreq);
}

void sound_SetSampleVol(AUDIO_SAMPLE* psSample, int32_t iVol, bool bScale3D)
{
    if (!psSample || psSample->iSample < 0)
        return;
    int32_t slot = psSample->iSample;
    if (slot >= 0 && slot < MAX_SAMPLE_MAP && g_sampleMap[slot].inUse)
        AudioSystem::SetVoiceVolume(g_sampleMap[slot].voiceID, iVol);
}

void sound_SetSampleVolAll(int iVol)
{
    AudioSystem::SetMasterVolume(iVol);
}

int sound_GetMaxVolume(void)
{
    return AUDIO_VOL_MAX;
}

int sound_GetNumSamples(void)
{
    return g_numSamples;
}

bool sound_QueueSamplePlaying(void)
{
    return AudioSystem::IsQueuePlaying();
}

//-----------------------------------------------------------------------------
// 3D Positioning
//-----------------------------------------------------------------------------

void sound_SetPlayerPos(int32_t iX, int32_t iY, int32_t iZ)
{
    g_playerX = iX;
    g_playerY = iY;
    g_playerZ = iZ;
    AudioSystem::SetListenerPosition(iX, iY, iZ);
}

void sound_SetPlayerOrientation(int32_t iX, int32_t iY, int32_t iZ)
{
    AudioSystem::SetListenerOrientation(iX, iY, iZ);
}

void sound_SetObjectPosition(int32_t iSample, int32_t iX, int32_t iY, int32_t iZ)
{
    if (iSample < 0 || iSample >= MAX_SAMPLE_MAP || !g_sampleMap[iSample].inUse)
        return;
    AudioSystem::SetVoicePosition(g_sampleMap[iSample].voiceID, iX, iY, iZ);
}

//-----------------------------------------------------------------------------
// Object/Callback
//-----------------------------------------------------------------------------

void* sound_GetObject(int32_t iSample)
{
    if (iSample < 0 || iSample >= MAX_SAMPLE_MAP || !g_sampleMap[iSample].inUse)
        return nullptr;
    return AudioSystem::GetVoiceUserData(g_sampleMap[iSample].voiceID);
}

void sound_SetObject(int32_t iSample, void* pObj)
{
    if (iSample >= 0 && iSample < MAX_SAMPLE_MAP && g_sampleMap[iSample].inUse)
        AudioSystem::SetVoiceUserData(g_sampleMap[iSample].voiceID, pObj);
}

void sound_SetCallback(int32_t iSample, AUDIO_CALLBACK pCallBack)
{
    // Callbacks are handled through the sample's pCallback field
}

//-----------------------------------------------------------------------------
// Global Control
//-----------------------------------------------------------------------------

void sound_PauseAll(void)
{
    AudioSystem::PauseAll();
}

void sound_ResumeAll(void)
{
    AudioSystem::ResumeAll();
}

void sound_StopAll(void)
{
    AudioSystem::StopAll();
    // Clear all mappings
    for (int i = 0; i < MAX_SAMPLE_MAP; i++)
        FreeSampleSlot(i);
}

void sound_Update(void)
{
    AudioSystem::Update();
}

//-----------------------------------------------------------------------------
// Streaming (not implemented)
//-----------------------------------------------------------------------------

bool sound_PlayStream(AUDIO_SAMPLE* psSample, const char szFileName[], int32_t iVol)
{
    DebugTrace("sound_PlayStream: not implemented\n");
    return false;
}

//-----------------------------------------------------------------------------
// DirectSound compatibility (returns nullptr)
//-----------------------------------------------------------------------------

LPDIRECTSOUND sound_GetDirectSoundObj(void)
{
    return nullptr;
}
