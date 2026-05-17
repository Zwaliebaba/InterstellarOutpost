/*
 * D3drender.cpp
 *
 * Legacy DX9 draw helpers and device-lost recovery.
 * The D3D9 device itself is owned by DX9Backend; this file fetches it.
 */
#include "pch.h"
#include "Screen.h"
#include "d3drender.h"
#include "dx6TexMan.h"
#include "ivi.h"
#include "pieClip.h"
#include "pieState.h"
#include "tex.h"
#include "texd3d.h"
#include "Renderer.h"
#include "DX9Backend.h"

/* local funcs */
static IDirect3DDevice9* GetDevice(void);

/* global variables */
static D3DINFO g_sD3Dinfo;
static D3D9TLVERTEX d3dVrts[pie_MAX_POLY_VERTS];

bool InitD3D(D3DINFO* psD3Dinfo)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return true; // DX12 mode: GraphicsCore owns the device, not DX9

  /* copy input struct */
  memcpy(&g_sD3Dinfo, psD3Dinfo, sizeof(D3DINFO));

  if (GetDevice() == nullptr)
  {
    Fatal("InitD3D: DX9 backend device unavailable");
    return false;
  }

  /* init texture manager */
  dtm_Initialize();

  DebugTrace("D3D9: InitD3D complete\n");
  return true;
}

void ShutDownD3D(void)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return;

  dtm_ReleaseTextures();
  DebugTrace("D3D9: ShutDownD3D complete\n");
}

/*
 * lowest level poly draw - DX9 version
 */
void D3DDrawPoly(int nVerts, D3D9TLVERTEX* psVert)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return; // DX12 mode: the DX9 immediate draw path is inert

  IDirect3DDevice9* pDevice = GetDevice();
  if (pDevice == nullptr || nVerts < 1)
    return;

  HRESULT hr;
  D3DPRIMITIVETYPE primType;
  UINT primCount;

  if (nVerts >= 3)
  {
    /* Triangle fan for polygons */
    primType = D3DPT_TRIANGLEFAN;
    primCount = nVerts - 2;
  }
  else if (nVerts == 2)
  {
    /* Line */
    primType = D3DPT_LINELIST;
    primCount = 1;
  }
  else
  {
    /* Point */
    primType = D3DPT_POINTLIST;
    primCount = 1;
  }

  hr = pDevice->SetFVF(D3D9_FVF_TLVERTEX);
  if (FAILED(hr))
  {
    Fatal("D3DDrawPoly: SetFVF failed (0x{:x})", hr);
    return;
  }

  hr = pDevice->DrawPrimitiveUP(primType, primCount, psVert, sizeof(D3D9TLVERTEX));
  if (FAILED(hr))
    Fatal("D3DDrawPoly: DrawPrimitiveUP failed (0x{:x})", hr);
}

/*
 * PIEVERTEX poly draw - DX9 version
 */
void D3D_PIEPolygon(int32_t numVerts, PIEVERTEX* pVrts)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return; // DX12 mode: the DX9 immediate draw path is inert

  // tu/tv are pixel coords in the bound texture; normalize against its real size.
  const int32_t curPage = pie_GetTexturePage();
  const float invW = (curPage >= 0 && iV_TEXWIDTH(curPage) > 0) ? 1.0f / static_cast<float>(iV_TEXWIDTH(curPage)) : INV_TEX_SIZE;
  const float invH = (curPage >= 0 && iV_TEXHEIGHT(curPage) > 0) ? 1.0f / static_cast<float>(iV_TEXHEIGHT(curPage)) : INV_TEX_SIZE;
  for (int32_t i = 0; i < numVerts; i++)
  {
    d3dVrts[i].x = static_cast<float>(pVrts[i].sx);
    d3dVrts[i].y = static_cast<float>(pVrts[i].sy);
    /* cull triangles with off screen points */
    if (d3dVrts[i].y > static_cast<float>(LONG_TEST))
      return;
    d3dVrts[i].z = static_cast<float>(pVrts[i].sz) * INV_MAX_Z;
    d3dVrts[i].rhw = static_cast<float>(1.0) / pVrts[i].sz;
    d3dVrts[i].tu = static_cast<float>(pVrts[i].tu) * invW;
    d3dVrts[i].tv = static_cast<float>(pVrts[i].tv) * invH;
    d3dVrts[i].color = pVrts[i].light.argb;
    d3dVrts[i].specular = pVrts[i].specular.argb;
  }

  D3DDrawPoly(numVerts, d3dVrts);
}

void D3DSetTranslucencyMode(TRANSLUCENCY_MODE transMode)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return;

  IDirect3DDevice9* pDevice = GetDevice();
  if (pDevice == nullptr)
    return;

  struct BlendStateRow
  {
    D3DBLEND src;
    D3DBLEND dst;
    bool blendEnable;
    DWORD alphaOp;
    DWORD alphaArg1;
    DWORD alphaArg2;
    DWORD colorOp;
    DWORD colorArg1;
    DWORD colorArg2;
  };

  static constexpr BlendStateRow kBlendRows[] = {
    /* TRANS_DECAL */    { D3DBLEND_ONE, D3DBLEND_ZERO, false, D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE },
    /* TRANS_ALPHA */    { D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, true, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE },
    /* TRANS_ADDITIVE */ { D3DBLEND_SRCALPHA, D3DBLEND_ONE, true, D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE },
    /* TRANS_FILTER */   { D3DBLEND_SRCALPHA, D3DBLEND_SRCCOLOR, true, D3DTOP_SELECTARG1, D3DTA_DIFFUSE, D3DTA_TEXTURE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE }
  };

  auto modeIndex = [](TRANSLUCENCY_MODE mode) -> int
  {
    switch (mode)
    {
      case TRANS_ALPHA:
        return 1;
      case TRANS_ADDITIVE:
        return 2;
      case TRANS_FILTER:
        return 3;
      case TRANS_DECAL_FOG:
      case TRANS_DECAL:
      default:
        return 0;
    }
  };

  const BlendStateRow& row = kBlendRows[modeIndex(transMode)];
  pDevice->SetRenderState(D3DRS_SRCBLEND, row.src);
  pDevice->SetRenderState(D3DRS_DESTBLEND, row.dst);
  pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, row.blendEnable);
  // Every legacy translucency mode combines the weighted source and
  // destination additively. Set it explicitly so this path cannot inherit a
  // non-ADD blend op left behind by the modern PipelineState path.
  pDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);

  // Alpha test is the inverse of alpha blend in this codebase:
  //   - opaque (TRANS_DECAL): alpha-test ON  (colour-key / DDS cutout)
  //   - blended (TRANS_ALPHA/ADDITIVE/FILTER): alpha-test OFF
  // Keep both directions explicit so the state doesn't leak between draws
  // (a translucent draw followed by an opaque DDS draw used to render the
  // entire polygon quad because alpha test was left off).
  pDevice->SetRenderState(D3DRS_ALPHATESTENABLE,
                          row.blendEnable ? false : true);

  pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, row.alphaOp);
  pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, row.alphaArg1);
  pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, row.alphaArg2);
  pDevice->SetTextureStageState(0, D3DTSS_COLOROP, row.colorOp);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, row.colorArg1);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, row.colorArg2);

  // This legacy path and the modern PipelineState path both drive the same
  // blend / alpha-test device state behind separate caches. Drop the modern
  // cache so the next SetPipelineState re-applies instead of trusting a now
  // stale handle (the desync that left effect billboards as opaque quads).
  if (DX9Backend* backend = Renderer::GetDX9Backend())
    backend->InvalidatePipelineStateCache();
}

static IDirect3DDevice9* GetDevice(void)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->GetDevice() : nullptr;
}

void D3DReInit(void)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return;

  ShutDownD3D();
  InitD3D(&g_sD3Dinfo);
  dtm_ReloadAllTextures();

  DX9Backend* backend = Renderer::GetDX9Backend();
  if (backend != nullptr)
    backend->SetLegacyColorKeying(true, g_sD3Dinfo.bAlphaKey == true);

  dx6_SetBilinear(pie_GetBilinear());
}

void D3DTestCooperativeLevel(bool bGotFocus)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return;

  static bool bReInit = false;

  if (!screenTestCooperativeLevel())
  {
    bReInit = true;
  }
  else if (bGotFocus == true && bReInit == true)
  {
    D3DReInit();
    bReInit = false;
  }
}
