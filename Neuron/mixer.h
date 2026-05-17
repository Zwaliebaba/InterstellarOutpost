#pragma once

#include "LegacyAudio.h"

bool mixer_Open(void);
void mixer_Close(void);
int32_t mixer_GetCDVolume(void);
void mixer_SetCDVolume(int32_t iVol);
int32_t mixer_GetWavVolume(void);
void mixer_SetWavVolume(int32_t iVol);
void mixer_SaveWinVols();
void mixer_RestoreWinVols();
void mixer_SaveIngameVols();
void mixer_RestoreIngameVols();
