#pragma once

#include <dsound.h>
#include "track.h"

#pragma comment(lib, "dsound.lib")

bool audio_Init(HWND hWnd, bool bEnabled, AUDIO_CALLBACK pStopTrackCallback);
bool audio_Update();
bool audio_Shutdown();
bool audio_Disabled(void);

void* audio_LoadTrackFromBuffer(uint8_t* pBuffer, UDWORD udwSize);
bool audio_SetTrackVals(char szFileName[], bool bLoop, int* piID, int iVol, int iPriority, int iAudibleRadius, int VagID);
bool audio_SetTrackValsHashName(UDWORD hash, bool bLoop, int iTrack, int iVol, int iPriority, int iAudibleRadius, int VagID);
void audio_ReleaseTrack(const TRACK* psTrack);

bool audio_PlayStaticTrack(SDWORD iX, SDWORD iY, int iTrack);
bool audio_PlayObjStaticTrack(void* psObj, int iTrack);
bool audio_PlayObjStaticTrackCallback(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback);
bool audio_PlayObjDynamicTrack(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback);
bool audio_PlayClusterDynamicTrack(void* psClusterObj, int iTrack, AUDIO_CALLBACK pUserCallback);
void audio_StopObjTrack(void* psObj, int iTrack);
void audio_PlayTrack(int iTrack);
void audio_PlayCallbackTrack(int iTrack, AUDIO_CALLBACK pUserCallback);
bool audio_PlayStream(const char szFileName[], SDWORD iVol, AUDIO_CALLBACK pUserCallback);
void audio_QueueTrack(SDWORD iTrack);
void audio_QueueTrackMinDelay(SDWORD iTrack, UDWORD iMinDelay);
void audio_QueueTrackMinDelayPos(SDWORD iTrack, UDWORD iMinDelay, SDWORD iX, SDWORD iY, SDWORD iZ);
void audio_QueueTrackGroup(SDWORD iTrack, SDWORD iGroup);
void audio_QueueTrackPos(SDWORD iTrack, SDWORD iX, SDWORD iY, SDWORD iZ);
void audio_QueueTrackGroupPos(SDWORD iTrack, SDWORD iGroup, SDWORD iX, SDWORD iY, SDWORD iZ);
void audio_PlayPreviousQueueTrack(void);
bool audio_GetPreviousQueueTrackPos(SDWORD* iX, SDWORD* iY, SDWORD* iZ);
void audio_StopTrack(int iTrack);

void audio_SetTrackPan(int iTrack, int iPan);
void audio_SetTrackVol(int _iTrack, int _iVol);
void audio_SetTrackFreq(int iTrack, int iFreq);

void audio_PauseAll(void);
void audio_ResumeAll(void);
void audio_StopAll(void);
void audio_CheckAllUnloaded(void);

SDWORD audio_GetTrackID(char szFileName[]);
SDWORD audio_GetTrackIDFromHash(UDWORD hash);
SDWORD audio_GetAvailableID(void);
SDWORD audio_GetMixVol(SDWORD iVol);
SDWORD audio_GetSampleMixVol(AUDIO_SAMPLE* psSample, SDWORD iVol, bool bScale3D);

SDWORD audio_Get3DVolume(void);
void audio_Set3DVolume(SDWORD iVol);

LPDIRECTSOUND audio_GetDirectSoundObj(void);
