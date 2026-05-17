#pragma once

#include <dsound.h>
#include "track.h"

#pragma comment(lib, "dsound.lib")

BOOL audio_Init(HWND hWnd, BOOL bEnabled, AUDIO_CALLBACK pStopTrackCallback);
BOOL audio_Update();
BOOL audio_Shutdown();
BOOL audio_Disabled(void);

void* audio_LoadTrackFromBuffer(uint8_t* pBuffer, UDWORD udwSize);
BOOL audio_SetTrackVals(char szFileName[], BOOL bLoop, int* piID, int iVol, int iPriority, int iAudibleRadius, int VagID);
BOOL audio_SetTrackValsHashName(UDWORD hash, BOOL bLoop, int iTrack, int iVol, int iPriority, int iAudibleRadius, int VagID);
void audio_ReleaseTrack(const TRACK* psTrack);

BOOL audio_PlayStaticTrack(SDWORD iX, SDWORD iY, int iTrack);
BOOL audio_PlayObjStaticTrack(void* psObj, int iTrack);
BOOL audio_PlayObjStaticTrackCallback(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback);
BOOL audio_PlayObjDynamicTrack(void* psObj, int iTrack, AUDIO_CALLBACK pUserCallback);
BOOL audio_PlayClusterDynamicTrack(void* psClusterObj, int iTrack, AUDIO_CALLBACK pUserCallback);
void audio_StopObjTrack(void* psObj, int iTrack);
void audio_PlayTrack(int iTrack);
void audio_PlayCallbackTrack(int iTrack, AUDIO_CALLBACK pUserCallback);
BOOL audio_PlayStream(const char szFileName[], SDWORD iVol, AUDIO_CALLBACK pUserCallback);
void audio_QueueTrack(SDWORD iTrack);
void audio_QueueTrackMinDelay(SDWORD iTrack, UDWORD iMinDelay);
void audio_QueueTrackMinDelayPos(SDWORD iTrack, UDWORD iMinDelay, SDWORD iX, SDWORD iY, SDWORD iZ);
void audio_QueueTrackGroup(SDWORD iTrack, SDWORD iGroup);
void audio_QueueTrackPos(SDWORD iTrack, SDWORD iX, SDWORD iY, SDWORD iZ);
void audio_QueueTrackGroupPos(SDWORD iTrack, SDWORD iGroup, SDWORD iX, SDWORD iY, SDWORD iZ);
void audio_PlayPreviousQueueTrack(void);
BOOL audio_GetPreviousQueueTrackPos(SDWORD* iX, SDWORD* iY, SDWORD* iZ);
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
SDWORD audio_GetSampleMixVol(AUDIO_SAMPLE* psSample, SDWORD iVol, BOOL bScale3D);

SDWORD audio_Get3DVolume(void);
void audio_Set3DVolume(SDWORD iVol);

LPDIRECTSOUND audio_GetDirectSoundObj(void);
