/*
 * XAudio2Track.cpp
 *
 * XAudio2 backend implementation for the track/sound system.
 * Replaces QStrack.cpp when USE_XAUDIO2 is defined.
 *
 * Part of the QMixer to XAudio2 migration.
 */
#include "pch.h"

#ifdef USE_XAUDIO2

#include "XAudio2Context.h"
#include "SoundBuffer.h"
#include "tracklib.h"
#include "audio.h"

//-----------------------------------------------------------------------------
// Constants
//-----------------------------------------------------------------------------

#define XAUDIO2_SAMPLE_RATE     22050
#define MAX_SAMPLES             256

//-----------------------------------------------------------------------------
// Track Data - stored in TRACK::pMem
//-----------------------------------------------------------------------------

struct XAudio2TrackData
{
    SoundBuffer buffer;         // Audio data
    WAVEFORMATEX format;        // Wave format
};

//-----------------------------------------------------------------------------
// Sample State - maps to voice index
//-----------------------------------------------------------------------------

struct SampleState
{
    BOOL inUse;
    SDWORD voiceIndex;
    AUDIO_SAMPLE* pSample;
    AUDIO_CALLBACK callback;
    void* pObject;
};

static SampleState g_samples[MAX_SAMPLES] = {};
static SDWORD g_numSamples = 0;
static BOOL g_bSystemActive = FALSE;

// Player/listener position
static float g_playerX = 0.0f, g_playerY = 0.0f, g_playerZ = 0.0f;
static float g_playerFX = 0.0f, g_playerFY = 0.0f, g_playerFZ = 1.0f;

// Callback function from track.cpp
static AUDIO_CALLBACK g_stoppedCallback = nullptr;

//-----------------------------------------------------------------------------
// Internal Helpers
//-----------------------------------------------------------------------------

static SDWORD AllocateSample()
{
    for (int i = 0; i < MAX_SAMPLES; i++)
    {
        if (!g_samples[i].inUse)
        {
            g_samples[i].inUse = TRUE;
            g_samples[i].voiceIndex = -1;
            g_samples[i].pSample = nullptr;
            g_samples[i].callback = nullptr;
            g_samples[i].pObject = nullptr;
            g_numSamples++;
            return i;
        }
    }
    return -1;
}

static void FreeSample(SDWORD sampleIndex)
{
    if (sampleIndex < 0 || sampleIndex >= MAX_SAMPLES)
        return;

    if (g_samples[sampleIndex].inUse)
    {
        if (g_samples[sampleIndex].voiceIndex >= 0)
            XAudio2Context::ReleaseVoice(g_samples[sampleIndex].voiceIndex);

        g_samples[sampleIndex].inUse = FALSE;
        g_samples[sampleIndex].voiceIndex = -1;
        g_samples[sampleIndex].pSample = nullptr;
        g_numSamples--;
    }
}

static void OnVoiceFinished(SDWORD voiceIndex, void* pUserData)
{
    // Find the sample using this voice
    for (int i = 0; i < MAX_SAMPLES; i++)
    {
        if (g_samples[i].inUse && g_samples[i].voiceIndex == voiceIndex)
        {
            AUDIO_SAMPLE* pSample = g_samples[i].pSample;
            AUDIO_CALLBACK callback = g_samples[i].callback;

            // Call the sample callback if set
            if (callback != nullptr && pSample != nullptr)
                callback(pSample);

            // Call the global stopped callback
            if (g_stoppedCallback != nullptr && pSample != nullptr)
                g_stoppedCallback(pSample);

            // Free the sample slot
            FreeSample(i);
            break;
        }
    }
}

//-----------------------------------------------------------------------------
// Library Initialization
//-----------------------------------------------------------------------------

BOOL sound_InitLibrary(void)
{
    // Initialize sample array
    memset(g_samples, 0, sizeof(g_samples));
    g_numSamples = 0;

    // Set up voice finished callback
    XAudio2Context::SetVoiceFinishedCallback(OnVoiceFinished);

    g_bSystemActive = TRUE;

    DBPRINTF(("XAudio2Track: sound_InitLibrary complete\n"));
    return TRUE;
}

void sound_ShutdownLibrary(void)
{
    g_bSystemActive = FALSE;

    // Stop all samples
    sound_StopAll();

    // Clear sample array
    memset(g_samples, 0, sizeof(g_samples));
    g_numSamples = 0;

    DBPRINTF(("XAudio2Track: sound_ShutdownLibrary complete\n"));
}

//-----------------------------------------------------------------------------
// Track Loading
//-----------------------------------------------------------------------------

BOOL sound_ReadTrackFromFile(TRACK* psTrack, char szFileName[])
{
    // Not typically used - audio loads from memory via resource system
    DBERROR(("XAudio2Track: sound_ReadTrackFromFile not implemented"));
    return FALSE;
}

BOOL sound_ReadTrackFromBuffer(TRACK* psTrack, void* pBuffer, UDWORD udwSize)
{
    if (psTrack == nullptr || pBuffer == nullptr || udwSize == 0)
        return FALSE;

    // Allocate track data
    XAudio2TrackData* pTrackData = static_cast<XAudio2TrackData*>(MALLOC(sizeof(XAudio2TrackData)));
    if (pTrackData == nullptr)
        return FALSE;

    memset(pTrackData, 0, sizeof(XAudio2TrackData));

    // Load WAV from buffer
    if (!SoundBufferUtils::LoadFromMemory(static_cast<uint8_t*>(pBuffer), udwSize, &pTrackData->buffer))
    {
        FREE(pTrackData);
        return FALSE;
    }

    // Copy format
    memcpy(&pTrackData->format, &pTrackData->buffer.format, sizeof(WAVEFORMATEX));

    // Store duration
    psTrack->iTime = pTrackData->buffer.durationMs;
    psTrack->bCompressed = pTrackData->buffer.isCompressed;
    psTrack->pMem = pTrackData;

    return TRUE;
}

void sound_FreeTrack(const TRACK* psTrack)
{
    if (psTrack == nullptr || psTrack->pMem == nullptr)
        return;

    XAudio2TrackData* pTrackData = static_cast<XAudio2TrackData*>(psTrack->pMem);
    SoundBufferUtils::Free(&pTrackData->buffer);
    FREE(pTrackData);
}

//-----------------------------------------------------------------------------
// Sample Playback
//-----------------------------------------------------------------------------

BOOL sound_Play2DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample, BOOL bQueued)
{
    if (psTrack == nullptr || psSample == nullptr)
        return FALSE;

    XAudio2TrackData* pTrackData = static_cast<XAudio2TrackData*>(psTrack->pMem);
    if (pTrackData == nullptr)
        return FALSE;

    // Allocate sample slot
    SDWORD sampleIndex = AllocateSample();
    if (sampleIndex < 0)
    {
        DBPRINTF(("XAudio2Track: No free sample slots\n"));
        return FALSE;
    }

    // Acquire voice
    SDWORD channelIndex = bQueued ? XAUDIO2_CHANNEL_QUEUE : XAUDIO2_CHANNEL_FX;
    SDWORD voiceIndex = XAudio2Context::AcquireVoice(FALSE, psTrack->iPriority, &pTrackData->format);
    if (voiceIndex < 0)
    {
        FreeSample(sampleIndex);
        return FALSE;
    }

    // Set up sample state
    g_samples[sampleIndex].voiceIndex = voiceIndex;
    g_samples[sampleIndex].pSample = psSample;
    psSample->iSample = sampleIndex;

    // Set volume
    float vol = static_cast<float>(psTrack->iVol) / AUDIO_VOL_MAX;
    XAudio2Context::SetVoiceVolume(voiceIndex, vol);

    // Play
    if (!XAudio2Context::Play(voiceIndex, pTrackData->buffer.pData, pTrackData->buffer.dataSize, psTrack->bLoop))
    {
        FreeSample(sampleIndex);
        return FALSE;
    }

    return TRUE;
}

BOOL sound_Play3DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample)
{
    if (psTrack == nullptr || psSample == nullptr)
        return FALSE;

    XAudio2TrackData* pTrackData = static_cast<XAudio2TrackData*>(psTrack->pMem);
    if (pTrackData == nullptr)
        return FALSE;

    // Allocate sample slot
    SDWORD sampleIndex = AllocateSample();
    if (sampleIndex < 0)
        return FALSE;

    // Acquire 3D voice
    SDWORD voiceIndex = XAudio2Context::AcquireVoice(TRUE, psTrack->iPriority, &pTrackData->format);
    if (voiceIndex < 0)
    {
        FreeSample(sampleIndex);
        return FALSE;
    }

    // Set up sample state
    g_samples[sampleIndex].voiceIndex = voiceIndex;
    g_samples[sampleIndex].pSample = psSample;
    psSample->iSample = sampleIndex;

    // Set 3D position
    XAudio2Context::SetVoice3DPosition(voiceIndex,
        static_cast<float>(psSample->x),
        static_cast<float>(psSample->y),
        static_cast<float>(psSample->z));

    // Set volume
    float vol = static_cast<float>(psTrack->iVol) / AUDIO_VOL_MAX;
    XAudio2Context::SetVoiceVolume(voiceIndex, vol);

    // Play
    if (!XAudio2Context::Play(voiceIndex, pTrackData->buffer.pData, pTrackData->buffer.dataSize, psTrack->bLoop))
    {
        FreeSample(sampleIndex);
        return FALSE;
    }

    return TRUE;
}

void sound_StopSample(SDWORD iSample)
{
    if (iSample < 0 || iSample >= MAX_SAMPLES)
        return;

    if (g_samples[iSample].inUse && g_samples[iSample].voiceIndex >= 0)
    {
        XAudio2Context::StopVoice(g_samples[iSample].voiceIndex);
        FreeSample(iSample);
    }
}

void sound_ResumeSample(AUDIO_SAMPLE* psSample)
{
    if (psSample == nullptr || psSample->iSample < 0)
        return;

    SDWORD sampleIndex = psSample->iSample;
    if (g_samples[sampleIndex].inUse && g_samples[sampleIndex].voiceIndex >= 0)
        XAudio2Context::ResumeVoice(g_samples[sampleIndex].voiceIndex);
}

//-----------------------------------------------------------------------------
// Streaming
//-----------------------------------------------------------------------------

BOOL sound_PlayStream(AUDIO_SAMPLE* psSample, const char szFileName[], SDWORD iVol)
{
    // Streaming not yet implemented - would need to read file in chunks
    DBERROR(("XAudio2Track: sound_PlayStream not implemented"));
    return FALSE;
}

//-----------------------------------------------------------------------------
// Sample Properties
//-----------------------------------------------------------------------------

void sound_SetSamplePan(AUDIO_SAMPLE* psSample, SDWORD iPan)
{
    if (psSample == nullptr || psSample->iSample < 0)
        return;

    SDWORD sampleIndex = psSample->iSample;
    if (g_samples[sampleIndex].inUse && g_samples[sampleIndex].voiceIndex >= 0)
    {
        // Convert from 0-100 range to -1.0 to 1.0
        float pan = (static_cast<float>(iPan) - 50.0f) / 50.0f;
        XAudio2Context::SetVoicePan(g_samples[sampleIndex].voiceIndex, pan);
    }
}

void sound_SetSampleFreq(AUDIO_SAMPLE* psSample, SDWORD iFreq)
{
    if (psSample == nullptr || psSample->iSample < 0)
        return;

    SDWORD sampleIndex = psSample->iSample;
    if (g_samples[sampleIndex].inUse && g_samples[sampleIndex].voiceIndex >= 0)
    {
        IXAudio2SourceVoice* pVoice = XAudio2Context::GetVoice(g_samples[sampleIndex].voiceIndex);
        if (pVoice != nullptr)
        {
            // Convert frequency to ratio (relative to original sample rate)
            float ratio = static_cast<float>(iFreq) / XAUDIO2_SAMPLE_RATE;
            pVoice->SetFrequencyRatio(ratio);
        }
    }
}

void sound_SetSampleVol(AUDIO_SAMPLE* psSample, SDWORD iVol, BOOL bScale3D)
{
    if (psSample == nullptr || psSample->iSample < 0)
        return;

    SDWORD sampleIndex = psSample->iSample;
    if (g_samples[sampleIndex].inUse && g_samples[sampleIndex].voiceIndex >= 0)
    {
        float vol = static_cast<float>(iVol) / AUDIO_VOL_MAX;
        XAudio2Context::SetVoiceVolume(g_samples[sampleIndex].voiceIndex, vol);
    }
}

void sound_SetSampleVolAll(int iVol)
{
    float vol = static_cast<float>(iVol) / AUDIO_VOL_MAX;
    XAudio2Context::SetMasterVolume(vol);
}

int sound_GetMaxVolume(void)
{
    return 32767;
}

int sound_GetNumSamples(void)
{
    return g_numSamples;
}

BOOL sound_SampleIsFinished(AUDIO_SAMPLE* psSample)
{
    if (psSample == nullptr || psSample->iSample < 0)
        return TRUE;

    SDWORD sampleIndex = psSample->iSample;
    if (!g_samples[sampleIndex].inUse)
        return TRUE;

    return XAudio2Context::IsVoiceDone(g_samples[sampleIndex].voiceIndex);
}

BOOL sound_QueueSamplePlaying(void)
{
    // Check if queue channel is playing
    return !XAudio2Context::IsVoiceDone(XAUDIO2_CHANNEL_QUEUE);
}

//-----------------------------------------------------------------------------
// 3D Audio
//-----------------------------------------------------------------------------

void sound_SetPlayerPos(SDWORD iX, SDWORD iY, SDWORD iZ)
{
    g_playerX = static_cast<float>(iX);
    g_playerY = static_cast<float>(iY);
    g_playerZ = static_cast<float>(iZ);
    XAudio2Context::SetListenerPosition(g_playerX, g_playerY, g_playerZ, g_playerFX, g_playerFY, g_playerFZ);
}

void sound_SetPlayerOrientation(SDWORD iX, SDWORD iY, SDWORD iZ)
{
    g_playerFX = static_cast<float>(iX);
    g_playerFY = static_cast<float>(iY);
    g_playerFZ = static_cast<float>(iZ);
    XAudio2Context::SetListenerPosition(g_playerX, g_playerY, g_playerZ, g_playerFX, g_playerFY, g_playerFZ);
}

void sound_SetObjectPosition(SDWORD iSample, SDWORD iX, SDWORD iY, SDWORD iZ)
{
    if (iSample < 0 || iSample >= MAX_SAMPLES)
        return;

    if (g_samples[iSample].inUse && g_samples[iSample].voiceIndex >= 0)
    {
        XAudio2Context::SetVoice3DPosition(g_samples[iSample].voiceIndex,
            static_cast<float>(iX),
            static_cast<float>(iY),
            static_cast<float>(iZ));
    }
}

//-----------------------------------------------------------------------------
// Object/Callback Management
//-----------------------------------------------------------------------------

void* sound_GetObject(SDWORD iSample)
{
    if (iSample < 0 || iSample >= MAX_SAMPLES)
        return nullptr;
    return g_samples[iSample].pObject;
}

void sound_SetObject(SDWORD iSample, void* pObj)
{
    if (iSample >= 0 && iSample < MAX_SAMPLES)
        g_samples[iSample].pObject = pObj;
}

void sound_SetCallback(SDWORD iSample, AUDIO_CALLBACK pCallBack)
{
    if (iSample >= 0 && iSample < MAX_SAMPLES)
        g_samples[iSample].callback = pCallBack;
}

//-----------------------------------------------------------------------------
// Global Control
//-----------------------------------------------------------------------------

void sound_PauseAll(void)
{
    XAudio2Context::PauseAll();
}

void sound_ResumeAll(void)
{
    XAudio2Context::ResumeAll();
}

void sound_StopAll(void)
{
    XAudio2Context::StopAll();

    // Clear all sample slots
    for (int i = 0; i < MAX_SAMPLES; i++)
    {
        if (g_samples[i].inUse)
            FreeSample(i);
    }
}

void sound_Update(void)
{
    XAudio2Context::Update();
}

UDWORD sound_GetGameTime(void)
{
    return gameTime;  // From GTime.h
}

//-----------------------------------------------------------------------------
// DirectSound Compatibility (returns nullptr for XAudio2)
//-----------------------------------------------------------------------------

LPDIRECTSOUND sound_GetDirectSoundObj(void)
{
    // XAudio2 doesn't use DirectSound
    return nullptr;
}

//-----------------------------------------------------------------------------
// System State
//-----------------------------------------------------------------------------

BOOL sound_GetSystemActive(void)
{
    return g_bSystemActive;
}

void sound_SetStoppedCallback(AUDIO_CALLBACK pCallBack)
{
    g_stoppedCallback = pCallBack;
}

void sound_FinishedCallback(AUDIO_SAMPLE* psSample)
{
    // Called when a sample finishes - handled in OnVoiceFinished
}

#endif // USE_XAUDIO2
