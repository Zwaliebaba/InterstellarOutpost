/*
 * D3drender.cpp
 *
 * DirectX 9 Rendering Implementation
 * Handles D3D9 device initialization and rendering
 */
#include "pch.h"
#include "Screen.h"
#include "d3drender.h"
#include "dx6TexMan.h"
#include "ivi.h"
#include "pieClip.h"
#include "piePalette.h"
#include "pieState.h"
#include "texd3d.h"
#include "Renderer.h"
#include "DX9Backend.h"

/* Defines */
#define	TEXEL_OFFSET_256		(1.0f/512.0f)

/* DX9 Globals struct */
struct DISP3D9GLOBALS
{
  IDirect3D9* pD3D;              /* D3D9 object                 */
  IDirect3DDevice9* pDevice;     /* D3D9 device                 */
  BOOL bDoesZBuffer;             /* can do zBuffering?          */
};

extern iColour _PALETTES[PALETTE_MAX][256];

/* local funcs */
static BOOL rend_InitD3D(void);

/* global variables */
static D3DINFO g_sD3Dinfo;
static DISP3D9GLOBALS g_sD3DGlob;
static D3D9TLVERTEX d3dVrts[pie_MAX_POLY_VERTS];
static float g_fTextureOffset = 0.0f;
static BOOL g_bTexelOffsetOn;

BOOL InitD3D(D3DINFO* psD3Dinfo)
{
  /* copy input struct */
  memcpy(&g_sD3Dinfo, psD3Dinfo, sizeof(D3DINFO));

  return rend_InitD3D();
}

void ShutDownD3D(void)
{
  dtm_ReleaseTextures();
  memset(&g_sD3DGlob, 0, sizeof(DISP3D9GLOBALS));
  DebugTrace("D3D9: ShutDownD3D complete\n");
}

/*
 * lowest level poly draw - DX9 version
 */
void D3DDrawPoly(int nVerts, D3D9TLVERTEX* psVert)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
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
void D3D_PIEPolygon(SDWORD numVerts, PIEVERTEX* pVrts)
{
  for (SDWORD i = 0; i < numVerts; i++)
  {
    d3dVrts[i].x = static_cast<float>(pVrts[i].sx);
    d3dVrts[i].y = static_cast<float>(pVrts[i].sy);
    /* cull triangles with off screen points */
    if (d3dVrts[i].y > static_cast<float>(LONG_TEST))
      return;
    d3dVrts[i].z = static_cast<float>(pVrts[i].sz) * INV_MAX_Z;
    d3dVrts[i].rhw = static_cast<float>(1.0) / pVrts[i].sz;
    d3dVrts[i].tu = static_cast<float>(pVrts[i].tu) * INV_TEX_SIZE + g_fTextureOffset;
    d3dVrts[i].tv = static_cast<float>(pVrts[i].tv) * INV_TEX_SIZE + g_fTextureOffset;
    d3dVrts[i].color = pVrts[i].light.argb;
    d3dVrts[i].specular = pVrts[i].specular.argb;
  }

  D3DDrawPoly(numVerts, d3dVrts);
}

void D3DSetTexelOffsetState(BOOL bOffsetOn) { g_bTexelOffsetOn = bOffsetOn; }

void D3DSetTranslucencyMode(TRANSLUCENCY_MODE transMode)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  struct BlendStateRow
  {
    D3DBLEND src;
    D3DBLEND dst;
    BOOL blendEnable;
    DWORD alphaOp;
    DWORD alphaArg1;
    DWORD alphaArg2;
    DWORD colorOp;
    DWORD colorArg1;
    DWORD colorArg2;
  };

  static constexpr BlendStateRow kBlendRows[] = {
    /* TRANS_DECAL */    { D3DBLEND_ONE, D3DBLEND_ZERO, FALSE, D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE },
    /* TRANS_ALPHA */    { D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA, TRUE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE },
    /* TRANS_ADDITIVE */ { D3DBLEND_SRCALPHA, D3DBLEND_ONE, TRUE, D3DTOP_SELECTARG1, D3DTA_TEXTURE, D3DTA_DIFFUSE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE },
    /* TRANS_FILTER */   { D3DBLEND_SRCALPHA, D3DBLEND_SRCCOLOR, TRUE, D3DTOP_SELECTARG1, D3DTA_DIFFUSE, D3DTA_TEXTURE, D3DTOP_MODULATE, D3DTA_TEXTURE, D3DTA_DIFFUSE }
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

  // Blended passes should not inherit alpha-test from color-keyed opaque passes,
  // or low non-zero border alpha can show a visible quad around effects.
  if (row.blendEnable)
  {
    pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
  }

  pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, row.alphaOp);
  pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, row.alphaArg1);
  pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, row.alphaArg2);
  pDevice->SetTextureStageState(0, D3DTSS_COLOROP, row.colorOp);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, row.colorArg1);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, row.colorArg2);
}

BOOL D3DGetAlphaKey() { return g_sD3Dinfo.bAlphaKey; }

void D3DSetColourKeying(BOOL bKeyingOn)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  if (D3DGetAlphaKey() == TRUE)
  {
    pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, bKeyingOn);
  }
  else
  {
    pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, bKeyingOn);
    /* Note: D3DRS_COLORKEYING is not available in DX9 - use alpha test instead */
  }
}

void D3DSetDepthWrite(BOOL bWriteEnable)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  pDevice->SetRenderState(D3DRS_ZWRITEENABLE, bWriteEnable && g_sD3DGlob.bDoesZBuffer);
}

void D3DSetDepthCompare(D3DCMPFUNC depthCompare)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  pDevice->SetRenderState(D3DRS_ZFUNC, depthCompare);
}

IDirect3DDevice9* d3d_GetDevice(void)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->GetDevice() : nullptr;
}

IDirect3D9* d3d_GetD3D(void)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->GetD3D() : nullptr;
}

/*
 * rend_InitD3D
 *
 * Initialize the 3D display system for DX9
 */
BOOL rend_InitD3D(void)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  if (backend == nullptr)
  {
    Fatal("rend_InitD3D: DX9 backend not initialized");
    return FALSE;
  }

  memset(&g_sD3DGlob, 0, sizeof(DISP3D9GLOBALS));

  g_sD3DGlob.pD3D = backend->GetD3D();
  g_sD3DGlob.pDevice = backend->GetDevice();
  g_sD3DGlob.bDoesZBuffer = g_sD3Dinfo.bZBufferOn;

  if (g_sD3DGlob.pD3D == nullptr || g_sD3DGlob.pDevice == nullptr)
  {
    Fatal("rend_InitD3D: DX9 backend device unavailable");
    return FALSE;
  }

  /* init texture manager */
  dtm_Initialize();

  if (D3DGetAlphaKey() == TRUE)
  {
    g_sD3DGlob.pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_NOTEQUAL);
    g_sD3DGlob.pDevice->SetRenderState(D3DRS_ALPHAREF, 0x00000000);
  }

  backend->SetFogRange(14000.0f, 56000.0f);

  DebugTrace("D3D9: rend_InitD3D complete\n");
  return TRUE;
}

void D3DReInit(void)
{
  ShutDownD3D();
  InitD3D(&g_sD3Dinfo);
  dtm_ReloadAllTextures();
  D3DSetColourKeying(TRUE);
  dx6_SetBilinear(pie_GetBilinear());
}

void D3DTestCooperativeLevel(BOOL bGotFocus)
{
  static BOOL bReInit = FALSE;

  if (!screenTestCooperativeLevel())
  {
    bReInit = TRUE;
  }
  else if (bGotFocus == TRUE && bReInit == TRUE)
  {
    D3DReInit();
    bReInit = FALSE;
  }
}
