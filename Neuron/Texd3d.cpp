/*
 * Texd3d.cpp
 *
 * DirectX 9 Texture Helper Functions
 * Handles texture creation and loading for DX9
 */
#include "pch.h"
#include "texd3d.h"
#include "piePalette.h"
#include "Renderer.h"
#include "DX9Backend.h"

/* Radar texture page - global */
TEXPAGE_D3D* psRadarTexpage = nullptr;

static IDirect3DDevice9* GetDevice(void)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->GetDevice() : nullptr;
}

/*
 * NearestPowerOf2withShift
 *
 * Calculate nearest power of 2 and the shift value
 */
UWORD NearestPowerOf2withShift(UDWORD i, SWORD* shift)
{
  SWORD lShift = 0;

  while (i > static_cast<UDWORD>(1 << lShift))
    lShift++;
  *shift = lShift;
  ASSERT_TEXT((lShift < 11), "NearestPowerOf2: value %i out of bounds\n", i);
  return (1 << lShift);
}

/*
 * D3D9CreateTexture
 *
 * Create a DX9 texture from parameters
 */
static BOOL D3D9CreateTexture(TEXPAGE_D3D* psTexPage, UDWORD width, UDWORD height, D3DFORMAT format)
{
  IDirect3DDevice9* pDevice = GetDevice();
  if (pDevice == nullptr || psTexPage == nullptr)
    return FALSE;

  HRESULT hr = pDevice->CreateTexture(
    width,
    height,
    1,                    /* MipLevels */
    0,                    /* Usage */
    format,
    D3DPOOL_MANAGED,
    &psTexPage->psTexture,
    nullptr);             /* Shared handle - unused */

  if (FAILED(hr))
  {
    Fatal("D3D9CreateTexture: Failed (0x{:x})", hr);
    return FALSE;
  }

  psTexPage->iWidth = static_cast<UWORD>(width);
  psTexPage->iHeight = static_cast<UWORD>(height);
  psTexPage->bInVideo = TRUE;

  return TRUE;
}

/*
 * D3D9LoadTextureFromPalettized
 *
 * Load 8-bit palettized data into a DX9 texture
 */
static BOOL D3D9LoadTextureFromPalettized(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height,
                                          uint8_t* pImageData, iColour* pPalette, BOOL bColourKeyed)
{
  if (pTexture == nullptr || pImageData == nullptr || pPalette == nullptr)
    return FALSE;

  D3DLOCKED_RECT lockedRect;
  HRESULT hr = pTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (FAILED(hr))
  {
    Fatal("D3D9LoadTextureFromPalettized: LockRect failed (0x{:x})", hr);
    return FALSE;
  }

  /* Get texture description */
  D3DSURFACE_DESC desc;
  pTexture->GetLevelDesc(0, &desc);

  /* Copy and convert data */
  for (UDWORD y = 0; y < height && y < desc.Height; y++)
  {
    DWORD* pDestRow = reinterpret_cast<DWORD*>(static_cast<uint8_t*>(lockedRect.pBits) + y * lockedRect.Pitch);
    uint8_t* pSrcRow = pImageData + y * width;

    for (UDWORD x = 0; x < width && x < desc.Width; x++)
    {
      uint8_t palIndex = pSrcRow[x];

      if (bColourKeyed && palIndex == 0)
      {
        /* Transparent */
        pDestRow[x] = 0x00000000;
      }
      else
      {
        pDestRow[x] = D3DCOLOR_ARGB(255, pPalette[palIndex].r, pPalette[palIndex].g, pPalette[palIndex].b);
      }
    }
  }

  pTexture->UnlockRect(0);
  return TRUE;
}

/*
 * D3DTexCreateFromIvisTex (DX9 version)
 *
 * Creates a TEXPAGE_D3D from an ivis texture
 * Note: Many parameters are kept for API compatibility but not all are used in DX9
 */
BOOL D3DTexCreateFromIvisTex(TEXPAGE_D3D* psTexPage, iTexture* psIvisTex, iColour* psIvisPal)
{
  if (psTexPage == nullptr || psIvisTex == nullptr)
    return FALSE;

  /* Calculate power of 2 dimensions */
  psTexPage->iWidth = NearestPowerOf2withShift(psIvisTex->width, &psTexPage->widthShift);
  psTexPage->iHeight = NearestPowerOf2withShift(psIvisTex->height, &psTexPage->heightShift);

  /* Create the texture */
  if (!D3D9CreateTexture(psTexPage, psTexPage->iWidth, psTexPage->iHeight, D3DFMT_A8R8G8B8))
    return FALSE;

  /* Get palette - use provided or default */
  iColour* pPalette = psIvisPal;
  if (pPalette == nullptr)
    pPalette = pie_GetGamePal();

  /* Load the texture data */
  if (!D3D9LoadTextureFromPalettized(psTexPage->psTexture, psIvisTex->width, psIvisTex->height,
                                     psIvisTex->bmp, pPalette, psTexPage->bColourKeyed))
  {
    if (psTexPage->psTexture != nullptr)
    {
      psTexPage->psTexture->Release();
      psTexPage->psTexture = nullptr;
    }
    return FALSE;
  }

  return TRUE;
}

/*
 * D3DTexRelease
 *
 * Release a TEXPAGE_D3D
 */
void D3DTexRelease(TEXPAGE_D3D* psTexPage)
{
  if (psTexPage != nullptr)
  {
    if (psTexPage->psTexture != nullptr)
    {
      psTexPage->psTexture->Release();
      psTexPage->psTexture = nullptr;
    }
    if (psTexPage->psSurface != nullptr)
    {
      psTexPage->psSurface->Release();
      psTexPage->psSurface = nullptr;
    }
    psTexPage->psPalette = nullptr;
    psTexPage->psMaterial = nullptr;
  }
}

/*
 * D3DTexSetTexture
 *
 * Set the texture for rendering
 */
void D3DTexSetTexture(TEXPAGE_D3D* psTexPage)
{
  IDirect3DDevice9* pDevice = GetDevice();
  if (pDevice == nullptr)
    return;

  if (psTexPage != nullptr && psTexPage->psTexture != nullptr)
    pDevice->SetTexture(0, psTexPage->psTexture);
  else
    pDevice->SetTexture(0, nullptr);
}
