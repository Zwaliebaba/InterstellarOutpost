#pragma once

#include "ivisdef.h"

struct IDirect3DTexture9;

// Source-kind tag for IMGPAGE resources.
// DDS pages carry a native D3D9 texture; PCX pages carry a legacy iSprite.
enum IMGPAGE_SOURCE : uint8_t
{
  IMGPAGE_SOURCE_PCX = 0,
  IMGPAGE_SOURCE_DDS = 1,
};

struct IMGPAGE_DATA
{
  IMGPAGE_SOURCE     source  = IMGPAGE_SOURCE_PCX;
  iSprite*           pSprite = nullptr; // valid when source == IMGPAGE_SOURCE_PCX
  IDirect3DTexture9* pTexture = nullptr; // valid when source == IMGPAGE_SOURCE_DDS
  UDWORD             width   = 0;
  UDWORD             height  = 0;
};
