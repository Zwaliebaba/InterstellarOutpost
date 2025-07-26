#ifndef INCLUDED_SOUND_LIBRARY_3D_XAUDIO_H
#define INCLUDED_SOUND_LIBRARY_3D_XAUDIO_H

#include <x3daudio.h>
#include "sound_library_3d.h"

//*****************************************************************************
// Class SoundLibrary3dXAudio
//*****************************************************************************

class XAudioChannel;

class SoundLibrary3dXAudio : public SoundLibrary3d
{
  public:
    SoundLibrary3dXAudio();
    ~SoundLibrary3dXAudio() override;

    bool Initialise(int _mixFreq, int _numChannels, bool hw3d, int _mainBufNumSamples, int _musicBufNumSamples) override;

    bool Hardware3DSupport() override;
    int GetMaxChannels() override;
    int GetCPUOverhead() override;
    float GetChannelHealth(int _channel) override;					// 0.0 = BAD, 1.0 = GOOD
    int GetChannelBufSize(int _channel) const override;

    void ResetChannel(int _channel) override;					// Refills entire channel with data immediately

    void SetChannel3DMode(int _channel, int _mode) override;		// 0 = 3d, 1 = head relative, 2 = disabled
    void SetChannelPosition(int _channel, const Vector3& _pos, const Vector3& _vel) override;
    void SetChannelFrequency(int _channel, int _frequency) override;
    void SetChannelMinDistance(int _channel, float _minDistance) override;
    void SetChannelVolume(int _channel, float _volume) override;	// logarithmic, 0.0 - 10.0, 0=practially silent

    void EnableDspFX(int _channel, int _numFilters, const int* _filterTypes) override;
    void UpdateDspFX(int _channel, int _filterType, int _numParams, const float* _params) override;
    void DisableDspFX(int _channel) override;

    void SetListenerPosition(const Vector3& _pos, const Vector3& _front, const Vector3& _up, const Vector3& _vel) override;

    void Advance() override;

  private:
    void AdvanceChannel(int _channel);
    bool CallSoundCallback(int _channel, short* _samples, int _numSamples, int* _silenceRemaining);

    XAudioChannel* m_channels;

    // 3D Settings:
    X3DAUDIO_HANDLE m_x3dInstance;
    X3DAUDIO_LISTENER m_listener;
    bool m_3dSettingsChanged;
};

#endif
