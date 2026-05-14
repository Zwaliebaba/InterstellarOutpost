#pragma once

#include "pieTypes.h"

#include <d3d9.h>

struct IDirect3DTexture9;

extern BOOL dtm_Initialize(void);
extern BOOL dtm_ReleaseTextures(void);
extern BOOL dtm_RestoreTextures(void);
extern BOOL dtm_ReloadAllTextures(void);
extern BOOL dtm_ReLoadTexture(SDWORD i);
extern void dtm_SetTexturePage(SDWORD i);
extern UDWORD dtm_GetTextureWidth(SDWORD index);
extern UDWORD dtm_GetTextureHeight(SDWORD index);
extern BOOL dtm_LoadTexSurface(iTexture* psIvisTex, SDWORD index);
extern BOOL dtm_SetNativeTexturePage(SDWORD index, IDirect3DTexture9* pTexture, UDWORD width, UDWORD height);
extern BOOL dtm_LoadRadarSurface(const BYTE* radarBuffer);
extern SDWORD dtm_GetRadarTexImageSize(void);

extern void dx6_SetBilinear(BOOL bBilinearOn);

