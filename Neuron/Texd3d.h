#pragma once

#include "pieTypes.h"
#include <d3d9.h>

using TEXCOLOURDEPTH = enum TEXCOLOURDEPTH
{
  TCD_4BIT,			// 16 colour palette
  TCD_8BIT,			// 256 colour palette
  TCD_555RGB,			// 16 bit true colour using 5 bits for R,G and B
  TCD_565RGB,			// 16 bit true colour using 6 bits for G, but 5 for R and B
  TCD_24BIT,			// 24 bit true colour
  TCD_32BIT			// 32 bit true colour
};

/* DX9 texture page structure */
using TEXPAGE_D3D = struct TEXPAGE_D3D
{
  IDirect3DTexture9* psTexture;    /* D3D9 Texture         */
  IDirect3DSurface9* psSurface;    /* D3D9 Surface         */
  void* psPalette;                 /* Legacy - not used    */
  void* psMaterial;                /* Legacy - not used    */
  UWORD iWidth;
  UWORD iHeight;
  SWORD widthShift;
  SWORD heightShift;
  BOOL bInVideo;
  BOOL bColourKeyed;
};

extern TEXPAGE_D3D* psRadarTexpage;
