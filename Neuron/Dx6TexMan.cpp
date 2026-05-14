#include "pch.h"
#include "d3drender.h"
#include "dx6TexMan.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "piePalette.h"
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
  UDWORD width;
  UDWORD height;
};

static TEXTURECONTAINER_D3D9 aTextures[MAX_TEX_PAGES];
static IDirect3DTexture9* pRadarTexture = nullptr;
static SDWORD radarTexSize = BIG_TEXTURE_SIZE;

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

static BOOL dtm_CreateTexture(IDirect3DTexture9** ppTexture, SDWORD width, SDWORD height, D3DFORMAT format);
static BOOL dtm_LoadTextureData(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, const uint8_t* pImageData, BOOL bColourKeyed);
static void SetTextureStageStates(void);
static BOOL ValidateTextureParams(SDWORD index, UDWORD width, UDWORD height);

BOOL dtm_SetNativeTexturePage(SDWORD index, IDirect3DTexture9* pTexture, UDWORD width, UDWORD height)
{
  if (pTexture == nullptr || !ValidateTextureParams(index, width, height))
    return FALSE;

  if (aTextures[index].pTexture == pTexture)
  {
    aTextures[index].width = width;
    aTextures[index].height = height;
    return TRUE;
  }

  RELEASE(aTextures[index].pTexture);
  aTextures[index].pTexture = pTexture;
  aTextures[index].pTexture->AddRef();
  aTextures[index].width = width;
  aTextures[index].height = height;

  DebugTrace("dtm_SetNativeTexturePage: Adopted native texture page {} ({}x{})\n", index, width, height);
  return TRUE;
}

/*
 *	Source
 */

/*
 * ValidateTextureParams
 *
 * Validate texture index and dimensions
 */
static BOOL ValidateTextureParams(SDWORD index, UDWORD width, UDWORD height)
{
  if (index < 0 || index >= MAX_TEX_PAGES)
    return FALSE;
  if (width == 0 || height == 0)
    return FALSE;
  if (width > MAX_TEXTURE_DIMENSION || height > MAX_TEXTURE_DIMENSION)
    return FALSE;
  return TRUE;
}

/*
 *	BOOL dtm_Initialize(void)
 *
 *	Called after D3D9 device is initialized.
 *	Initializes texture array (textures created on demand).
 */
BOOL dtm_Initialize(void)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
  if (pDevice == nullptr)
  {
    Fatal("dtm_Initialize: D3D9 device not available");
    return FALSE;
  }

  /* Clear texture pointers - textures will be created on demand */
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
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
  return TRUE;
}

BOOL dtm_ReleaseTextures(void)
{
  /* Release all texture pages */
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
  {
    RELEASE(aTextures[i].pTexture);
    aTextures[i].width = 0;
    aTextures[i].height = 0;
  }

  /* Release radar texture */
  RELEASE(pRadarTexture);

  DebugTrace("D3D9: dtm_ReleaseTextures complete\n");
  return TRUE;
}

BOOL dtm_ReLoadTexture(SDWORD i)
{
  if (i < 0 || i >= MAX_TEX_PAGES)
    return FALSE;

  if (_TEX_PAGE[i].source == TEXPAGE_SOURCE_DDS)
  {
    if (_TEX_PAGE[i].pNativeTexture == nullptr)
      return FALSE;

    return dtm_SetNativeTexturePage(i, _TEX_PAGE[i].pNativeTexture, _TEX_PAGE[i].tex.width, _TEX_PAGE[i].tex.height);
  }

  /* Check if texture data exists */
  if (_TEX_PAGE[i].tex.bmp == nullptr)
    return FALSE;

  return dtm_LoadTexSurface(&_TEX_PAGE[i].tex, i);
}

BOOL dtm_ReloadAllTextures(void)
{
  for (SDWORD i = 0; i < MAX_TEX_PAGES; i++)
  {
    if (_TEX_PAGE[i].source == TEXPAGE_SOURCE_DDS && _TEX_PAGE[i].pNativeTexture != nullptr)
      dtm_SetNativeTexturePage(i, _TEX_PAGE[i].pNativeTexture, _TEX_PAGE[i].tex.width, _TEX_PAGE[i].tex.height);
    else if (_TEX_PAGE[i].tex.bmp != nullptr)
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
 * Create a DX9 texture with exact dimensions (no auto-resize)
 * Using CreateTexture directly instead of D3DXCreateTexture to avoid
 * automatic power-of-2 resizing which can break texture coordinate mapping.
 */
BOOL dtm_CreateTexture(IDirect3DTexture9** ppTexture, SDWORD width, SDWORD height, D3DFORMAT format)
{
  IDirect3DDevice9* pDevice = GetD3DDevice();
  if (pDevice == nullptr || ppTexture == nullptr)
    return FALSE;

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
    /* Fallback to D3DXCreateTexture if CreateTexture fails (e.g., non-power-of-2 not supported) */
    hr = D3DXCreateTexture(
      pDevice,
      width,
      height,
      1,
      0,
      format,
      D3DPOOL_MANAGED,
      ppTexture);

    if (FAILED(hr))
    {
      Fatal("dtm_CreateTexture: Failed to create texture {}x{} (0x{:x})", width, height, hr);
      return FALSE;
    }

    /* If D3DX resized the texture, log a warning */
    D3DSURFACE_DESC desc;
    (*ppTexture)->GetLevelDesc(0, &desc);
    if (desc.Width != static_cast<UINT>(width) || desc.Height != static_cast<UINT>(height))
    {
      DebugTrace("dtm_CreateTexture: WARNING - Texture resized from {}x{} to {}x{}\n", 
                 width, height, desc.Width, desc.Height);
    }
  }

  return TRUE;
}

/*
 * dtm_LoadTextureData
 *
 * Load pixel data into a DX9 texture
 * Converts 8-bit indexed color to ARGB
 */
BOOL dtm_LoadTextureData(IDirect3DTexture9* pTexture, UDWORD width, UDWORD height, const uint8_t* pImageData, BOOL bColourKeyed)
{
  if (pTexture == nullptr || pImageData == nullptr)
    return FALSE;

  /* Check device state before attempting to lock */
  DX9Backend* backend = Renderer::GetDX9Backend();
  if (backend == nullptr || backend->GetDeviceState() != DX9DeviceState::OK)
  {
    DebugTrace("dtm_LoadTextureData: Device not ready, skipping texture load\n");
    return FALSE;
  }

  /* Get texture description first to validate dimensions */
  D3DSURFACE_DESC desc;
  HRESULT hr = pTexture->GetLevelDesc(0, &desc);
  if (FAILED(hr))
  {
    if (hr == D3DERR_DEVICELOST)
    {
      DebugTrace("dtm_LoadTextureData: Device lost during GetLevelDesc\n");
      return FALSE;
    }
    Fatal("dtm_LoadTextureData: GetLevelDesc failed (0x{:x})", hr);
    return FALSE;
  }

  /* Clamp dimensions to actual texture size to prevent buffer overflow */
  UDWORD copyWidth = (width < desc.Width) ? width : desc.Width;
  UDWORD copyHeight = (height < desc.Height) ? height : desc.Height;

  D3DLOCKED_RECT lockedRect;
  hr = pTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (FAILED(hr))
  {
    if (hr == D3DERR_DEVICELOST)
    {
      DebugTrace("dtm_LoadTextureData: Device lost during LockRect\n");
      return FALSE;
    }
    Fatal("dtm_LoadTextureData: LockRect failed (0x{:x})", hr);
    return FALSE;
  }

  uint8_t* pDest = static_cast<uint8_t*>(lockedRect.pBits);

  /* Clear the entire texture first to avoid garbage data in uninitialized areas */
  for (UDWORD y = 0; y < desc.Height; y++)
  {
    DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
    memset(pDestRow, 0, desc.Width * sizeof(DWORD));
  }

  /* Copy data - assuming source is 8-bit indexed, convert to ARGB */
  const uint8_t* pSrc = pImageData;

  /* Get palette for conversion */
  iColour* palette = pie_GetGamePal();
  if (palette == nullptr)
  {
    pTexture->UnlockRect(0);
    Fatal("dtm_LoadTextureData: No palette available");
    return FALSE;
  }

  for (UDWORD y = 0; y < copyHeight; y++)
  {
    DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
    const uint8_t* pSrcRow = pSrc + y * width;

    for (UDWORD x = 0; x < copyWidth; x++)
    {
      uint8_t palIndex = pSrcRow[x];

      /* Convert palette index to ARGB */
      if (bColourKeyed && palIndex == 0)
      {
        /* Index 0 is transparent when colour keying is enabled */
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

BOOL dtm_LoadTexSurface(iTexture* psIvisTex, SDWORD index)
{
  if (psIvisTex == nullptr)
    return FALSE;

  if (_TEX_PAGE[index].source == TEXPAGE_SOURCE_DDS)
  {
    if (_TEX_PAGE[index].pNativeTexture == nullptr)
      return FALSE;

    return dtm_SetNativeTexturePage(index, _TEX_PAGE[index].pNativeTexture, psIvisTex->width, psIvisTex->height);
  }

  if (!ValidateTextureParams(index, psIvisTex->width, psIvisTex->height))
  {
    Fatal("dtm_LoadTexSurface: Invalid params (index={}, w={}, h={})", index, psIvisTex->width, psIvisTex->height);
    return FALSE;
  }

  if (psIvisTex->bmp == nullptr)
    return FALSE;

  /* Check if we need to (re)create the texture due to size mismatch or wrong pool type */
  BOOL bNeedCreate = (aTextures[index].pTexture == nullptr) ||
                     (aTextures[index].width != psIvisTex->width) ||
                     (aTextures[index].height != psIvisTex->height);

  /* Also check if existing texture has wrong pool type (must be D3DPOOL_MANAGED for LockRect) */
  if (!bNeedCreate && aTextures[index].pTexture != nullptr)
  {
    D3DSURFACE_DESC desc;
    if (SUCCEEDED(aTextures[index].pTexture->GetLevelDesc(0, &desc)))
    {
      if (desc.Pool != D3DPOOL_MANAGED)
      {
        DebugTrace("dtm_LoadTexSurface: Recreating texture {} (wrong pool type: {} -> D3DPOOL_MANAGED)\n", index, (int)desc.Pool);
        bNeedCreate = TRUE;
      }
    }
  }

  if (bNeedCreate)
  {
    /* Release existing texture if size changed */
    if (aTextures[index].pTexture != nullptr)
    {
      DebugTrace("dtm_LoadTexSurface: Recreating texture {} (size {}x{} -> {}x{})\n", index, aTextures[index].width, aTextures[index].height, psIvisTex->width, psIvisTex->height);
      RELEASE(aTextures[index].pTexture);
    }

    /* Create texture with correct dimensions */
    if (!dtm_CreateTexture(&aTextures[index].pTexture, psIvisTex->width, psIvisTex->height, D3DFMT_A8R8G8B8))
    {
      Fatal("dtm_LoadTexSurface: Failed to create texture {}", index);
      return FALSE;
    }
    aTextures[index].width = psIvisTex->width;
    aTextures[index].height = psIvisTex->height;
  }

  return dtm_LoadTextureData(aTextures[index].pTexture, psIvisTex->width, psIvisTex->height, 
                             psIvisTex->bmp, psIvisTex->bColourKeyed);
}

/*
 * dtm_LoadRadarSurface
 *
 * Load radar buffer directly into texture - now expects 32-bit ARGB data
 */
BOOL dtm_LoadRadarSurface(const BYTE* radarBuffer)
{
  if (radarBuffer == nullptr || pRadarTexture == nullptr)
    return FALSE;

  /* Get texture description first to validate dimensions */
  D3DSURFACE_DESC desc;
  HRESULT hr = pRadarTexture->GetLevelDesc(0, &desc);
  if (FAILED(hr))
  {
    Fatal("dtm_LoadRadarSurface: GetLevelDesc failed (0x{:x})", hr);
    return FALSE;
  }

  D3DLOCKED_RECT lockedRect;
  hr = pRadarTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (FAILED(hr))
  {
    Fatal("dtm_LoadRadarSurface: LockRect failed (0x{:x})", hr);
    return FALSE;
  }

  /* Copy ARGB data directly - radar buffer is now 32-bit ARGB */
  const DWORD* pSrc = reinterpret_cast<const DWORD*>(radarBuffer);
  uint8_t* pDest = static_cast<uint8_t*>(lockedRect.pBits);

  UDWORD copyWidth = (128 < desc.Width) ? 128 : desc.Width;
  UDWORD copyHeight = (128 < desc.Height) ? 128 : desc.Height;

  for (UDWORD y = 0; y < copyHeight; y++)
  {
    DWORD* pDestRow = reinterpret_cast<DWORD*>(pDest + y * lockedRect.Pitch);
    const DWORD* pSrcRow = pSrc + y * 128;  // Radar buffer is 128 pixels wide

    for (UDWORD x = 0; x < copyWidth; x++)
    {
      pDestRow[x] = pSrcRow[x];
    }
  }

  pRadarTexture->UnlockRect(0);
  return TRUE;
}

SDWORD dtm_GetRadarTexImageSize(void)
{
  return radarTexSize;
}

void dx6_SetBilinear(BOOL bBilinearOn)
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
UDWORD dtm_GetTextureWidth(SDWORD index)
{
  if (index < 0 || index >= MAX_TEX_PAGES) return 256;
  if (index == 31 && pRadarTexture) return radarTexSize;
  if (aTextures[index].pTexture == nullptr) return 256;
  return aTextures[index].width;
}

UDWORD dtm_GetTextureHeight(SDWORD index)
{
  if (index < 0 || index >= MAX_TEX_PAGES) return 256;
  if (index == 31 && pRadarTexture) return radarTexSize;
  if (aTextures[index].pTexture == nullptr) return 256;
  return aTextures[index].height;
}

