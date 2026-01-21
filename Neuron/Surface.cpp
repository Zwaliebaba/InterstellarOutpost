/*
 * Surface.cpp
 *
 * DirectX 9 Surface/Texture Management
 * Handles texture creation and loading
 */
#include "pch.h"
#include "FrameInt.h"
#include "Surface.h"
#include "piePalette.h"

#define NUM_8BIT_PAL_ENTRIES	256

/* The number of bits in one colour gun of the windows PALETTEENTRY struct */
#define PALETTEENTRY_BITS 8

/* Create a D3D9 texture */
BOOL surfCreate(IDirect3DTexture9** ppTexture,
                UDWORD width, UDWORD height,
                D3DFORMAT format,
                BOOL bColourKey)
{
  IDirect3DDevice9* pDevice = screenGetDevice();

  if (pDevice == nullptr || ppTexture == nullptr)
  {
    DBERROR(("surfCreate: Invalid device or texture pointer"));
    return FALSE;
  }

  HRESULT hr = D3DXCreateTexture(
    pDevice,
    width,
    height,
    1,                    /* MipLevels */
    0,                    /* Usage */
    format,
    D3DPOOL_MANAGED,      /* Managed pool - handles device lost */
    ppTexture);

  if (FAILED(hr))
  {
    DBERROR(("surfCreate: D3DXCreateTexture failed (0x%x)", hr));
    return FALSE;
  }

  return TRUE;
}

/* Release a texture */
void surfRelease(IDirect3DTexture9* pTexture)
{
  RELEASE(pTexture);
}

/* Load image data into a D3D9 texture */
BOOL surfLoadFrom8Bit(IDirect3DTexture9* pTexture,
                      UDWORD width, UDWORD height,
                      uint8_t* pImageData,
                      PALETTEENTRY* psPalette)
{
  if (pTexture == nullptr || pImageData == nullptr)
    return FALSE;

  D3DLOCKED_RECT lockedRect;
  HRESULT hr = pTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (FAILED(hr))
  {
    DBERROR(("surfLoadFrom8Bit: LockRect failed (0x%x)", hr));
    return FALSE;
  }

  /* Get texture description */
  D3DSURFACE_DESC desc;
  pTexture->GetLevelDesc(0, &desc);

  /* Copy and convert data */
  uint8_t* pSrc = pImageData;
  uint8_t* pDest = static_cast<uint8_t*>(lockedRect.pBits);

  /* Use provided palette or get default */
  PALETTEENTRY* palette = psPalette;
  if (palette == nullptr)
  {
    /* Use engine palette if none provided */
    iColour* winPal = pie_GetGamePal();
    for (UDWORD y = 0; y < height; y++)
    {
      DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
      uint8_t* pSrcRow = pSrc + y * width;

      for (UDWORD x = 0; x < width; x++)
      {
        uint8_t palIndex = pSrcRow[x];
        if (palIndex == 0)
          pDestRow[x] = 0x00000000;  /* Transparent */
        else
          pDestRow[x] = D3DCOLOR_ARGB(255, winPal[palIndex].r, winPal[palIndex].g, winPal[palIndex].b);
      }
    }
  }
  else
  {
    for (UDWORD y = 0; y < height; y++)
    {
      DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
      uint8_t* pSrcRow = pSrc + y * width;

      for (UDWORD x = 0; x < width; x++)
      {
        uint8_t palIndex = pSrcRow[x];
        if (palIndex == 0)
          pDestRow[x] = 0x00000000;  /* Transparent */
        else
          pDestRow[x] = D3DCOLOR_ARGB(255, palette[palIndex].peRed, palette[palIndex].peGreen, palette[palIndex].peBlue);
      }
    }
  }

  pTexture->UnlockRect(0);
  return TRUE;
}

/* Copy the data from one texture to another */
BOOL surfLoadFromSurface(IDirect3DTexture9* pDest, IDirect3DTexture9* pSrc)
{
  if (pDest == nullptr || pSrc == nullptr)
    return FALSE;

  IDirect3DDevice9* pDevice = screenGetDevice();
  if (pDevice == nullptr)
    return FALSE;

  /* Get source surface */
  IDirect3DSurface9* pSrcSurf = nullptr;
  IDirect3DSurface9* pDestSurf = nullptr;

  HRESULT hr = pSrc->GetSurfaceLevel(0, &pSrcSurf);
  if (FAILED(hr))
  {
    DBERROR(("surfLoadFromSurface: GetSurfaceLevel(src) failed (0x%x)", hr));
    return FALSE;
  }

  hr = pDest->GetSurfaceLevel(0, &pDestSurf);
  if (FAILED(hr))
  {
    DBERROR(("surfLoadFromSurface: GetSurfaceLevel(dest) failed (0x%x)", hr));
    pSrcSurf->Release();
    return FALSE;
  }

  /* Copy using D3DXLoadSurfaceFromSurface */
  hr = D3DXLoadSurfaceFromSurface(pDestSurf, nullptr, nullptr, pSrcSurf, nullptr, nullptr, D3DX_DEFAULT, 0);

  pDestSurf->Release();
  pSrcSurf->Release();

  if (FAILED(hr))
  {
    DBERROR(("surfLoadFromSurface: D3DXLoadSurfaceFromSurface failed (0x%x)", hr));
    return FALSE;
  }

  return TRUE;
}

/* Release all surfaces - called at shutdown */
void surfShutDown(void)
{
  /* In DX9 with managed pool, textures are cleaned up automatically */
  /* Individual texture releases happen through surfRelease calls */
  DBPRINTF(("D3D9: surfShutDown complete\n"));
}
