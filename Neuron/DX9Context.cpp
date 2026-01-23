/*
 * DX9Context.cpp
 *
 * DirectX 9 device and state management implementation.
 * This consolidates device-level operations from Screen.cpp, D3drender.cpp, and D3dmode.cpp.
 *
 * Part of the PIE/DX9 simplification effort - Phase 4: Code Movement
 */
#include "pch.h"
#include "DX9Context.h"
#include "Screen.h"
#include "d3drender.h"
#include "pieState.h"
#include "pieClip.h"
#include "rendMode.h"

//-----------------------------------------------------------------------------
// Module-level state (moved from D3dmode.cpp)
//-----------------------------------------------------------------------------

static SCREEN_MODE g_ScreenMode = SCREEN_WINDOWED;
static D3DINFO g_sD3Dinfo = { TRUE, FALSE };

namespace DX9Context
{

//-----------------------------------------------------------------------------
// Device Lifecycle
//-----------------------------------------------------------------------------

BOOL IsInitialized()
{
    return screenGetDevice() != nullptr;
}

IDirect3D9* GetD3D()
{
    return screenGetD3D();
}

IDirect3DDevice9* GetDevice()
{
    return screenGetDevice();
}

IDirect3DSurface9* GetBackBuffer()
{
    return screenGetBackBuffer();
}

//-----------------------------------------------------------------------------
// Device State
//-----------------------------------------------------------------------------

void CheckCooperativeLevel(BOOL bHasFocus)
{
    D3DTestCooperativeLevel(bHasFocus);
}

void ReInitDevice()
{
    D3DReInit();
}

//-----------------------------------------------------------------------------
// Render States (Low-level)
//-----------------------------------------------------------------------------

void SetDepthWrite(BOOL enable)
{
    D3DSetDepthWrite(enable);
}

void SetDepthCompare(D3DCMPFUNC cmpFunc)
{
    D3DSetDepthCompare(cmpFunc);
}

void SetTranslucencyMode(TRANSLUCENCY_MODE transMode)
{
    D3DSetTranslucencyMode(transMode);
}

void SetColorKeying(BOOL enable)
{
    D3DSetColourKeying(enable);
}

void SetFogEnable(BOOL enable)
{
    pie_SetFogStatus(enable);
}

void SetFogColor(uint32_t color)
{
    pie_SetFogColour(color);
}

void SetFogRange(float start, float end)
{
    IDirect3DDevice9* pDevice = GetDevice();
    if (pDevice == nullptr)
        return;

    pDevice->SetRenderState(D3DRS_FOGSTART, *reinterpret_cast<DWORD*>(&start));
    pDevice->SetRenderState(D3DRS_FOGEND, *reinterpret_cast<DWORD*>(&end));
}

//-----------------------------------------------------------------------------
// Texture States
//-----------------------------------------------------------------------------

void SetTexture(IDirect3DTexture9* texture)
{
    IDirect3DDevice9* pDevice = GetDevice();
    if (pDevice == nullptr)
        return;

    pDevice->SetTexture(0, texture);
}

void SetTextureFilter(BOOL bilinear)
{
    IDirect3DDevice9* pDevice = GetDevice();
    if (pDevice == nullptr)
        return;

    D3DTEXTUREFILTERTYPE filter = bilinear ? D3DTEXF_LINEAR : D3DTEXF_POINT;
    pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
    pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
}

//-----------------------------------------------------------------------------
// Drawing
//-----------------------------------------------------------------------------

void BeginScene()
{
    BeginSceneD3D();
}

void EndScene()
{
    EndSceneD3D();
}

void Present(BOOL clear)
{
    screenFlip(clear);
}

void DrawPrimitive(int numVerts, const RenderVertex* vertices)
{
    // Cast RenderVertex to D3D9TLVERTEX - they have the same layout
    D3DDrawPoly(numVerts, reinterpret_cast<D3D9TLVERTEX*>(const_cast<RenderVertex*>(vertices)));
}

//-----------------------------------------------------------------------------
// Queries
//-----------------------------------------------------------------------------

D3DFORMAT GetBackBufferFormat()
{
    return screenGetBackBufferFormat();
}

D3DFORMAT GetDepthFormat()
{
    return screenGetDepthFormat();
}

void GetDeviceCaps(D3DCAPS9* caps)
{
    IDirect3DDevice9* pDevice = GetDevice();
    if (pDevice != nullptr && caps != nullptr)
    {
        pDevice->GetDeviceCaps(caps);
    }
}

//-----------------------------------------------------------------------------
// Mode Initialization (moved from D3dmode.cpp)
//-----------------------------------------------------------------------------

BOOL InitializeMode()
{
    // Initialize D3D info
    g_sD3Dinfo.bZBufferOn = TRUE;
    g_sD3Dinfo.bAlphaKey = FALSE;

    // Get screen dimensions
    UDWORD width = pie_GetVideoBufferWidth();
    UDWORD height = pie_GetVideoBufferHeight();

    // Set surface attributes
    rendSurface.buffer = nullptr;
    rendSurface.flags = REND_SURFACE_SCREEN;
    rendSurface.size = width * height;
    rendSurface.width = width;
    rendSurface.height = height;
    rendSurface.xcentre = width >> 1;
    rendSurface.ycentre = height >> 1;
    rendSurface.clip.left = 0;
    rendSurface.clip.top = 0;
    rendSurface.clip.right = width;
    rendSurface.clip.bottom = height;
    rendSurface.xpshift = 10;
    rendSurface.ypshift = 10;

    DBPRINTF(("DX9Context::InitializeMode: rendSurface initialized - width=%d height=%d\n",
        rendSurface.width, rendSurface.height));

    // Initialize scan table
    for (int i = 0; i < iV_SCANTABLE_MAX; i++)
        rendSurface.scantable[i] = i * width;

    g_ScreenMode = screenGetMode();

    return InitD3D(&g_sD3Dinfo);
}

void ShutdownMode()
{
    ShutDownD3D();
}

void BeginRender()
{
    // Check whether need to restart due to mode change
    if (g_ScreenMode != screenGetMode())
    {
        D3DReInit();
        g_ScreenMode = screenGetMode();
    }

    BeginSceneD3D();
}

void EndRender()
{
    EndSceneD3D();
}

} // namespace DX9Context

//-----------------------------------------------------------------------------
// Legacy function exports (for compatibility with existing code)
// These will be removed once all callers are updated
//-----------------------------------------------------------------------------

iBool _mode_D3D(void)
{
    return DX9Context::InitializeMode();
}

void _close_D3D(void)
{
    DX9Context::ShutdownMode();
}

void _renderBegin_D3D(void)
{
    DX9Context::BeginRender();
}

void _renderEnd_D3D(void)
{
    DX9Context::EndRender();
}

// Empty stub - kept for compatibility, does nothing
void TransBoxFill_D3D(UDWORD a, UDWORD b, UDWORD c, UDWORD d)
{
    // Intentionally empty - this function is obsolete
}
