#include "pch.h"
#include "d3drender.h"
#include "dx6TexMan.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "tex.h"
#include "Screen.h"

#define MAX_TEX_PAGES iV_TEX_MAX   // Must match tex.h's iV_TEX_MAX (48)
#define BIG_TEXTURE_SIZE 256
#define SMALL_TEXTURE_SIZE 128
#define MAX_TEXTURE_DIMENSION 4096

/* DX9 Texture container */
struct TEXTURECONTAINER_D3D9
{
  IDirect3DTexture9* pTexture;
  uint32_t width;
  uint32_t height;
};

static TEXTURECONTAINER_D3D9 aTextures[MAX_TEX_PAGES];
static IDirect3DTexture9* pRadarTexture = nullptr;
static int32_t radarTexSize = BIG_TEXTURE_SIZE;

/*
 * Helper to get D3D device from Renderer
 */
static IDirect3DDevice9* GetD3DDevice()
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->GetDevice() : nullptr;
}

/*
 *	Local ProtoTypes
 */

static bool dtm_CreateTexture(IDirect3DTexture9** ppTexture, int32_t width, int32_t height, D3DFORMAT format);
static void SetTextureStageStates(void);
static bool ValidateTextureParams(int32_t index, uint32_t width, uint32_t height);

bool dtm_SetNativeTexturePage(int32_t index, IDirect3DTexture9* pTexture, uint32_t width, uint32_t height)
{
  if (pTexture == nullptr || !ValidateTextureParams(index, width, height))
    return false;

  if (aTextures[index].pTexture == pTexture)
  {
    aTextures[index].width = width;
    aTextures[index].height = height;
    return true;
  }

  RELEASE(aTextures[index].pTexture);
  aTextures[index].pTexture = pTexture;
  aTextures[index].pTexture->AddRef();
  aTextures[index].width = width;
  aTextures[index].height = height;

  DebugTrace("dtm_SetNativeTexturePage: Adopted native texture page {} ({}x{})\n", index, width, height);
  return true;
}

/*
 *	Source
 */

/*
 * ValidateTextureParams
 *
 * Validate texture index and dimensions
 */
static bool ValidateTextureParams(int32_t index, uint32_t width, uint32_t height)
{
  if (index < 0 || index >= MAX_TEX_PAGES)
    return false;
  if (width == 0 || height == 0)
    return false;
  if (width > MAX_TEXTURE_DIMENSION || height > MAX_TEXTURE_DIMENSION)
    return false;
  return true;
}

/*
 *	BOOL dtm_Initialize(void)
 *
 *	Called after D3D9 device is initialized.
 *	Initializes texture array (textures created on demand).
 */
bool dtm_Initialize(void)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
  if (pDevice == nullptr)
  {
    Fatal("dtm_Initialize: D3D9 device not available");
    return false;
  }

  /* Clear texture pointers - textures will be created on demand */
  for (int32_t i = 0; i < MAX_TEX_PAGES; i++)
  {
    aTextures[i].pTexture = nullptr;
    aTextures[i].width = 0;
    aTextures[i].height = 0;
  }

  /* Create radar texture */
  radarTexSize = BIG_TEXTURE_SIZE;
  if (!dtm_CreateTexture(&pRadarTexture, radarTexSize, radarTexSize, D3DFMT_A8R8G8B8))
  {
    DebugTrace("dtm_Initialize: Failed to create radar texture\n");
  }

  SetTextureStageStates();

  DebugTrace("D3D9: dtm_Initialize complete - {} texture pages available\n", MAX_TEX_PAGES);
  return true;
}

bool dtm_ReleaseTextures(void)
{
  /* Release all texture pages */
  for (int32_t i = 0; i < MAX_TEX_PAGES; i++)
  {
    RELEASE(aTextures[i].pTexture);
    aTextures[i].width = 0;
    aTextures[i].height = 0;
  }

  /* Release radar texture */
  RELEASE(pRadarTexture);

  DebugTrace("D3D9: dtm_ReleaseTextures complete\n");
  return true;
}

bool dtm_ReLoadTexture(int32_t i)
{
  if (i < 0 || i >= MAX_TEX_PAGES)
    return false;

  if (_TEX_PAGE[i].pNativeTexture == nullptr)
    return false;

  return dtm_SetNativeTexturePage(i, _TEX_PAGE[i].pNativeTexture, _TEX_PAGE[i].width, _TEX_PAGE[i].height);
}

bool dtm_ReloadAllTextures(void)
{
  for (int32_t i = 0; i < MAX_TEX_PAGES; i++)
  {
    if (_TEX_PAGE[i].pNativeTexture != nullptr)
      dtm_SetNativeTexturePage(i, _TEX_PAGE[i].pNativeTexture, _TEX_PAGE[i].width, _TEX_PAGE[i].height);
  }
  return true;
}

bool dtm_RestoreTextures(void)
{
  /* In DX9, textures in D3DPOOL_MANAGED don't need to be restored */
  /* If using D3DPOOL_DEFAULT, would need to recreate and reload */
  return dtm_ReloadAllTextures();
}

/*
 * dtm_CreateTexture
 *
 * Create a DX9 texture with exact dimensions (no auto-resize)
 * Using CreateTexture directly instead of D3DXCreateTexture to avoid
 * automatic power-of-2 resizing which can break texture coordinate mapping.
 */
bool dtm_CreateTexture(IDirect3DTexture9** ppTexture, int32_t width, int32_t height, D3DFORMAT format)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
  if (pDevice == nullptr || ppTexture == nullptr)
    return false;

  /* Use CreateTexture directly to ensure exact dimensions */
  HRESULT hr = pDevice->CreateTexture(
    width,
    height,
    1,                    /* MipLevels - 1 for no mipmaps */
    0,                    /* Usage */
    format,
    D3DPOOL_MANAGED,      /* Managed pool - auto restore on device lost */
    ppTexture,
    nullptr);             /* Shared handle - not used */

  if (FAILED(hr))
  {
    Fatal("dtm_CreateTexture: Failed to create texture {}x{} (0x{:x})", width, height, hr);
    return false;
  }

  return true;
}

void dtm_SetTexturePage(int32_t i)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
  if (pDevice == nullptr)
    return;

  /* Special case: texture page 31 is the radar texture */
  if (i == 31)
  {
    if (pRadarTexture != nullptr)
    {
      pDevice->SetTexture(0, pRadarTexture);
    }
    else
    {
      pDevice->SetTexture(0, nullptr);
    }
    return;
  }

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

/*
 * dtm_LoadRadarSurface
 *
 * Load radar buffer directly into texture - now expects 32-bit ARGB data
 */
bool dtm_LoadRadarSurface(const BYTE* radarBuffer)
{
  if (radarBuffer == nullptr || pRadarTexture == nullptr)
    return false;

  /* Get texture description first to validate dimensions */
  D3DSURFACE_DESC desc;
  HRESULT hr = pRadarTexture->GetLevelDesc(0, &desc);
  if (FAILED(hr))
  {
    Fatal("dtm_LoadRadarSurface: GetLevelDesc failed (0x{:x})", hr);
    return false;
  }

  D3DLOCKED_RECT lockedRect;
  hr = pRadarTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (FAILED(hr))
  {
    Fatal("dtm_LoadRadarSurface: LockRect failed (0x{:x})", hr);
    return false;
  }

  /* Copy ARGB data directly - radar buffer is now 32-bit ARGB */
  const DWORD* pSrc = reinterpret_cast<const DWORD*>(radarBuffer);
  uint8_t* pDest = static_cast<uint8_t*>(lockedRect.pBits);

  uint32_t copyWidth = (128 < desc.Width) ? 128 : desc.Width;
  uint32_t copyHeight = (128 < desc.Height) ? 128 : desc.Height;

  for (uint32_t y = 0; y < copyHeight; y++)
  {
    DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
    const DWORD* pSrcRow = pSrc + y * 128;  // Radar buffer is 128 pixels wide

    for (uint32_t x = 0; x < copyWidth; x++)
    {
      pDestRow[x] = pSrcRow[x];
    }
  }

  pRadarTexture->UnlockRect(0);
  return true;
}

int32_t dtm_GetRadarTexImageSize(void)
{
  return radarTexSize;
}

void dx6_SetBilinear(bool bBilinearOn)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
  if (pDevice == nullptr)
    return;

  D3DTEXTUREFILTERTYPE filter = bBilinearOn ? D3DTEXF_LINEAR : D3DTEXF_POINT;

  pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
  pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
}

void SetTextureStageStates(void)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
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

/* Accessor functions for texture dimensions */
uint32_t dtm_GetTextureWidth(int32_t index)
{
  if (index < 0 || index >= MAX_TEX_PAGES) return 256;
  if (index == 31 && pRadarTexture) return radarTexSize;
  if (aTextures[index].pTexture == nullptr) return 256;
  return aTextures[index].width;
}

uint32_t dtm_GetTextureHeight(int32_t index)
{
  if (index < 0 || index >= MAX_TEX_PAGES) return 256;
  if (index == 31 && pRadarTexture) return radarTexSize;
  if (aTextures[index].pTexture == nullptr) return 256;
  return aTextures[index].height;
}

