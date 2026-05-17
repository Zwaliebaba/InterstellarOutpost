#pragma once

#include "LegacyAudio.h"

void audio_GetObjectPos(void* psObj, SDWORD* piX, SDWORD* piY, SDWORD* piZ);
void audio_GetStaticPos(SDWORD iWorldX, SDWORD iWorldY, SDWORD* piX, SDWORD* piY, SDWORD* piZ);
bool audio_ObjectDead(void* psObj);

bool audio_GetNewClusterObject(void** psClusterObj, SDWORD iClusterID);
bool audio_ClusterEmpty(void* psGroup);
SDWORD audio_GetClusterIDFromObj(void* psClusterObj);
void audio_Get2DPlayerPos(SDWORD* piX, SDWORD* piY, SDWORD* piZ);
void audio_Get3DPlayerPos(SDWORD* piX, SDWORD* piY, SDWORD* piZ);
void audio_Get2DPlayerRotAboutVerticalAxis(SDWORD* piA);
void audio_Get3DPlayerRotAboutVerticalAxis(SDWORD* piA);
bool audio_Display3D(void);
UWORD audio_GetScreenWidth(void);
bool audio_GetIDFromStr(char* pWavStr, SDWORD* piID);
