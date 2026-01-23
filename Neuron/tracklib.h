#pragma once

//-----------------------------------------------------------------------------
// Audio Backend Selection
// Define USE_XAUDIO2 to use XAudio2 (supports x64)
// Otherwise uses QMixer (x86 only)
//-----------------------------------------------------------------------------

// Enable XAudio2 backend (supports x64):
#define USE_XAUDIO2

// Always need dsound.h for LPDIRECTSOUND type (legacy API compatibility)
#include <dsound.h>

#ifdef USE_XAUDIO2
#include <xaudio2.h>
#endif

#include "track.h"

#define	KHZ22					(22050L)
#define	KHZ11					(11025L)

#define	USE_COMPRESSED_SPEECH	0

BOOL sound_InitLibrary(void);
void sound_ShutdownLibrary(void);

BOOL sound_ReadTrackFromFile(TRACK* psTrack, char szFileName[]);
BOOL sound_ReadTrackFromBuffer(TRACK* psTrack, void* pBuffer, UDWORD udwSize);
void sound_FreeTrack(const TRACK* psTrack);

BOOL sound_Play2DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample, BOOL bQueued);
BOOL sound_Play3DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample);
void sound_StopSample(SDWORD iSample);

void sound_ResumeSample(AUDIO_SAMPLE* psSample);

BOOL sound_PlayStream(AUDIO_SAMPLE* psSample, const char szFileName[], SDWORD iVol);

void sound_SetSamplePan(AUDIO_SAMPLE* psSample, SDWORD iPan);
void sound_SetSampleFreq(AUDIO_SAMPLE* psSample, SDWORD iFreq);
void sound_SetSampleVol(AUDIO_SAMPLE* psSample, SDWORD iVol, BOOL bScale3D);
void sound_SetSampleVolAll(int iVol);

int sound_GetMaxVolume(void);

int sound_GetNumSamples(void);
BOOL sound_SampleIsFinished(AUDIO_SAMPLE* psSample);
BOOL sound_QueueSamplePlaying(void);

void sound_SetPlayerPos(SDWORD iX, SDWORD iY, SDWORD iZ);
void sound_SetPlayerOrientation(SDWORD iX, SDWORD iY, SDWORD iZ);
void sound_SetObjectPosition(SDWORD iSample, SDWORD iX, SDWORD iY, SDWORD iZ);

void* sound_GetObject(SDWORD iSample);
void sound_SetObject(SDWORD iSample, void* pObj);

void sound_SetCallback(SDWORD iSample, AUDIO_CALLBACK pCallBack);

void sound_PauseAll(void);
void sound_ResumeAll(void);
void sound_StopAll(void);
void sound_Update(void);

UDWORD sound_GetGameTime(void);

// Returns DirectSound object (nullptr for XAudio2 backend)
LPDIRECTSOUND sound_GetDirectSoundObj(void);

// Internal functions used by both backends
BOOL sound_GetSystemActive(void);
void sound_SetStoppedCallback(AUDIO_CALLBACK pCallBack);
void sound_FinishedCallback(AUDIO_SAMPLE* psSample);
