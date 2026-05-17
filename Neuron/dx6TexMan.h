#pragma once

#include "pieTypes.h"

#include <d3d9.h>

struct IDirect3DTexture9;

BOOL dtm_Initialize(void);
BOOL dtm_ReleaseTextures(void);
BOOL dtm_RestoreTextures(void);
BOOL dtm_ReloadAllTextures(void);
BOOL dtm_ReLoadTexture(SDWORD i);
void dtm_SetTexturePage(SDWORD i);
UDWORD dtm_GetTextureWidth(SDWORD index);
UDWORD dtm_GetTextureHeight(SDWORD index);
BOOL dtm_SetNativeTexturePage(SDWORD index, IDirect3DTexture9* pTexture, UDWORD width, UDWORD height);
BOOL dtm_LoadRadarSurface(const BYTE* radarBuffer);
SDWORD dtm_GetRadarTexImageSize(void);

void dx6_SetBilinear(BOOL bBilinearOn);

