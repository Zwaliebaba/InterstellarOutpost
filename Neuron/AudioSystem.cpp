/*
 * AudioSystem.cpp
 *
 * Unified audio system implementation using XAudio2.
 * Merges functionality from XAudio2Context, XAudio2Track, and SoundBuffer.
 */
#include "pch.h"
#include "AudioSystem.h"
#include "GTime.h"
#include <cmath>

//-----------------------------------------------------------------------------
// WAV File Parsing Constants
//-----------------------------------------------------------------------------

#define RIFF_ID     0x46464952  // 'RIFF'
#define WAVE_ID     0x45564157  // 'WAVE'
#define FMT_ID      0x20746D66  // 'fmt '
#define DATA_ID     0x61746164  // 'data'

#pragma pack(push, 1)
struct RIFFHeader { uint32_t chunkID, chunkSize, format; };
struct WAVChunkHeader { uint32_t chunkID, chunkSize; };
struct WAVFormatChunk { uint16_t audioFormat, numChannels; uint32_t sampleRate, byteRate; uint16_t blockAlign, bitsPerSample; };
#pragma pack(pop)

//-----------------------------------------------------------------------------
// Module State
//-----------------------------------------------------------------------------

static IXAudio2* g_pXAudio2 = nullptr;
static IXAudio2MasteringVoice* g_pMasterVoice = nullptr;
static X3DAUDIO_HANDLE g_x3dInstance = {};
static bool g_bInitialized = false;

// Track storage
static AudioTrack g_tracks[AUDIO_MAX_TRACKS] = {};
static int32_t g_numTracks = 0;

// Voice pool
static AudioVoice g_voices[AUDIO_MAX_VOICES] = {};
static int32_t g_numActiveVoices = 0;

// Listener state
static X3DAUDIO_LISTENER g_listener = {};
static float g_listenerX = 0, g_listenerY = 0, g_listenerZ = 0;

// Callbacks
static AudioCallback g_globalStopCallback = nullptr;

// Master volume
static int32_t g_masterVolume = AUDIO_VOL_MAX;

//-----------------------------------------------------------------------------
// Voice Callback Class
//-----------------------------------------------------------------------------

class VoiceCallback : public IXAudio2VoiceCallback
{
public:
    int voiceIndex;
    volatile bool finished;  // Flag set by audio thread
    VoiceCallback(int idx) : voiceIndex(idx), finished(false) {}
    
    void STDMETHODCALLTYPE OnStreamEnd() override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
    void STDMETHODCALLTYPE OnBufferStart(void*) override {}
    void STDMETHODCALLTYPE OnLoopEnd(void*) override {}
    void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT) override {}
    
    void STDMETHODCALLTYPE OnBufferEnd(void* pBufferContext) override
    {
        // Just mark as finished - don't access game state from audio thread
        finished = true;
    }
};

static VoiceCallback* g_voiceCallbacks[AUDIO_MAX_VOICES] = {};

//-----------------------------------------------------------------------------
// WAV Parsing Helper
//-----------------------------------------------------------------------------

static bool ParseWAV(const uint8_t* pData, uint32_t size, AudioTrack* pTrack)
{
    if (!pData || size < sizeof(RIFFHeader) || !pTrack)
        return false;
    
    const uint8_t* pCur = pData;
    const uint8_t* pEnd = pData + size;
    
    // Check RIFF header
    const RIFFHeader* riff = reinterpret_cast<const RIFFHeader*>(pCur);
    if (riff->chunkID != RIFF_ID || riff->format != WAVE_ID)
        return false;
    pCur += sizeof(RIFFHeader);
    
    bool foundFmt = false, foundData = false;
    
    while (pCur + sizeof(WAVChunkHeader) <= pEnd)
    {
        const WAVChunkHeader* chunk = reinterpret_cast<const WAVChunkHeader*>(pCur);
        const uint8_t* chunkData = pCur + sizeof(WAVChunkHeader);
        
        if (chunkData + chunk->chunkSize > pEnd)
            break;
        
        if (chunk->chunkID == FMT_ID && chunk->chunkSize >= sizeof(WAVFormatChunk))
        {
            const WAVFormatChunk* fmt = reinterpret_cast<const WAVFormatChunk*>(chunkData);
            pTrack->format.wFormatTag = fmt->audioFormat;
            pTrack->format.nChannels = fmt->numChannels;
            pTrack->format.nSamplesPerSec = fmt->sampleRate;
            pTrack->format.nAvgBytesPerSec = fmt->byteRate;
            pTrack->format.nBlockAlign = fmt->blockAlign;
            pTrack->format.wBitsPerSample = fmt->bitsPerSample;
            pTrack->format.cbSize = 0;
            foundFmt = true;
        }
        else if (chunk->chunkID == DATA_ID)
        {
            pTrack->pData = static_cast<uint8_t*>(malloc(chunk->chunkSize));
            if (!pTrack->pData)
                return false;
            memcpy(pTrack->pData, chunkData, chunk->chunkSize);
            pTrack->dataSize = chunk->chunkSize;
            foundData = true;
        }
        
        pCur += sizeof(WAVChunkHeader) + ((chunk->chunkSize + 1) & ~1);
    }
    
    if (foundFmt && foundData && pTrack->format.nAvgBytesPerSec > 0)
    {
        pTrack->durationMs = (pTrack->dataSize * 1000) / pTrack->format.nAvgBytesPerSec;
        return true;
    }
    
    if (pTrack->pData) { free(pTrack->pData); pTrack->pData = nullptr; }
    return false;
}

//-----------------------------------------------------------------------------
// Implementation
//-----------------------------------------------------------------------------

namespace AudioSystem
{

bool Initialize()
{
    if (g_bInitialized)
        return true;
    
    // Initialize COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE)
    {
        Fatal("AudioSystem: CoInitializeEx failed");
        return false;
    }
    
    // Create XAudio2
    hr = XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr))
    {
        Fatal("AudioSystem: XAudio2Create failed: 0x%08X", hr);
        return false;
    }
    
    // Create mastering voice
    hr = g_pXAudio2->CreateMasteringVoice(&g_pMasterVoice, XAUDIO2_DEFAULT_CHANNELS, 
                                           AUDIO_SAMPLE_RATE);
    if (FAILED(hr))
    {
        Fatal("AudioSystem: CreateMasteringVoice failed: 0x%08X", hr);
        g_pXAudio2->Release();
        g_pXAudio2 = nullptr;
        return false;
    }
    
    // Initialize X3DAudio
    DWORD channelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    X3DAudioInitialize(channelMask, X3DAUDIO_SPEED_OF_SOUND, g_x3dInstance);
    
    // Initialize arrays
    memset(g_tracks, 0, sizeof(g_tracks));
    memset(g_voices, 0, sizeof(g_voices));
    memset(g_voiceCallbacks, 0, sizeof(g_voiceCallbacks));
    
    // Initialize listener
    g_listener.Position = { 0, 0, 0 };
    g_listener.OrientFront = { 0, 0, 1 };
    g_listener.OrientTop = { 0, 1, 0 };
    
    g_bInitialized = true;
    DebugTrace("AudioSystem: Initialized successfully\n");
    return true;
}

void Shutdown()
{
    if (!g_bInitialized)
        return;
    
    StopAll();
    
    // Destroy voices
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
    {
        if (g_voices[i].pVoice)
        {
            g_voices[i].pVoice->Stop(0);
            g_voices[i].pVoice->FlushSourceBuffers();
            
            // Wait for the audio thread to finish processing
            XAUDIO2_VOICE_STATE state;
            do {
                g_voices[i].pVoice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
            } while (state.BuffersQueued > 0);
            
            g_voices[i].pVoice->DestroyVoice();
            g_voices[i].pVoice = nullptr;
        }
        if (g_voiceCallbacks[i])
        {
            delete g_voiceCallbacks[i];
            g_voiceCallbacks[i] = nullptr;
        }
    }
    
    // Release tracks
    for (int i = 0; i < AUDIO_MAX_TRACKS; i++)
    {
        if (g_tracks[i].pData)
        {
            free(g_tracks[i].pData);
            g_tracks[i].pData = nullptr;
        }
        if (g_tracks[i].name)
        {
            free(g_tracks[i].name);
            g_tracks[i].name = nullptr;
        }
    }
    
    if (g_pMasterVoice) { g_pMasterVoice->DestroyVoice(); g_pMasterVoice = nullptr; }
    if (g_pXAudio2) { g_pXAudio2->Release(); g_pXAudio2 = nullptr; }
    
    g_bInitialized = false;
    DebugTrace("AudioSystem: Shutdown complete\n");
}

bool IsInitialized() { return g_bInitialized; }

//-----------------------------------------------------------------------------
// Track Management
//-----------------------------------------------------------------------------

AudioTrackID LoadTrack(const uint8_t* pWavData, uint32_t wavSize)
{
    if (!g_bInitialized || !pWavData || wavSize == 0)
        return AUDIO_INVALID_TRACK;
    
    // Find free slot
    AudioTrackID id = AUDIO_INVALID_TRACK;
    for (int i = 0; i < AUDIO_MAX_TRACKS; i++)
    {
        if (g_tracks[i].pData == nullptr)
        {
            id = i;
            break;
        }
    }
    
    if (id == AUDIO_INVALID_TRACK)
    {
        Fatal("AudioSystem: No free track slots");
        return AUDIO_INVALID_TRACK;
    }
    
    // Parse WAV
    AudioTrack& track = g_tracks[id];
    memset(&track, 0, sizeof(AudioTrack));
    
    if (!ParseWAV(pWavData, wavSize, &track))
    {
        Fatal("AudioSystem: Failed to parse WAV data");
        return AUDIO_INVALID_TRACK;
    }
    
    // Set defaults
    track.volume = AUDIO_VOL_MAX;
    track.priority = 1;
    track.audibleRadius = 1800;
    track.loop = false;
    
    g_numTracks++;
    return id;
}

void SetTrackProperties(AudioTrackID track, int32_t volume, int32_t priority, 
                        int32_t audibleRadius, bool loop)
{
    if (track < 0 || track >= AUDIO_MAX_TRACKS || !g_tracks[track].pData)
        return;
    
    g_tracks[track].volume = volume;
    g_tracks[track].priority = priority;
    g_tracks[track].audibleRadius = audibleRadius;
    g_tracks[track].loop = loop;
}

void SetTrackName(AudioTrackID track, const char* name, uint32_t hash)
{
    if (track < 0 || track >= AUDIO_MAX_TRACKS || !g_tracks[track].pData)
        return;
    
    if (g_tracks[track].name)
        free(g_tracks[track].name);
    
    if (name)
    {
        size_t len = strlen(name) + 1;
        g_tracks[track].name = static_cast<char*>(malloc(len));
        strcpy(g_tracks[track].name, name);
    }
    g_tracks[track].nameHash = hash;
}

void ReleaseTrack(AudioTrackID track)
{
    if (track < 0 || track >= AUDIO_MAX_TRACKS)
        return;
    
    AudioTrack& t = g_tracks[track];
    
    // Stop all voices using this track and wait for XAudio2 to finish
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
    {
        if (g_voices[i].inUse && g_voices[i].trackID == track)
        {
            if (g_voices[i].pVoice)
            {
                g_voices[i].pVoice->Stop(0);
                g_voices[i].pVoice->FlushSourceBuffers();
                
                // Wait for XAudio2 to finish processing this voice
                XAUDIO2_VOICE_STATE state;
                do {
                    g_voices[i].pVoice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
                } while (state.BuffersQueued > 0);
            }
            
            // Mark voice as no longer in use
            g_voices[i].inUse = false;
            g_numActiveVoices--;
        }
    }
    
    // Now safe to free the buffer
    if (t.pData) { free(t.pData); t.pData = nullptr; }
    if (t.name) { free(t.name); t.name = nullptr; }
    memset(&t, 0, sizeof(AudioTrack));
    g_numTracks--;
}

AudioTrack* GetTrack(AudioTrackID track)
{
    if (track < 0 || track >= AUDIO_MAX_TRACKS || !g_tracks[track].pData)
        return nullptr;
    return &g_tracks[track];
}

int32_t GetTrackDuration(AudioTrackID track)
{
    AudioTrack* t = GetTrack(track);
    return t ? t->durationMs : 0;
}

int32_t GetTrackVolume(AudioTrackID track)
{
    AudioTrack* t = GetTrack(track);
    return t ? t->volume : 0;
}

const char* GetTrackName(AudioTrackID track)
{
    AudioTrack* t = GetTrack(track);
    return t ? t->name : nullptr;
}

uint32_t GetTrackHash(AudioTrackID track)
{
    AudioTrack* t = GetTrack(track);
    return t ? t->nameHash : 0;
}

AudioTrackID FindTrackByName(const char* name)
{
    if (!name) return AUDIO_INVALID_TRACK;
    for (int i = 0; i < AUDIO_MAX_TRACKS; i++)
        if (g_tracks[i].name && strcmp(g_tracks[i].name, name) == 0)
            return i;
    return AUDIO_INVALID_TRACK;
}

AudioTrackID FindTrackByHash(uint32_t hash)
{
    for (int i = 0; i < AUDIO_MAX_TRACKS; i++)
        if (g_tracks[i].pData && g_tracks[i].nameHash == hash)
            return i;
    return AUDIO_INVALID_TRACK;
}

AudioTrackID GetAvailableTrackID()
{
    for (int i = 0; i < AUDIO_MAX_TRACKS; i++)
        if (!g_tracks[i].pData)
            return i;
    return AUDIO_INVALID_TRACK;
}

//-----------------------------------------------------------------------------
// Internal: Acquire a voice for playback
//-----------------------------------------------------------------------------

static AudioVoiceID AcquireVoice(AudioTrackID track, bool is3D)
{
    if (!g_bInitialized || track < 0 || !g_tracks[track].pData)
        return AUDIO_INVALID_VOICE;
    
    AudioTrack& t = g_tracks[track];
    
    // Find free voice slot
    int voiceIdx = -1;
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
    {
        if (!g_voices[i].inUse)
        {
            voiceIdx = i;
            break;
        }
    }
    
    if (voiceIdx < 0)
    {
        // Try to steal lowest priority voice
        int32_t lowestPri = t.priority;
        for (int i = 0; i < AUDIO_MAX_VOICES; i++)
        {
            AudioTrack* vt = GetTrack(g_voices[i].trackID);
            if (vt && vt->priority < lowestPri)
            {
                lowestPri = vt->priority;
                voiceIdx = i;
            }
        }
        
        if (voiceIdx >= 0)
            StopVoice(voiceIdx);
        else
            return AUDIO_INVALID_VOICE;
    }
    
    AudioVoice& voice = g_voices[voiceIdx];
    
    // Properly stop and wait for the voice before destroying (format may differ)
    if (voice.pVoice)
    {
        voice.pVoice->Stop(0);
        voice.pVoice->FlushSourceBuffers();
        
        // Wait for the audio thread to finish processing this voice
        XAUDIO2_VOICE_STATE state;
        do {
            voice.pVoice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        } while (state.BuffersQueued > 0);
        
        voice.pVoice->DestroyVoice();
        voice.pVoice = nullptr;
    }
    if (g_voiceCallbacks[voiceIdx])
    {
        delete g_voiceCallbacks[voiceIdx];
        g_voiceCallbacks[voiceIdx] = nullptr;
    }
    
    // Create new voice with track's format
    g_voiceCallbacks[voiceIdx] = new VoiceCallback(voiceIdx);
    
    HRESULT hr = g_pXAudio2->CreateSourceVoice(&voice.pVoice, &t.format, 0,
                                                XAUDIO2_DEFAULT_FREQ_RATIO,
                                                g_voiceCallbacks[voiceIdx]);
    if (FAILED(hr))
    {
        Fatal("AudioSystem: CreateSourceVoice failed: 0x%08X", hr);
        delete g_voiceCallbacks[voiceIdx];
        g_voiceCallbacks[voiceIdx] = nullptr;
        return AUDIO_INVALID_VOICE;
    }
    
    voice.trackID = track;
    voice.inUse = true;
    voice.is3D = is3D;
    voice.x = voice.y = voice.z = 0;
    voice.userData = nullptr;
    
    g_numActiveVoices++;
    t.numPlaying++;
    
    return voiceIdx;
}

static bool StartVoice(AudioVoiceID voiceID)
{
    if (voiceID < 0 || voiceID >= AUDIO_MAX_VOICES || !g_voices[voiceID].inUse)
        return false;
    
    AudioVoice& voice = g_voices[voiceID];
    AudioTrack* track = GetTrack(voice.trackID);
    if (!track || !voice.pVoice)
        return false;
    
    // Set volume
    float vol = (track->volume * g_masterVolume) / (float)(AUDIO_VOL_MAX * AUDIO_VOL_MAX);
    voice.pVoice->SetVolume(vol);
    
    // Submit buffer
    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = track->dataSize;
    buffer.pAudioData = track->pData;
    buffer.Flags = XAUDIO2_END_OF_STREAM;
    if (track->loop)
        buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
    
    HRESULT hr = voice.pVoice->SubmitSourceBuffer(&buffer);
    if (FAILED(hr))
    {
        Fatal("AudioSystem: SubmitSourceBuffer failed: 0x%08X", hr);
        return false;
    }
    
    hr = voice.pVoice->Start(0);
    if (FAILED(hr))
    {
        Fatal("AudioSystem: Start failed: 0x%08X", hr);
        return false;
    }
    
    track->lastPlayedTime = gameTime;
    return true;
}

//-----------------------------------------------------------------------------
// 2D Playback
//-----------------------------------------------------------------------------

AudioVoiceID Play(AudioTrackID track)
{
    AudioVoiceID voice = AcquireVoice(track, false);
    if (voice != AUDIO_INVALID_VOICE)
        StartVoice(voice);
    return voice;
}

AudioVoiceID PlayWithCallback(AudioTrackID track, AudioCallback callback, void* userData)
{
    AudioVoiceID voice = Play(track);
    if (voice != AUDIO_INVALID_VOICE)
        g_voices[voice].userData = userData;
    return voice;
}

AudioVoiceID PlayQueued(AudioTrackID track)
{
    return Play(track);  // Same as Play for now
}

bool IsQueuePlaying()
{
    // Check if any voice is playing
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
        if (g_voices[i].inUse)
            return true;
    return false;
}

//-----------------------------------------------------------------------------
// 3D Playback
//-----------------------------------------------------------------------------

AudioVoiceID Play3D(AudioTrackID track, int32_t x, int32_t y, int32_t z)
{
    AudioVoiceID voice = AcquireVoice(track, true);
    if (voice != AUDIO_INVALID_VOICE)
    {
        g_voices[voice].x = static_cast<float>(x);
        g_voices[voice].y = static_cast<float>(y);
        g_voices[voice].z = static_cast<float>(z);
        SetVoicePosition(voice, x, y, z);
        StartVoice(voice);
    }
    return voice;
}

AudioVoiceID Play3DWithCallback(AudioTrackID track, int32_t x, int32_t y, int32_t z,
                                 AudioCallback callback, void* userData)
{
    AudioVoiceID voice = Play3D(track, x, y, z);
    if (voice != AUDIO_INVALID_VOICE)
        g_voices[voice].userData = userData;
    return voice;
}

void SetVoicePosition(AudioVoiceID voice, int32_t x, int32_t y, int32_t z)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].inUse || !g_voices[voice].is3D)
        return;
    
    AudioVoice& v = g_voices[voice];
    v.x = static_cast<float>(x);
    v.y = static_cast<float>(y);
    v.z = static_cast<float>(z);
    
    if (!v.pVoice || !g_pMasterVoice)
        return;
    
    // Calculate 3D audio
    X3DAUDIO_EMITTER emitter = {};
    emitter.Position = { v.x, v.y, v.z };
    emitter.OrientFront = { 0, 0, 1 };
    emitter.OrientTop = { 0, 1, 0 };
    emitter.ChannelCount = 1;
    emitter.CurveDistanceScaler = 300.0f;
    
    XAUDIO2_VOICE_DETAILS details;
    g_pMasterVoice->GetVoiceDetails(&details);
    
    float matrix[8] = {};
    X3DAUDIO_DSP_SETTINGS dsp = {};
    dsp.SrcChannelCount = 1;
    dsp.DstChannelCount = details.InputChannels;
    dsp.pMatrixCoefficients = matrix;
    
    X3DAudioCalculate(g_x3dInstance, &g_listener, &emitter,
                      X3DAUDIO_CALCULATE_MATRIX | X3DAUDIO_CALCULATE_DOPPLER, &dsp);
    
    v.pVoice->SetOutputMatrix(nullptr, 1, details.InputChannels, matrix);
    v.pVoice->SetFrequencyRatio(dsp.DopplerFactor);
}

void SetListenerPosition(int32_t x, int32_t y, int32_t z)
{
    g_listenerX = static_cast<float>(x);
    g_listenerY = static_cast<float>(y);
    g_listenerZ = static_cast<float>(z);
    g_listener.Position = { g_listenerX, g_listenerY, g_listenerZ };
}

void SetListenerOrientation(int32_t fx, int32_t fy, int32_t fz)
{
    g_listener.OrientFront = { static_cast<float>(fx), static_cast<float>(fy), static_cast<float>(fz) };
}

//-----------------------------------------------------------------------------
// Voice Control
//-----------------------------------------------------------------------------

void StopVoice(AudioVoiceID voice)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].inUse)
        return;
    
    AudioVoice& v = g_voices[voice];
    if (v.pVoice)
    {
        v.pVoice->Stop(0);
        v.pVoice->FlushSourceBuffers();
        
        // Wait for the audio thread to finish processing this voice
        XAUDIO2_VOICE_STATE state;
        do {
            v.pVoice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        } while (state.BuffersQueued > 0);
    }
    
    AudioTrack* t = GetTrack(v.trackID);
    if (t && t->numPlaying > 0)
        t->numPlaying--;
    
    v.inUse = false;
    g_numActiveVoices--;
}

void PauseVoice(AudioVoiceID voice)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].inUse)
        return;
    if (g_voices[voice].pVoice)
        g_voices[voice].pVoice->Stop(0);
}

void ResumeVoice(AudioVoiceID voice)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].inUse)
        return;
    if (g_voices[voice].pVoice)
        g_voices[voice].pVoice->Start(0);
}

bool IsVoicePlaying(AudioVoiceID voice)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES)
        return false;
    return g_voices[voice].inUse;
}

void* GetVoiceUserData(AudioVoiceID voice)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES)
        return nullptr;
    return g_voices[voice].userData;
}

void SetVoiceUserData(AudioVoiceID voice, void* userData)
{
    if (voice >= 0 && voice < AUDIO_MAX_VOICES)
        g_voices[voice].userData = userData;
}

void SetVoiceVolume(AudioVoiceID voice, int32_t volume)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].pVoice)
        return;
    float vol = (volume * g_masterVolume) / (float)(AUDIO_VOL_MAX * AUDIO_VOL_MAX);
    g_voices[voice].pVoice->SetVolume(vol);
}

void SetVoicePan(AudioVoiceID voice, int32_t pan)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].pVoice || !g_pMasterVoice)
        return;
    
    XAUDIO2_VOICE_DETAILS details;
    g_pMasterVoice->GetVoiceDetails(&details);
    
    if (details.InputChannels == 2)
    {
        float p = (pan - 50) / 50.0f;
        float matrix[2] = { 0.5f - p * 0.5f, 0.5f + p * 0.5f };
        g_voices[voice].pVoice->SetOutputMatrix(nullptr, 1, 2, matrix);
    }
}

void SetVoiceFrequency(AudioVoiceID voice, int32_t freq)
{
    if (voice < 0 || voice >= AUDIO_MAX_VOICES || !g_voices[voice].pVoice)
        return;
    float ratio = freq / (float)AUDIO_SAMPLE_RATE;
    g_voices[voice].pVoice->SetFrequencyRatio(ratio);
}

//-----------------------------------------------------------------------------
// Global Control
//-----------------------------------------------------------------------------

void StopAll()
{
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
        if (g_voices[i].inUse)
            StopVoice(i);
}

void PauseAll()
{
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
        if (g_voices[i].inUse)
            PauseVoice(i);
}

void ResumeAll()
{
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
        if (g_voices[i].inUse)
            ResumeVoice(i);
}

void SetMasterVolume(int32_t volume)
{
    g_masterVolume = volume;
    if (g_pMasterVoice)
        g_pMasterVoice->SetVolume(volume / (float)AUDIO_VOL_MAX);
}

int32_t GetMasterVolume()
{
    return g_masterVolume;
}

//-----------------------------------------------------------------------------
// Update
//-----------------------------------------------------------------------------

void Update()
{
    // Check for finished voices (from audio thread callbacks)
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
    {
        if (g_voices[i].inUse && g_voiceCallbacks[i] && g_voiceCallbacks[i]->finished)
        {
            // Reset the finished flag
            g_voiceCallbacks[i]->finished = false;
            
            // Get track to update play count
            AudioTrack* t = GetTrack(g_voices[i].trackID);
            if (t && t->numPlaying > 0)
                t->numPlaying--;
            
            // Call global callback if set
            if (g_globalStopCallback)
                g_globalStopCallback(i, g_voices[i].userData);
            
            // Mark voice as free
            g_voices[i].inUse = false;
            g_numActiveVoices--;
        }
    }
    
    // Update 3D positions for all 3D voices
    for (int i = 0; i < AUDIO_MAX_VOICES; i++)
    {
        if (g_voices[i].inUse && g_voices[i].is3D)
        {
            SetVoicePosition(i, static_cast<int32_t>(g_voices[i].x),
                            static_cast<int32_t>(g_voices[i].y),
                            static_cast<int32_t>(g_voices[i].z));
        }
    }
}

//-----------------------------------------------------------------------------
// Callbacks & Stats
//-----------------------------------------------------------------------------

void SetGlobalStopCallback(AudioCallback callback)
{
    g_globalStopCallback = callback;
}

int32_t GetActiveVoiceCount()
{
    return g_numActiveVoices;
}

int32_t GetLoadedTrackCount()
{
    return g_numTracks;
}

} // namespace AudioSystem
