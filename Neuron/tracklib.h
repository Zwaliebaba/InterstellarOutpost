#pragma once

//-----------------------------------------------------------------------------
// Audio Backend: XAudio2
// This is the primary audio system supporting both x86 and x64 builds.
//-----------------------------------------------------------------------------

#include <dsound.h>   // For LPDIRECTSOUND type (legacy API compatibility)

#include "track.h"

#define	KHZ22					(22050L)
#define	KHZ11					(11025L)

#define	USE_COMPRESSED_SPEECH	0

bool sound_InitLibrary(void);
void sound_ShutdownLibrary(void);

bool sound_ReadTrackFromFile(TRACK* psTrack, char szFileName[]);
bool sound_ReadTrackFromBuffer(TRACK* psTrack, void* pBuffer, uint32_t udwSize);
void sound_FreeTrack(const TRACK* psTrack);

bool sound_Play2DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample, bool bQueued);
bool sound_Play3DSample(TRACK* psTrack, AUDIO_SAMPLE* psSample);
void sound_StopSample(int32_t iSample);

void sound_ResumeSample(AUDIO_SAMPLE* psSample);

bool sound_PlayStream(AUDIO_SAMPLE* psSample, const char szFileName[], int32_t iVol);

void sound_SetSamplePan(AUDIO_SAMPLE* psSample, int32_t iPan);
void sound_SetSampleFreq(AUDIO_SAMPLE* psSample, int32_t iFreq);
void sound_SetSampleVol(AUDIO_SAMPLE* psSample, int32_t iVol, bool bScale3D);
void sound_SetSampleVolAll(int iVol);

int sound_GetMaxVolume(void);

int sound_GetNumSamples(void);
bool sound_SampleIsFinished(AUDIO_SAMPLE* psSample);
bool sound_QueueSamplePlaying(void);

void sound_SetPlayerPos(int32_t iX, int32_t iY, int32_t iZ);
void sound_SetPlayerOrientation(int32_t iX, int32_t iY, int32_t iZ);
void sound_SetObjectPosition(int32_t iSample, int32_t iX, int32_t iY, int32_t iZ);

void* sound_GetObject(int32_t iSample);
void sound_SetObject(int32_t iSample, void* pObj);

void sound_SetCallback(int32_t iSample, AUDIO_CALLBACK pCallBack);

void sound_PauseAll(void);
void sound_ResumeAll(void);
void sound_StopAll(void);
void sound_Update(void);

uint32_t sound_GetGameTime(void);

// Returns DirectSound object (nullptr for XAudio2 backend)
LPDIRECTSOUND sound_GetDirectSoundObj(void);

// Internal functions used by both backends
bool sound_GetSystemActive(void);
void sound_SetStoppedCallback(AUDIO_CALLBACK pCallBack);
void sound_FinishedCallback(AUDIO_SAMPLE* psSample);
