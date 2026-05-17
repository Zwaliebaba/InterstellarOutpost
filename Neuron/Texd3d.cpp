/*
 * Texd3d.cpp
 *
 * DirectX 9 Texture Helper Functions
 * Handles texture creation and loading for DX9
 */
#include "pch.h"
#include "texd3d.h"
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
 * D3D9CreateTexture
 *
 * Create a DX9 texture from parameters
 */
static bool D3D9CreateTexture(TEXPAGE_D3D* psTexPage, uint32_t width, uint32_t height, D3DFORMAT format)
{
  IDirect3DDevice9* pDevice = GetDevice();
  if (pDevice == nullptr || psTexPage == nullptr)
    return false;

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
    return false;
  }

  psTexPage->iWidth = static_cast<uint16_t>(width);
  psTexPage->iHeight = static_cast<uint16_t>(height);
  psTexPage->bInVideo = true;

  return true;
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
