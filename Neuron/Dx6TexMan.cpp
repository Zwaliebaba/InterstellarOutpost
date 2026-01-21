/*
 * Dx6TexMan.cpp
 *
 * DirectX 9 Texture Manager Implementation
 * Handles texture creation, loading, and management
 */
#include "pch.h"
#include "d3drender.h"
#include "dx6TexMan.h"
#include "piePalette.h"
#include "pieState.h"
#include "tex.h"
#include "Screen.h"

#define MAX_TEX_PAGES 32
#define BIG_TEXTURE_SIZE 256
#define SMALL_TEXTURE_SIZE 128

/* DX9 Texture container */
struct TEXTURECONTAINER_D3D9
{
  IDirect3DTexture9* pTexture;
  UDWORD width;
  UDWORD height;
};

/*
 *	Local Variables
 */

static TEXTURECONTAINER_D3D9 aTextures[MAX_TEX_PAGES];
static IDirect3DTexture9* pRadarTexture = nullptr;
static SDWORD radarTexSize = BIG_TEXTURE_SIZE;

/*
 *	Local ProtoTypes
 */

static BOOL dtm_CreateTexture(IDirect3DTexture9** ppTexture, SDWORD width, SDWORD height, D3DFORMAT format);
static BOOL dtm_LoadTextureData(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, uint8_t* pImageData);
static void SetTextureStageStates(void);

/*
 *	Source
 */

/*
 *	BOOL dtm_Initialize(void)
 *
 *	Called after D3D9 device is initialized.
 *	Allocates texture pages.
 */
BOOL dtm_Initialize(void)
{
  IDirect3DDevice9* pDevice = d3d_GetDevice();
  if (pDevice == nullptr)
  {
    DBERROR(("dtm_Initialize: D3D9 device not available"));
    return FALSE;
  }

  /* Clear texture pointers */
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
  {
    aTextures[i].pTexture = nullptr;
    aTextures[i].width = BIG_TEXTURE_SIZE;
    aTextures[i].height = BIG_TEXTURE_SIZE;
  }

  /* Create texture pages */
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
  {
    if (!dtm_CreateTexture(&aTextures[i].pTexture, BIG_TEXTURE_SIZE, BIG_TEXTURE_SIZE, D3DFMT_A8R8G8B8))
    {
      DBERROR(("dtm_Initialize: Failed to create texture page %d", i));
      /* Continue - we may be able to work with fewer textures */
    }
  }

  /* Create radar texture */
  radarTexSize = BIG_TEXTURE_SIZE;
  if (!dtm_CreateTexture(&pRadarTexture, radarTexSize, radarTexSize, D3DFMT_A8R8G8B8))
  {
    DBPRINTF(("dtm_Initialize: Failed to create radar texture\n"));
  }

  SetTextureStageStates();

  DBPRINTF(("D3D9: dtm_Initialize complete - %d texture pages\n", MAX_TEX_PAGES));
  return TRUE;
}

BOOL dtm_ReleaseTextures(void)
{
  /* Release all texture pages */
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
  {
    RELEASE(aTextures[i].pTexture);
  }

  /* Release radar texture */
  RELEASE(pRadarTexture);

  DBPRINTF(("D3D9: dtm_ReleaseTextures complete\n"));
  return TRUE;
}

BOOL dtm_ReLoadTexture(SDWORD i)
{
  if (i < 0 || i >= MAX_TEX_PAGES)
    return FALSE;

  /* Check if texture data exists */
  if (_TEX_PAGE[i].tex.bmp == nullptr)
    return FALSE;

  return dtm_LoadTexSurface(&_TEX_PAGE[i].tex, i);
}

BOOL dtm_ReloadAllTextures(void)
{
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
  {
    if (_TEX_PAGE[i].tex.bmp != nullptr)
      dtm_LoadTexSurface(&_TEX_PAGE[i].tex, i);
  }
  return TRUE;
}

BOOL dtm_RestoreTextures(void)
{
  /* In DX9, textures in D3DPOOL_MANAGED don't need to be restored */
  /* If using D3DPOOL_DEFAULT, would need to recreate and reload */
  return dtm_ReloadAllTextures();
}

/*
 * dtm_CreateTexture
 *
 * Create a DX9 texture
 */
BOOL dtm_CreateTexture(IDirect3DTexture9** ppTexture, SDWORD width, SDWORD height, D3DFORMAT format)
{
  IDirect3DDevice9* pDevice = d3d_GetDevice();
  if (pDevice == nullptr || ppTexture == nullptr)
    return FALSE;

  HRESULT hr = D3DXCreateTexture(
    pDevice,
    width,
    height,
    1,                    /* MipLevels - 1 for no mipmaps */
    0,                    /* Usage */
    format,
    D3DPOOL_MANAGED,      /* Managed pool - auto restore on device lost */
    ppTexture);

  if (FAILED(hr))
  {
    DBERROR(("dtm_CreateTexture: D3DXCreateTexture failed (0x%x)", hr));
    return FALSE;
  }

  return TRUE;
}

/*
 * dtm_LoadTextureData
 *
 * Load pixel data into a DX9 texture
 */
BOOL dtm_LoadTextureData(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, uint8_t* pImageData)
{
  if (pTexture == nullptr || pImageData == nullptr)
    return FALSE;

  D3DLOCKED_RECT lockedRect;
  HRESULT hr = pTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (FAILED(hr))
  {
    DBERROR(("dtm_LoadTextureData: LockRect failed (0x%x)", hr));
    return FALSE;
  }

  /* Get texture description */
  D3DSURFACE_DESC desc;
  pTexture->GetLevelDesc(0, &desc);

  /* Copy data - assuming source is 8-bit indexed, convert to ARGB */
  uint8_t* pSrc = pImageData;
  uint8_t* pDest = static_cast<uint8_t*>(lockedRect.pBits);

  /* Get palette for conversion */
  iColour* palette = pie_GetGamePal();

  for (UDWORD y = 0; y < height; y++)
  {
    DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
    uint8_t* pSrcRow = pSrc + y * width;

    for (UDWORD x = 0; x < width; x++)
    {
      uint8_t palIndex = pSrcRow[x];

      /* Convert palette index to ARGB */
      if (palIndex == 0)
      {
        /* Index 0 is transparent */
        pDestRow[x] = 0x00000000;
      }
      else
      {
        pDestRow[x] = D3DCOLOR_ARGB(
          255,
          palette[palIndex].r,
          palette[palIndex].g,
          palette[palIndex].b);
      }
    }
  }

  pTexture->UnlockRect(0);
  return TRUE;
}

void dtm_SetTexturePage(SDWORD i)
{
  IDirect3DDevice9* pDevice = d3d_GetDevice();
  if (pDevice == nullptr)
    return;

  if (i < 0 || i >= MAX_TEX_PAGES)
  {
    /* Disable texturing */
    pDevice->SetTexture(0, nullptr);
    return;
  }

  if (aTextures[i].pTexture != nullptr)
  {
    pDevice->SetTexture(0, aTextures[i].pTexture);
  }
  else
  {
    pDevice->SetTexture(0, nullptr);
  }
}

BOOL dtm_LoadTexSurface(iTexture* psIvisTex, SDWORD index)
{
  if (psIvisTex == nullptr || index < 0 || index >= MAX_TEX_PAGES)
    return FALSE;

  if (psIvisTex->bmp == nullptr)
    return FALSE;

  IDirect3DTexture9* pTexture = aTextures[index].pTexture;
  if (pTexture == nullptr)
  {
    /* Create texture if it doesn't exist */
    if (!dtm_CreateTexture(&aTextures[index].pTexture, psIvisTex->width, psIvisTex->height, D3DFMT_A8R8G8B8))
      return FALSE;
    pTexture = aTextures[index].pTexture;
    aTextures[index].width = psIvisTex->width;
    aTextures[index].height = psIvisTex->height;
  }

  return dtm_LoadTextureData(pTexture, psIvisTex->width, psIvisTex->height, psIvisTex->bmp);
}

BOOL dtm_LoadRadarSurface(BYTE* radarBuffer)
{
  if (radarBuffer == nullptr || pRadarTexture == nullptr)
    return FALSE;

  return dtm_LoadTextureData(pRadarTexture, radarTexSize, radarTexSize, radarBuffer);
}

SDWORD dtm_GetRadarTexImageSize(void)
{
  return radarTexSize;
}

void dx6_SetBilinear(BOOL bBilinearOn)
{
  IDirect3DDevice9* pDevice = d3d_GetDevice();
  if (pDevice == nullptr)
    return;

  D3DTEXTUREFILTERTYPE filter = bBilinearOn ? D3DTEXF_LINEAR : D3DTEXF_POINT;

  pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
  pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
}

void SetTextureStageStates(void)
{
  IDirect3DDevice9* pDevice = d3d_GetDevice();
  if (pDevice == nullptr)
    return;

  /* Set texture stage states */
  pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);

  pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
  pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
  pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

  /* Disable second texture stage */
  pDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

  /* Set sampler states - use WRAP for terrain textures */
  pDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
  pDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
  pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
  pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
  pDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
}
