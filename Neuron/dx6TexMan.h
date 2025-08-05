#pragma once

#include "pieTypes.h"

BOOL dtm_Initialize(void);
BOOL dtm_ReleaseTextures(void);
BOOL dtm_RestoreTextures(void);
BOOL dtm_ReloadAllTextures(void);
BOOL dtm_ReLoadTexture(SDWORD i);
void dtm_SetTexturePage(SDWORD i);
BOOL dtm_LoadTexSurface(iTexture* psIvisTex, SDWORD index);
BOOL dtm_LoadRadarSurface(BYTE* radarBuffer);
SDWORD dtm_GetRadarTexImageSize(void);

void dx6_SetBilinear(BOOL bBilinearOn);
