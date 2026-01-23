/*
 * XAudio2Context.h
 *
 * XAudio2 audio device management and voice pool.
 * Replaces QMixer for modern Windows audio support (x86/x64).
 *
 * Part of the QMixer to XAudio2 migration.
 */
#pragma once

#ifdef USE_XAUDIO2

#include <xaudio2.h>
#include <x3daudio.h>
#include <wrl/client.h>  // For ComPtr
#include "pieTypes.h"

// Link XAudio2 library
#pragma comment(lib, "xaudio2.lib")

//-----------------------------------------------------------------------------
// Constants
//-----------------------------------------------------------------------------

#define XAUDIO2_MAX_VOICES          200     // Match QMixer channel count
#define XAUDIO2_3D_VOICES           20      // 3D positioned voices
#define XAUDIO2_2D_VOICES           3       // Fixed 2D voices (queue, stream, fx)
#define XAUDIO2_SAMPLE_RATE         22050   // Match QMixer sample rate

// Fixed 2D channel indices (match QMixer QS_CHANNEL_* defines)
#define XAUDIO2_CHANNEL_QUEUE       0
#define XAUDIO2_CHANNEL_STREAM      1
#define XAUDIO2_CHANNEL_FX          2

//-----------------------------------------------------------------------------
// Voice State
//-----------------------------------------------------------------------------

enum class VoiceState
{
    Free,           // Voice available for use
    Playing,        // Voice is playing audio
    Paused,         // Voice is paused
    Stopping        // Voice is stopping (fade out)
};

//-----------------------------------------------------------------------------
// Voice Info - tracks state of each source voice
//-----------------------------------------------------------------------------

struct VoiceInfo
{
    IXAudio2SourceVoice* pVoice;    // XAudio2 source voice
    VoiceState state;               // Current state
    SDWORD priority;                // Priority for voice stealing
    BOOL is3D;                      // TRUE if 3D positioned
    float x, y, z;                  // 3D position (if is3D)
    void* pUserData;                // User callback data
};

//-----------------------------------------------------------------------------
// Voice Callback - handles playback completion
//-----------------------------------------------------------------------------

class XAudio2VoiceCallback : public IXAudio2VoiceCallback
{
public:
    XAudio2VoiceCallback(int voiceIndex);
    virtual ~XAudio2VoiceCallback() = default;

    // IXAudio2VoiceCallback methods
    void STDMETHODCALLTYPE OnStreamEnd() override;
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 samplesRequired) override {}
    void STDMETHODCALLTYPE OnBufferEnd(void* pBufferContext) override;
    void STDMETHODCALLTYPE OnBufferStart(void* pBufferContext) override {}
    void STDMETHODCALLTYPE OnLoopEnd(void* pBufferContext) override {}
    void STDMETHODCALLTYPE OnVoiceError(void* pBufferContext, HRESULT error) override;

private:
    int m_voiceIndex;
};

//-----------------------------------------------------------------------------
// XAudio2 Context Namespace
//-----------------------------------------------------------------------------

namespace XAudio2Context
{
    //-------------------------------------------------------------------------
    // Initialization
    //-------------------------------------------------------------------------

    /*
     * Initialize XAudio2 engine and create voice pool.
     *
     * @param hWnd          Window handle (for focus handling)
     * @param maxSameSamples Max instances of same sample playing
     * @return              TRUE on success
     */
    BOOL Initialize(HWND hWnd, SDWORD maxSameSamples);

    /*
     * Shutdown XAudio2 and release all resources.
     *
     * @return              TRUE on success
     */
    BOOL Shutdown();

    /*
     * Check if XAudio2 is initialized.
     *
     * @return              TRUE if initialized
     */
    BOOL IsInitialized();

    //-------------------------------------------------------------------------
    // Engine Control
    //-------------------------------------------------------------------------

    /*
     * Start the audio engine (enable playback).
     */
    void Start();

    /*
     * Stop the audio engine (pause all playback).
     */
    void Stop();

    /*
     * Update audio system (call once per frame).
     * Updates 3D audio calculations.
     */
    void Update();

    //-------------------------------------------------------------------------
    // Voice Management
    //-------------------------------------------------------------------------

    /*
     * Acquire a voice for playback.
     *
     * @param is3D          TRUE for 3D positioned voice
     * @param priority      Priority for voice stealing
     * @param pFormat       Wave format for the voice
     * @return              Voice index, or -1 if none available
     */
    SDWORD AcquireVoice(BOOL is3D, SDWORD priority, const WAVEFORMATEX* pFormat);

    /*
     * Release a voice back to the pool.
     *
     * @param voiceIndex    Voice index to release
     */
    void ReleaseVoice(SDWORD voiceIndex);

    /*
     * Get a source voice by index.
     *
     * @param voiceIndex    Voice index
     * @return              Source voice pointer, or nullptr
     */
    IXAudio2SourceVoice* GetVoice(SDWORD voiceIndex);

    /*
     * Get voice info by index.
     *
     * @param voiceIndex    Voice index
     * @return              Voice info pointer, or nullptr
     */
    VoiceInfo* GetVoiceInfo(SDWORD voiceIndex);

    //-------------------------------------------------------------------------
    // Playback Control
    //-------------------------------------------------------------------------

    /*
     * Play audio on a voice.
     *
     * @param voiceIndex    Voice index
     * @param pBuffer       Audio buffer to play
     * @param bufferSize    Buffer size in bytes
     * @param loop          TRUE to loop playback
     * @return              TRUE on success
     */
    BOOL Play(SDWORD voiceIndex, const uint8_t* pBuffer, UDWORD bufferSize, BOOL loop);

    /*
     * Stop playback on a voice.
     *
     * @param voiceIndex    Voice index
     */
    void StopVoice(SDWORD voiceIndex);

    /*
     * Pause playback on a voice.
     *
     * @param voiceIndex    Voice index
     */
    void PauseVoice(SDWORD voiceIndex);

    /*
     * Resume playback on a voice.
     *
     * @param voiceIndex    Voice index
     */
    void ResumeVoice(SDWORD voiceIndex);

    /*
     * Check if a voice has finished playing.
     *
     * @param voiceIndex    Voice index
     * @return              TRUE if finished
     */
    BOOL IsVoiceDone(SDWORD voiceIndex);

    /*
     * Stop all voices.
     */
    void StopAll();

    /*
     * Pause all voices.
     */
    void PauseAll();

    /*
     * Resume all voices.
     */
    void ResumeAll();

    //-------------------------------------------------------------------------
    // Volume and Pan
    //-------------------------------------------------------------------------

    /*
     * Set master volume.
     *
     * @param volume        Volume (0.0 to 1.0)
     */
    void SetMasterVolume(float volume);

    /*
     * Get master volume.
     *
     * @return              Volume (0.0 to 1.0)
     */
    float GetMasterVolume();

    /*
     * Set voice volume.
     *
     * @param voiceIndex    Voice index
     * @param volume        Volume (0.0 to 1.0)
     */
    void SetVoiceVolume(SDWORD voiceIndex, float volume);

    /*
     * Set voice pan (2D voices only).
     *
     * @param voiceIndex    Voice index
     * @param pan           Pan (-1.0 left to 1.0 right)
     */
    void SetVoicePan(SDWORD voiceIndex, float pan);

    //-------------------------------------------------------------------------
    // 3D Audio
    //-------------------------------------------------------------------------

    /*
     * Set listener position and orientation.
     *
     * @param x, y, z       Listener position
     * @param fx, fy, fz    Listener forward vector
     */
    void SetListenerPosition(float x, float y, float z,
                             float fx, float fy, float fz);

    /*
     * Set 3D voice position.
     *
     * @param voiceIndex    Voice index
     * @param x, y, z       Voice position
     */
    void SetVoice3DPosition(SDWORD voiceIndex, float x, float y, float z);

    /*
     * Set 3D audio distance parameters.
     *
     * @param minDistance   Distance at which volume is max
     * @param maxDistance   Distance at which volume is min
     */
    void Set3DDistanceParams(float minDistance, float maxDistance);

    //-------------------------------------------------------------------------
    // Callbacks
    //-------------------------------------------------------------------------

    /*
     * Set callback for when a voice finishes playing.
     *
     * @param callback      Callback function pointer
     */
    using VoiceFinishedCallback = void(*)(SDWORD voiceIndex, void* pUserData);
    void SetVoiceFinishedCallback(VoiceFinishedCallback callback);

    /*
     * Called by voice callback when playback ends.
     * Internal use only.
     */
    void OnVoiceFinished(SDWORD voiceIndex);

} // namespace XAudio2Context

#endif // USE_XAUDIO2
