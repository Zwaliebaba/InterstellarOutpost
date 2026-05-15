#pragma once

#include "pieTypes.h"
#include <d3d9.h>

/* DX9 texture page structure */
using TEXPAGE_D3D = struct TEXPAGE_D3D
{
  IDirect3DTexture9* psTexture;    /* D3D9 Texture         */
  IDirect3DSurface9* psSurface;    /* D3D9 Surface         */
  UWORD iWidth;
  UWORD iHeight;
  SWORD widthShift;
  SWORD heightShift;
  BOOL bInVideo;
  BOOL bColourKeyed;
};

extern TEXPAGE_D3D* psRadarTexpage;
