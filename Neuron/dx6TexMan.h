#pragma once

#include "pieTypes.h"

extern BOOL dtm_Initialize(void);
extern BOOL dtm_ReleaseTextures(void);
extern BOOL dtm_RestoreTextures(void);
extern BOOL dtm_ReloadAllTextures(void);
extern BOOL dtm_ReLoadTexture(SDWORD i);
extern void dtm_SetTexturePage(SDWORD i);
extern BOOL dtm_LoadTexSurface(iTexture* psIvisTex, SDWORD index);
extern BOOL dtm_LoadRadarSurface(const BYTE* radarBuffer);
extern SDWORD dtm_GetRadarTexImageSize(void);

extern void dx6_SetBilinear(BOOL bBilinearOn);
