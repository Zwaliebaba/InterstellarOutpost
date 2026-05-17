#pragma once

#include "pieTypes.h"

#include <d3d9.h>

struct IDirect3DTexture9;

bool dtm_Initialize(void);
bool dtm_ReleaseTextures(void);
bool dtm_RestoreTextures(void);
bool dtm_ReloadAllTextures(void);
bool dtm_ReLoadTexture(SDWORD i);
void dtm_SetTexturePage(SDWORD i);
UDWORD dtm_GetTextureWidth(SDWORD index);
UDWORD dtm_GetTextureHeight(SDWORD index);
bool dtm_SetNativeTexturePage(SDWORD index, IDirect3DTexture9* pTexture, UDWORD width, UDWORD height);
bool dtm_LoadRadarSurface(const BYTE* radarBuffer);
SDWORD dtm_GetRadarTexImageSize(void);

void dx6_SetBilinear(bool bBilinearOn);

