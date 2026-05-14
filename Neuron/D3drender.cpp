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

/* Defines */
#define	MAX_STR					128
#define	TEXEL_OFFSET_256		(1.0f/512.0f)

/* Macros */
#define ATTEMPT(x) if (!(x)) goto exit_with_error

/* DX9 Globals struct */
struct DISP3D9GLOBALS
{
  IDirect3D9* pD3D;              /* D3D9 object                 */
  IDirect3DDevice9* pDevice;     /* D3D9 device                 */
  D3DCAPS9 caps;                 /* Device capabilities         */
  D3DVIEWPORT9 viewport;         /* Current viewport            */

  BOOL bPerspCorrect;            /* persp correction is on      */
  D3DSHADEMODE ShadeMode;        /* flat, gouraud, phong?       */
  BOOL bSubPixel;                /* sub pixel correction        */
  D3DFILLMODE FillMode;          /* solid, lines or points?     */
  BOOL bDithering;               /* dithering is on             */
  BOOL bSpecular;                /* specular highlights?        */
  BOOL bAntialiasing;            /* anti-aliasing?              */
  BOOL bFogEnabled;              /* fog is on                   */
  D3DCOLOR FogColor;             /* fog color                   */
  D3DFOGMODE FogMode;            /* linear, exp. etc.           */
  float FogStart;                /* beginning depth             */
  float FogEnd;                  /* ending depth                */
  BOOL bDoesZBuffer;             /* can do zBuffering?          */
};

extern iColour _PALETTES[PALETTE_MAX][256];

/* local funcs */
static BOOL rend_InitD3D(void);
static void D3DFreeTexturePage(TEXPAGE_D3D* psTexPage);
static BOOL SetRenderState(void);
static void D3DSetCulling(BOOL bCullingOn);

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

  /* DX9: Device and D3D object are managed by Screen.cpp */
  memset(&g_sD3DGlob, 0, sizeof(DISP3D9GLOBALS));
  DebugTrace("D3D9: ShutDownD3D complete\n");
}

void BeginSceneD3D(void)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  /* Clear Z-buffer if hardware rendering */
  HRESULT hr = pDevice->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
  if (FAILED(hr))
    Fatal("BeginSceneD3D: Z buffer clear failed (0x{:x})", hr);

  hr = pDevice->BeginScene();
  if (FAILED(hr))
    Fatal("BeginSceneD3D: BeginScene failed (0x{:x})", hr);
}

void EndSceneD3D(void)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  HRESULT hr = pDevice->EndScene();
  if (FAILED(hr))
    Fatal("EndSceneD3D: EndScene failed (0x{:x})", hr);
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

void D3DGetCaps(void)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  pDevice->GetDeviceCaps(&g_sD3DGlob.caps);

  if (!(g_sD3DGlob.caps.RasterCaps & D3DPRASTERCAPS_FOGVERTEX))
    DebugTrace("D3DGetCaps: device can't do vertex fog\n");

  /* Check alpha blend capability via PrimitiveMiscCaps in DX9 */
  if (!(g_sD3DGlob.caps.PrimitiveMiscCaps & D3DPMISCCAPS_BLENDOP))
    DebugTrace("D3DGetCaps: device can't do alpha blend\n");
}

void D3DEnableFog(BOOL bEnable)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  static BOOL bEnableLast = FALSE, bFirst = TRUE;

  if (bFirst || bEnableLast != bEnable)
    pDevice->SetRenderState(D3DRS_FOGENABLE, bEnable);

  if (bFirst)
    bFirst = FALSE;

  bEnableLast = bEnable;
  g_sD3DGlob.bFogEnabled = bEnable;
}

void D3DSetFogColour(D3DCOLOR dwColor)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  pDevice->SetRenderState(D3DRS_FOGCOLOR, dwColor);
  g_sD3DGlob.FogColor = dwColor;
}

void D3DSetTexelOffsetState(BOOL bOffsetOn) { g_bTexelOffsetOn = bOffsetOn; }

void D3DValidateDevice(void)
{
  DWORD dwPasses;
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  D3DSetTranslucencyMode(TRANS_ALPHA);
  HRESULT hr = pDevice->ValidateDevice(&dwPasses);
  if (FAILED(hr))
    DebugTrace("D3DValidateDevice: can't do trans_alpha (0x{:x})\n", hr);

  D3DSetTranslucencyMode(TRANS_ADDITIVE);
  hr = pDevice->ValidateDevice(&dwPasses);
  if (FAILED(hr))
    DebugTrace("D3DValidateDevice: can't do trans_additive (0x{:x})\n", hr);
}

void D3DSetTranslucencyMode(TRANSLUCENCY_MODE transMode)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  static BOOL bFirst = TRUE, bBlendEnableLast;
  BOOL bBlendEnable;

  static D3DBLEND srcBlendLast = D3DBLEND_ZERO, destBlendLast = D3DBLEND_ZERO;
  D3DBLEND srcBlend, destBlend;

  static DWORD dwAlphaOpLast = D3DTOP_DISABLE, dwAlphaArg1Last = (DWORD)-1, dwAlphaArg2Last = (DWORD)-1;
  DWORD dwAlphaOp, dwAlphaArg1, dwAlphaArg2 = (DWORD)-1;

  /* Also track color operation state to ensure texture color is read correctly */
  static DWORD dwColorOpLast = D3DTOP_DISABLE, dwColorArg1Last = (DWORD)-1, dwColorArg2Last = (DWORD)-1;
  DWORD dwColorOp, dwColorArg1, dwColorArg2;

  switch (transMode)
  {
    case TRANS_ALPHA:
      srcBlend = D3DBLEND_SRCALPHA;
      destBlend = D3DBLEND_INVSRCALPHA;
      bBlendEnable = TRUE;
      dwAlphaOp = D3DTOP_MODULATE;
      dwAlphaArg1 = D3DTA_TEXTURE;
      dwAlphaArg2 = D3DTA_DIFFUSE;
      /* Color: texture modulated by diffuse lighting */
      dwColorOp = D3DTOP_MODULATE;
      dwColorArg1 = D3DTA_TEXTURE;
      dwColorArg2 = D3DTA_DIFFUSE;
      break;

    case TRANS_ADDITIVE:
      /* Additive blending: source + dest. Black pixels (0,0,0) add nothing naturally.
         Use ONE/ONE for proper glow effects where the source color represents light intensity. */
      srcBlend = D3DBLEND_ONE;
      destBlend = D3DBLEND_ONE;
      bBlendEnable = TRUE;
      dwAlphaOp = D3DTOP_SELECTARG1;
      dwAlphaArg1 = D3DTA_TEXTURE;
      /* Color: texture modulated by diffuse lighting */
      dwColorOp = D3DTOP_MODULATE;
      dwColorArg1 = D3DTA_TEXTURE;
      dwColorArg2 = D3DTA_DIFFUSE;
      break;

    case TRANS_FILTER:
      srcBlend = D3DBLEND_SRCALPHA;
      destBlend = D3DBLEND_SRCCOLOR;
      bBlendEnable = TRUE;
      dwAlphaOp = D3DTOP_SELECTARG1;
      dwAlphaArg1 = D3DTA_DIFFUSE;
      /* Color: texture modulated by diffuse */
      dwColorOp = D3DTOP_MODULATE;
      dwColorArg1 = D3DTA_TEXTURE;
      dwColorArg2 = D3DTA_DIFFUSE;
      break;

    default:
    case TRANS_DECAL:
      srcBlend = D3DBLEND_ONE;
      destBlend = D3DBLEND_ZERO;
      bBlendEnable = FALSE;
      dwAlphaOp = D3DTOP_SELECTARG1;
      dwAlphaArg1 = D3DTA_TEXTURE;
      /* Color: texture modulated by diffuse */
      dwColorOp = D3DTOP_MODULATE;
      dwColorArg1 = D3DTA_TEXTURE;
      dwColorArg2 = D3DTA_DIFFUSE;
      break;
  }

  if (bFirst || srcBlend != srcBlendLast)
    pDevice->SetRenderState(D3DRS_SRCBLEND, srcBlend);

  if (bFirst || destBlend != destBlendLast)
    pDevice->SetRenderState(D3DRS_DESTBLEND, destBlend);

  if (bFirst || bBlendEnable != bBlendEnableLast)
    pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, bBlendEnable);

  /* Set alpha texture stage states */
  if (bFirst || dwAlphaOp != dwAlphaOpLast)
    pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, dwAlphaOp);

  if ((bFirst || dwAlphaArg1 != dwAlphaArg1Last) && dwAlphaArg1 != (DWORD)-1)
    pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, dwAlphaArg1);

  if ((bFirst || dwAlphaArg2 != dwAlphaArg2Last) && dwAlphaArg2 != (DWORD)-1)
    pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, dwAlphaArg2);

  /* Set color texture stage states - ensures texture color is always read */
  if (bFirst || dwColorOp != dwColorOpLast)
    pDevice->SetTextureStageState(0, D3DTSS_COLOROP, dwColorOp);

  if (bFirst || dwColorArg1 != dwColorArg1Last)
    pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, dwColorArg1);

  if (bFirst || dwColorArg2 != dwColorArg2Last)
    pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, dwColorArg2);

  /* update statics */
  if (bFirst == TRUE)
    bFirst = FALSE;
  srcBlendLast = srcBlend;
  destBlendLast = destBlend;
  bBlendEnableLast = bBlendEnable;
  dwAlphaOpLast = dwAlphaOp;
  dwAlphaArg1Last = dwAlphaArg1;
  dwAlphaArg2Last = dwAlphaArg2;
  dwColorOpLast = dwColorOp;
  dwColorArg1Last = dwColorArg1;
  dwColorArg2Last = dwColorArg2;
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

void D3DSetCulling(BOOL bCullingOn)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return;

  D3DCULL cullMode = bCullingOn ? D3DCULL_CCW : D3DCULL_NONE;
  pDevice->SetRenderState(D3DRS_CULLMODE, cullMode);
}

/*
 * SetRenderState
 *
 * Sets the render state for the current viewport.
 */
BOOL SetRenderState(void)
{
  IDirect3DDevice9* pDevice = g_sD3DGlob.pDevice;
  if (pDevice == nullptr)
    return FALSE;

  /* set rendering defaults */
  g_sD3DGlob.ShadeMode = D3DSHADE_GOURAUD;
  g_sD3DGlob.bPerspCorrect = FALSE;
  g_sD3DGlob.bSubPixel = TRUE;
  g_sD3DGlob.FillMode = D3DFILL_SOLID;
  g_sD3DGlob.bDithering = FALSE;
  g_sD3DGlob.bSpecular = TRUE;
  g_sD3DGlob.bAntialiasing = FALSE;
  g_sD3DGlob.bFogEnabled = FALSE;
  g_sD3DGlob.FogColor = 0;
  g_sD3DGlob.FogStart = 8000.0f;   // Fog starts at this distance (increased from 2000)
  g_sD3DGlob.FogEnd = 32000.0f;    // Fog fully opaque at this distance (increased from 8000)

  /* Set viewport */
  g_sD3DGlob.viewport.X = 0;
  g_sD3DGlob.viewport.Y = 0;
  g_sD3DGlob.viewport.Width = pie_GetVideoBufferWidth();
  g_sD3DGlob.viewport.Height = pie_GetVideoBufferHeight();
  g_sD3DGlob.viewport.MinZ = 0.0f;
  g_sD3DGlob.viewport.MaxZ = 1.0f;

  HRESULT hr = pDevice->SetViewport(&g_sD3DGlob.viewport);
  if (FAILED(hr))
  {
    Fatal("SetRenderState: SetViewport failed (0x{:x})", hr);
    return FALSE;
  }

  D3DSetCulling(FALSE);

  /* Disable hardware lighting - we use pre-lit vertices */
  pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
  
    /* Keep specular RGB disabled. We use specular alpha as the fog factor with hardware fog, and enabling
      specular RGB would reintroduce legacy software-fog tinting into the color path. */
  pDevice->SetRenderState(D3DRS_SPECULARENABLE, FALSE);

  if (D3DGetAlphaKey() == TRUE)
  {
    pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_NOTEQUAL);
    pDevice->SetRenderState(D3DRS_ALPHAREF, 0x00000000);
    pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
  }

  /* Set shade mode */
  pDevice->SetRenderState(D3DRS_SHADEMODE, g_sD3DGlob.ShadeMode);

  /* Set fill mode */
  pDevice->SetRenderState(D3DRS_FILLMODE, g_sD3DGlob.FillMode);

  /* Enable Z-buffer */
  if (g_sD3Dinfo.bZBufferOn)
  {
    pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    pDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    pDevice->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    g_sD3DGlob.bDoesZBuffer = TRUE;
  }
  else
  {
    pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    g_sD3DGlob.bDoesZBuffer = FALSE;
  }

  /* Initialize fog settings (disabled by default, but set proper distances) */
  pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
  pDevice->SetRenderState(D3DRS_FOGCOLOR, 0);
  pDevice->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
  pDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);  // Use vertex fog, not table fog
  pDevice->SetRenderState(D3DRS_FOGSTART, *reinterpret_cast<DWORD*>(&g_sD3DGlob.FogStart));
  pDevice->SetRenderState(D3DRS_FOGEND, *reinterpret_cast<DWORD*>(&g_sD3DGlob.FogEnd));
  pDevice->SetRenderState(D3DRS_RANGEFOGENABLE, FALSE);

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

  /* Set sampler states (DX9 uses sampler states instead of texture stage for filtering) */
  pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
  pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
  pDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
  pDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
  pDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);

  return TRUE;
}

IDirect3DDevice9* d3d_GetDevice(void)
{
  return g_sD3DGlob.pDevice;
}

IDirect3D9* d3d_GetD3D(void)
{
  return g_sD3DGlob.pD3D;
}

/*
 * rend_InitD3D
 *
 * Initialize the 3D display system for DX9
 */
BOOL rend_InitD3D(void)
{
  /* init globals struct */
  memset(&g_sD3DGlob, 0, sizeof(DISP3D9GLOBALS));

  /* get D3D9 object and device from screen module */
  g_sD3DGlob.pD3D = screenGetD3D();
  g_sD3DGlob.pDevice = screenGetDevice();

  if (g_sD3DGlob.pD3D == nullptr || g_sD3DGlob.pDevice == nullptr)
  {
    Fatal("rend_InitD3D: D3D9 not initialized by screen module");
    return FALSE;
  }

  /* Get device caps */
  D3DGetCaps();

  /* check blending modes */
  D3DValidateDevice();

  /* init texture manager */
  dtm_Initialize();

  /* set initial rendering state */
  ATTEMPT(SetRenderState());

  DebugTrace("D3D9: rend_InitD3D complete\n");
  return TRUE;

exit_with_error:
  return FALSE;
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
