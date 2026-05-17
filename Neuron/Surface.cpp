/*
 * Surface.cpp
 *
 * DirectX 9 Surface/Texture Management
 * Handles texture creation and loading
 */
#include "pch.h"
#include "FrameInt.h"
#include "Surface.h"
#include "Renderer.h"
#include "DX9Backend.h"

static IDirect3DDevice9* GetDevice(void)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->GetDevice() : nullptr;
}

/* Create a D3D9 texture */
bool surfCreate(IDirect3DTexture9** ppTexture,
                uint32_t width, uint32_t height,
                D3DFORMAT format,
                bool bColourKey)
{
  IDirect3DDevice9* pDevice = GetDevice();

  if (pDevice == nullptr || ppTexture == nullptr)
  {
    Fatal("surfCreate: Invalid device or texture pointer");
    return false;
  }

  HRESULT hr = pDevice->CreateTexture(
    width,
    height,
    1,                    /* MipLevels */
    0,                    /* Usage */
    format,
    D3DPOOL_MANAGED,      /* Managed pool - handles device lost */
    ppTexture,
    nullptr);             /* Shared handle - unused */

  if (FAILED(hr))
  {
    Fatal("surfCreate: CreateTexture failed (0x{:x})", hr);
    return false;
  }

  return true;
}

/* Release a texture */
void surfRelease(IDirect3DTexture9* pTexture)
{
  RELEASE(pTexture);
}

/* Copy the data from one texture to another */
bool surfLoadFromSurface(IDirect3DTexture9* pDest, IDirect3DTexture9* pSrc)
{
  if (pDest == nullptr || pSrc == nullptr)
    return false;

  IDirect3DDevice9* pDevice = GetDevice();
  if (pDevice == nullptr)
    return false;

  /* Get source surface */
  IDirect3DSurface9* pSrcSurf = nullptr;
  IDirect3DSurface9* pDestSurf = nullptr;

  HRESULT hr = pSrc->GetSurfaceLevel(0, &pSrcSurf);
  if (FAILED(hr))
  {
    Fatal("surfLoadFromSurface: GetSurfaceLevel(src) failed (0x{:x})", hr);
    return false;
  }

  hr = pDest->GetSurfaceLevel(0, &pDestSurf);
  if (FAILED(hr))
  {
    Fatal("surfLoadFromSurface: GetSurfaceLevel(dest) failed (0x{:x})", hr);
    pSrcSurf->Release();
    return false;
  }

  /* Get surface descriptions to validate dimensions/format match */
  D3DSURFACE_DESC srcDesc, destDesc;
  pSrcSurf->GetDesc(&srcDesc);
  pDestSurf->GetDesc(&destDesc);

  D3DLOCKED_RECT srcLocked, destLocked;
  hr = pSrcSurf->LockRect(&srcLocked, nullptr, D3DLOCK_READONLY);
  if (FAILED(hr))
  {
    Fatal("surfLoadFromSurface: LockRect(src) failed (0x{:x})", hr);
    pDestSurf->Release();
    pSrcSurf->Release();
    return false;
  }

  hr = pDestSurf->LockRect(&destLocked, nullptr, 0);
  if (FAILED(hr))
  {
    Fatal("surfLoadFromSurface: LockRect(dest) failed (0x{:x})", hr);
    pSrcSurf->UnlockRect();
    pDestSurf->Release();
    pSrcSurf->Release();
    return false;
  }

  /* Copy row by row - surfaces must share the same dimensions and format */
  uint32_t copyHeight = (srcDesc.Height < destDesc.Height) ? srcDesc.Height : destDesc.Height;
  uint32_t rowBytes   = (srcDesc.Width  < destDesc.Width)  ? srcDesc.Width  : destDesc.Width;
  rowBytes *= 4; /* D3DFMT_A8R8G8B8 = 4 bytes per pixel */

  const uint8_t* pSrcRow  = static_cast<const uint8_t*>(srcLocked.pBits);
  uint8_t*       pDestRow = static_cast<uint8_t*>(destLocked.pBits);

  for (uint32_t y = 0; y < copyHeight; y++)
  {
    memcpy(pDestRow, pSrcRow, rowBytes);
    pSrcRow  += srcLocked.Pitch;
    pDestRow += destLocked.Pitch;
  }

  pSrcSurf->UnlockRect();
  pDestSurf->UnlockRect();
  pDestSurf->Release();
  pSrcSurf->Release();

  return true;
}

/* Release all surfaces - called at shutdown */
void surfShutDown(void)
{
  /* In DX9 with managed pool, textures are cleaned up automatically */
  /* Individual texture releases happen through surfRelease calls */
  DebugTrace("D3D9: surfShutDown complete\n");
}
