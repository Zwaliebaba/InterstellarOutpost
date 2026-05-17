#pragma once

#include "pieTypes.h"

#include <d3d9.h>

struct IDirect3DTexture9;

bool dtm_Initialize(void);
bool dtm_ReleaseTextures(void);
bool dtm_RestoreTextures(void);
bool dtm_ReloadAllTextures(void);
bool dtm_ReLoadTexture(int32_t i);
void dtm_SetTexturePage(int32_t i);
uint32_t dtm_GetTextureWidth(int32_t index);
uint32_t dtm_GetTextureHeight(int32_t index);
bool dtm_SetNativeTexturePage(int32_t index, IDirect3DTexture9* pTexture, uint32_t width, uint32_t height);
bool dtm_LoadRadarSurface(const BYTE* radarBuffer);
int32_t dtm_GetRadarTexImageSize(void);

void dx6_SetBilinear(bool bBilinearOn);

