#pragma once

#include "ivisdef.h"

struct IDirect3DTexture9;

// DDS-only image page resource. The engine no longer supports PCX image pages.
struct IMGPAGE_DATA
{
  IDirect3DTexture9* pTexture = nullptr;
  uint32_t             width    = 0;
  uint32_t             height   = 0;
  int                  dx12TextureIndex = -1; // DX12 mode: DX12DrawLayer texture index
};
