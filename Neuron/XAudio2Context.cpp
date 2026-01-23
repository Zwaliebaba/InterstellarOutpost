/*
 * XAudio2Context.cpp
 *
 * XAudio2 audio device management and voice pool implementation.
 * This is the primary audio system (QMixer has been removed).
 *
 * Part of the QMixer to XAudio2 migration.
 */
#include "pch.h"
#include "XAudio2Context.h"
#include <cmath>

//-----------------------------------------------------------------------------
// Module State
//-----------------------------------------------------------------------------

static IXAudio2* g_pXAudio2 = nullptr;
static IXAudio2MasteringVoice* g_pMasterVoice = nullptr;
static X3DAUDIO_HANDLE g_x3dInstance = {};
static BOOL g_bInitialized = FALSE;
static SDWORD g_maxSameSamples = 2;

// Voice pool
static VoiceInfo g_voices[XAUDIO2_MAX_VOICES] = {};
static XAudio2VoiceCallback* g_voiceCallbacks[XAUDIO2_MAX_VOICES] = {};

// 3D Audio state
static X3DAUDIO_LISTENER g_listener = {};
static float g_minDistance = 300.0f;
static float g_maxDistance = 3000.0f;

// Callback
static XAudio2Context::VoiceFinishedCallback g_finishedCallback = nullptr;

// Default wave format (mono 16-bit PCM at 22050Hz)
static WAVEFORMATEX g_defaultFormat = {
    WAVE_FORMAT_PCM,    // wFormatTag
    1,                  // nChannels (mono)
    XAUDIO2_SAMPLE_RATE,// nSamplesPerSec
    XAUDIO2_SAMPLE_RATE * 2, // nAvgBytesPerSec (22050 * 2 bytes)
    2,                  // nBlockAlign (1 channel * 2 bytes)
    16,                 // wBitsPerSample
    0                   // cbSize
};

//-----------------------------------------------------------------------------
// Voice Callback Implementation
//-----------------------------------------------------------------------------

XAudio2VoiceCallback::XAudio2VoiceCallback(int voiceIndex)
    : m_voiceIndex(voiceIndex)
{
}

void STDMETHODCALLTYPE XAudio2VoiceCallback::OnStreamEnd()
{
    // Not used - we use OnBufferEnd instead
}

void STDMETHODCALLTYPE XAudio2VoiceCallback::OnBufferEnd(void* pBufferContext)
{
    XAudio2Context::OnVoiceFinished(m_voiceIndex);
}

void STDMETHODCALLTYPE XAudio2VoiceCallback::OnVoiceError(void* pBufferContext, HRESULT error)
{
    DBERROR(("XAudio2: Voice %d error: 0x%08X", m_voiceIndex, error));
}

//-----------------------------------------------------------------------------
// XAudio2 Context Implementation
//-----------------------------------------------------------------------------

namespace XAudio2Context
{

BOOL Initialize(HWND hWnd, SDWORD maxSameSamples)
{
    if (g_bInitialized)
    {
        DBPRINTF(("XAudio2Context::Initialize: Already initialized\n"));
        return TRUE;
    }

    g_maxSameSamples = maxSameSamples;

    // Initialize COM (required for XAudio2)
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE)
    {
        DBERROR(("XAudio2Context::Initialize: CoInitializeEx failed: 0x%08X", hr));
        return FALSE;
    }

    // Create XAudio2 engine
    hr = XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr))
    {
        DBERROR(("XAudio2Context::Initialize: XAudio2Create failed: 0x%08X", hr));
        return FALSE;
    }

    // Create mastering voice
    hr = g_pXAudio2->CreateMasteringVoice(
        &g_pMasterVoice,
        XAUDIO2_DEFAULT_CHANNELS,
        XAUDIO2_SAMPLE_RATE,
        0,
        nullptr,
        nullptr);

    if (FAILED(hr))
    {
        DBERROR(("XAudio2Context::Initialize: CreateMasteringVoice failed: 0x%08X", hr));
        g_pXAudio2->Release();
        g_pXAudio2 = nullptr;
        return FALSE;
    }

    // Get channel mask for X3DAudio
    DWORD channelMask = 0;
    XAUDIO2_VOICE_DETAILS details;
    g_pMasterVoice->GetVoiceDetails(&details);

    // Assume stereo if we can't determine
    if (details.InputChannels == 2)
        channelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    else
        channelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;

    // Initialize X3DAudio for 3D positioning
    hr = X3DAudioInitialize(channelMask, X3DAUDIO_SPEED_OF_SOUND, g_x3dInstance);
    if (FAILED(hr))
    {
        DBPRINTF(("XAudio2Context::Initialize: X3DAudioInitialize failed, 3D audio disabled\n"));
        // Continue without 3D audio - not fatal
    }

    // Initialize voice pool
    for (int i = 0; i < XAUDIO2_MAX_VOICES; i++)
    {
        g_voices[i].pVoice = nullptr;
        g_voices[i].state = VoiceState::Free;
        g_voices[i].priority = 0;
        g_voices[i].is3D = FALSE;
        g_voices[i].x = g_voices[i].y = g_voices[i].z = 0.0f;
        g_voices[i].pUserData = nullptr;
        g_voiceCallbacks[i] = nullptr;
    }

    // Initialize listener at origin
    g_listener.Position = { 0.0f, 0.0f, 0.0f };
    g_listener.OrientFront = { 0.0f, 0.0f, 1.0f };
    g_listener.OrientTop = { 0.0f, 1.0f, 0.0f };
    g_listener.Velocity = { 0.0f, 0.0f, 0.0f };

    g_bInitialized = TRUE;
    DBPRINTF(("XAudio2Context::Initialize: Success - %d voice pool\n", XAUDIO2_MAX_VOICES));

    return TRUE;
}

BOOL Shutdown()
{
    if (!g_bInitialized)
        return TRUE;

    // Stop all playback
    StopAll();

    // Destroy all source voices
    for (int i = 0; i < XAUDIO2_MAX_VOICES; i++)
    {
        if (g_voices[i].pVoice != nullptr)
        {
            g_voices[i].pVoice->DestroyVoice();
            g_voices[i].pVoice = nullptr;
        }
        if (g_voiceCallbacks[i] != nullptr)
        {
            delete g_voiceCallbacks[i];
            g_voiceCallbacks[i] = nullptr;
        }
        g_voices[i].state = VoiceState::Free;
    }

    // Destroy mastering voice
    if (g_pMasterVoice != nullptr)
    {
        g_pMasterVoice->DestroyVoice();
        g_pMasterVoice = nullptr;
    }

    // Release XAudio2
    if (g_pXAudio2 != nullptr)
    {
        g_pXAudio2->Release();
        g_pXAudio2 = nullptr;
    }

    g_bInitialized = FALSE;
    DBPRINTF(("XAudio2Context::Shutdown: Complete\n"));

    return TRUE;
}

BOOL IsInitialized()
{
    return g_bInitialized;
}

void Start()
{
    if (g_pXAudio2 != nullptr)
        g_pXAudio2->StartEngine();
}

void Stop()
{
    if (g_pXAudio2 != nullptr)
        g_pXAudio2->StopEngine();
}

void Update()
{
    // Update 3D audio calculations for all 3D voices
    if (!g_bInitialized)
        return;

    for (int i = 0; i < XAUDIO2_MAX_VOICES; i++)
    {
        if (g_voices[i].state == VoiceState::Playing && g_voices[i].is3D)
        {
            // Recalculate 3D audio for this voice
            SetVoice3DPosition(i, g_voices[i].x, g_voices[i].y, g_voices[i].z);
        }
    }
}

//-----------------------------------------------------------------------------
// Voice Management
//-----------------------------------------------------------------------------

SDWORD AcquireVoice(BOOL is3D, SDWORD priority, const WAVEFORMATEX* pFormat)
{
    if (!g_bInitialized)
        return -1;

    const WAVEFORMATEX* format = pFormat ? pFormat : &g_defaultFormat;


    // First pass: find a free voice
    int startIndex = is3D ? XAUDIO2_2D_VOICES : 0;
    int endIndex = is3D ? XAUDIO2_MAX_VOICES : XAUDIO2_2D_VOICES;

    for (int i = startIndex; i < endIndex; i++)
    {
        if (g_voices[i].state == VoiceState::Free)
        {
            // Destroy existing voice if format might not match
            // (voices are created on demand with the correct format)
            if (g_voices[i].pVoice != nullptr)
            {
                g_voices[i].pVoice->DestroyVoice();
                g_voices[i].pVoice = nullptr;
            }
            if (g_voiceCallbacks[i] != nullptr)
            {
                delete g_voiceCallbacks[i];
                g_voiceCallbacks[i] = nullptr;
            }

            // Create voice with the specified format
            g_voiceCallbacks[i] = new XAudio2VoiceCallback(i);

            HRESULT hr = g_pXAudio2->CreateSourceVoice(
                &g_voices[i].pVoice,
                format,
                0,
                XAUDIO2_DEFAULT_FREQ_RATIO,
                g_voiceCallbacks[i],
                nullptr,
                nullptr);

            if (FAILED(hr))
            {
                DBERROR(("XAudio2Context::AcquireVoice: CreateSourceVoice failed: 0x%08X", hr));
                delete g_voiceCallbacks[i];
                g_voiceCallbacks[i] = nullptr;
                continue;
            }

            g_voices[i].state = VoiceState::Playing;
            g_voices[i].priority = priority;
            g_voices[i].is3D = is3D;
            return i;
        }
    }

    // Second pass: steal lowest priority voice
    SDWORD lowestPriority = priority;
    SDWORD stealIndex = -1;

    for (int i = startIndex; i < endIndex; i++)
    {
        if (g_voices[i].priority < lowestPriority)
        {
            lowestPriority = g_voices[i].priority;
            stealIndex = i;
        }
    }

    if (stealIndex >= 0)
    {
        // Stop the voice we're stealing
        StopVoice(stealIndex);
        g_voices[stealIndex].state = VoiceState::Playing;
        g_voices[stealIndex].priority = priority;
        g_voices[stealIndex].is3D = is3D;
        return stealIndex;
    }

    return -1;  // No voice available
}

void ReleaseVoice(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    StopVoice(voiceIndex);
    g_voices[voiceIndex].state = VoiceState::Free;
    g_voices[voiceIndex].pUserData = nullptr;
}

IXAudio2SourceVoice* GetVoice(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return nullptr;
    return g_voices[voiceIndex].pVoice;
}

VoiceInfo* GetVoiceInfo(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return nullptr;
    return &g_voices[voiceIndex];
}

//-----------------------------------------------------------------------------
// Playback Control
//-----------------------------------------------------------------------------

BOOL Play(SDWORD voiceIndex, const uint8_t* pBuffer, UDWORD bufferSize, BOOL loop)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return FALSE;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice == nullptr)
        return FALSE;

    // Flush any pending buffers
    pVoice->FlushSourceBuffers();

    // Submit new buffer
    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = bufferSize;
    buffer.pAudioData = pBuffer;
    buffer.Flags = XAUDIO2_END_OF_STREAM;
    if (loop)
        buffer.LoopCount = XAUDIO2_LOOP_INFINITE;

    HRESULT hr = pVoice->SubmitSourceBuffer(&buffer);
    if (FAILED(hr))
    {
        DBERROR(("XAudio2Context::Play: SubmitSourceBuffer failed: 0x%08X", hr));
        return FALSE;
    }

    // Start playback
    hr = pVoice->Start(0);
    if (FAILED(hr))
    {
        DBERROR(("XAudio2Context::Play: Start failed: 0x%08X", hr));
        return FALSE;
    }

    g_voices[voiceIndex].state = VoiceState::Playing;
    return TRUE;
}

void StopVoice(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice != nullptr)
    {
        pVoice->Stop(0);
        pVoice->FlushSourceBuffers();
    }
    g_voices[voiceIndex].state = VoiceState::Free;
}

void PauseVoice(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice != nullptr && g_voices[voiceIndex].state == VoiceState::Playing)
    {
        pVoice->Stop(0);
        g_voices[voiceIndex].state = VoiceState::Paused;
    }
}

void ResumeVoice(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice != nullptr && g_voices[voiceIndex].state == VoiceState::Paused)
    {
        pVoice->Start(0);
        g_voices[voiceIndex].state = VoiceState::Playing;
    }
}

BOOL IsVoiceDone(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return TRUE;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice == nullptr)
        return TRUE;

    XAUDIO2_VOICE_STATE state;
    pVoice->GetState(&state);
    return state.BuffersQueued == 0;
}

void StopAll()
{
    for (int i = 0; i < XAUDIO2_MAX_VOICES; i++)
    {
        if (g_voices[i].state != VoiceState::Free)
            StopVoice(i);
    }
}

void PauseAll()
{
    for (int i = 0; i < XAUDIO2_MAX_VOICES; i++)
    {
        if (g_voices[i].state == VoiceState::Playing)
            PauseVoice(i);
    }
}

void ResumeAll()
{
    for (int i = 0; i < XAUDIO2_MAX_VOICES; i++)
    {
        if (g_voices[i].state == VoiceState::Paused)
            ResumeVoice(i);
    }
}

//-----------------------------------------------------------------------------
// Volume and Pan
//-----------------------------------------------------------------------------

void SetMasterVolume(float volume)
{
    if (g_pMasterVoice != nullptr)
        g_pMasterVoice->SetVolume(volume);
}

float GetMasterVolume()
{
    float volume = 1.0f;
    if (g_pMasterVoice != nullptr)
        g_pMasterVoice->GetVolume(&volume);
    return volume;
}

void SetVoiceVolume(SDWORD voiceIndex, float volume)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice != nullptr)
        pVoice->SetVolume(volume);
}

void SetVoicePan(SDWORD voiceIndex, float pan)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice == nullptr || g_pMasterVoice == nullptr)
        return;

    // Get output channel count
    XAUDIO2_VOICE_DETAILS details;
    g_pMasterVoice->GetVoiceDetails(&details);

    if (details.InputChannels == 2)
    {
        // Stereo output - apply pan using output matrix
        // Pan: -1 = full left, 0 = center, 1 = full right
        float left = 0.5f - pan * 0.5f;
        float right = 0.5f + pan * 0.5f;
        float matrix[2] = { left, right };  // Mono source to stereo output
        pVoice->SetOutputMatrix(nullptr, 1, 2, matrix);
    }
}

//-----------------------------------------------------------------------------
// 3D Audio
//-----------------------------------------------------------------------------

void SetListenerPosition(float x, float y, float z,
                         float fx, float fy, float fz)
{
    g_listener.Position = { x, y, z };
    g_listener.OrientFront = { fx, fy, fz };
}

void SetVoice3DPosition(SDWORD voiceIndex, float x, float y, float z)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    if (!g_voices[voiceIndex].is3D)
        return;

    IXAudio2SourceVoice* pVoice = g_voices[voiceIndex].pVoice;
    if (pVoice == nullptr || g_pMasterVoice == nullptr)
        return;

    // Store position
    g_voices[voiceIndex].x = x;
    g_voices[voiceIndex].y = y;
    g_voices[voiceIndex].z = z;

    // Set up emitter
    X3DAUDIO_EMITTER emitter = {};
    emitter.Position = { x, y, z };
    emitter.OrientFront = { 0.0f, 0.0f, 1.0f };
    emitter.OrientTop = { 0.0f, 1.0f, 0.0f };
    emitter.ChannelCount = 1;
    emitter.CurveDistanceScaler = g_minDistance;
    emitter.DopplerScaler = 1.0f;

    // Calculate 3D audio
    X3DAUDIO_DSP_SETTINGS dspSettings = {};
    XAUDIO2_VOICE_DETAILS details;
    g_pMasterVoice->GetVoiceDetails(&details);

    float matrix[8] = {};  // Support up to 8 output channels
    dspSettings.SrcChannelCount = 1;
    dspSettings.DstChannelCount = details.InputChannels;
    dspSettings.pMatrixCoefficients = matrix;

    X3DAudioCalculate(
        g_x3dInstance,
        &g_listener,
        &emitter,
        X3DAUDIO_CALCULATE_MATRIX | X3DAUDIO_CALCULATE_DOPPLER,
        &dspSettings);

    // Apply to voice
    pVoice->SetOutputMatrix(nullptr, 1, details.InputChannels, matrix);
    pVoice->SetFrequencyRatio(dspSettings.DopplerFactor);
}

void Set3DDistanceParams(float minDistance, float maxDistance)
{
    g_minDistance = minDistance;
    g_maxDistance = maxDistance;
}

//-----------------------------------------------------------------------------
// Callbacks
//-----------------------------------------------------------------------------

void SetVoiceFinishedCallback(VoiceFinishedCallback callback)
{
    g_finishedCallback = callback;
}

void OnVoiceFinished(SDWORD voiceIndex)
{
    if (voiceIndex < 0 || voiceIndex >= XAUDIO2_MAX_VOICES)
        return;

    // Mark voice as free
    VoiceState prevState = g_voices[voiceIndex].state;
    g_voices[voiceIndex].state = VoiceState::Free;

    // Call user callback if set
    if (g_finishedCallback != nullptr && prevState == VoiceState::Playing)
    {
        g_finishedCallback(voiceIndex, g_voices[voiceIndex].pUserData);
    }
}

} // namespace XAudio2Context
