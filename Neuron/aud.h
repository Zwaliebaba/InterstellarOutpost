#pragma once

#include "LegacyAudio.h"

void audio_GetObjectPos(void* psObj, int32_t* piX, int32_t* piY, int32_t* piZ);
void audio_GetStaticPos(int32_t iWorldX, int32_t iWorldY, int32_t* piX, int32_t* piY, int32_t* piZ);
bool audio_ObjectDead(void* psObj);

bool audio_GetNewClusterObject(void** psClusterObj, int32_t iClusterID);
bool audio_ClusterEmpty(void* psGroup);
int32_t audio_GetClusterIDFromObj(void* psClusterObj);
void audio_Get2DPlayerPos(int32_t* piX, int32_t* piY, int32_t* piZ);
void audio_Get3DPlayerPos(int32_t* piX, int32_t* piY, int32_t* piZ);
void audio_Get2DPlayerRotAboutVerticalAxis(int32_t* piA);
void audio_Get3DPlayerRotAboutVerticalAxis(int32_t* piA);
bool audio_Display3D(void);
uint16_t audio_GetScreenWidth(void);
bool audio_GetIDFromStr(char* pWavStr, int32_t* piID);
