#pragma once

#include <dsound.h>
#include "track.h"

#pragma comment(lib, "dsound.lib")

bool audio_Init(HWND hWnd, bool bEnabled, AUDIO_CALLBACK pStopTrackCallback);
bool audio_Update();
bool audio_Shutdown();
bool audio_Disabled(void);

void* audio_LoadTrackFromBuffer(uint8_t* pBuffer, uint32_t udwSize);
bool audio_SetTrackVals(char szFileName[], bool bLoop, int* piID, int iVol, int iPriority, int iAudibleRadius, int VagID);
bool audio_SetTrackValsHashName(uint32_t hash, bool bLoop, int iTrack, int iVol, int iPriority, int iAudibleRadius, int VagID);
void audio_ReleaseTrack(const TRACK* psTrack);

bool audio_PlayStaticTrack(int32_t iX, int32_t iY, int iTrack);
bool audio_PlayObjStaticTrack(void* psObj, int iTrack);
bool audio_PlayObjStaticTrackCallback(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback);
bool audio_PlayObjDynamicTrack(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback);
bool audio_PlayClusterDynamicTrack(void* psClusterObj, int iTrack, AUDIO_CALLBACK pUserCallback);
void audio_StopObjTrack(void* psObj, int iTrack);
void audio_PlayTrack(int iTrack);
void audio_PlayCallbackTrack(int iTrack, AUDIO_CALLBACK pUserCallback);
bool audio_PlayStream(const char szFileName[], int32_t iVol, AUDIO_CALLBACK pUserCallback);
void audio_QueueTrack(int32_t iTrack);
void audio_QueueTrackMinDelay(int32_t iTrack, uint32_t iMinDelay);
void audio_QueueTrackMinDelayPos(int32_t iTrack, uint32_t iMinDelay, int32_t iX, int32_t iY, int32_t iZ);
void audio_QueueTrackGroup(int32_t iTrack, int32_t iGroup);
void audio_QueueTrackPos(int32_t iTrack, int32_t iX, int32_t iY, int32_t iZ);
void audio_QueueTrackGroupPos(int32_t iTrack, int32_t iGroup, int32_t iX, int32_t iY, int32_t iZ);
void audio_PlayPreviousQueueTrack(void);
bool audio_GetPreviousQueueTrackPos(int32_t* iX, int32_t* iY, int32_t* iZ);
void audio_StopTrack(int iTrack);

void audio_SetTrackPan(int iTrack, int iPan);
void audio_SetTrackVol(int _iTrack, int _iVol);
void audio_SetTrackFreq(int iTrack, int iFreq);

void audio_PauseAll(void);
void audio_ResumeAll(void);
void audio_StopAll(void);
void audio_CheckAllUnloaded(void);

int32_t audio_GetTrackID(char szFileName[]);
int32_t audio_GetTrackIDFromHash(uint32_t hash);
int32_t audio_GetAvailableID(void);
int32_t audio_GetMixVol(int32_t iVol);
int32_t audio_GetSampleMixVol(AUDIO_SAMPLE* psSample, int32_t iVol, bool bScale3D);

int32_t audio_Get3DVolume(void);
void audio_Set3DVolume(int32_t iVol);

LPDIRECTSOUND audio_GetDirectSoundObj(void);
