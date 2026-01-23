/*
 * Renderer.cpp
 *
 * Facade implementation for the unified rendering API.
 * This wraps the existing pie_* functions to provide a clean interface.
 *
 * Part of the PIE/DX9 simplification effort - Phase 3: Consolidation
 */
#include "pch.h"
#include "Renderer.h"

// Include existing PIE system headers
#include "pieMode.h"
#include "pieState.h"
#include "pieBlitFunc.h"
#include "pieClip.h"
#include "piedef.h"      // Contains pie_Draw3DShape declaration
#include "d3drender.h"
#include "Screen.h"

// Include new consolidated modules
#include "DX9Context.h"
#include "TextureManager.h"

namespace Renderer
{

//-----------------------------------------------------------------------------
// Lifecycle
//-----------------------------------------------------------------------------

BOOL Initialize(int32_t mode)
{
    return pie_Initialize(mode);
}

void Shutdown()
{
    pie_ShutDown();
}

//-----------------------------------------------------------------------------
// Frame Management
//-----------------------------------------------------------------------------

void BeginFrame()
{
    pie_GlobalRenderBegin();
}

void EndFrame()
{
    pie_GlobalRenderEnd();
}

void Present(ClearMode clearMode)
{
    // Map new ClearMode enum to legacy CLEAR_MODE
    CLEAR_MODE legacyClear;
    switch (clearMode)
    {
        case ClearMode::None:
            legacyClear = CLEAR_OFF;
            break;
        case ClearMode::Black:
            legacyClear = CLEAR_BLACK;
            break;
        case ClearMode::Fog:
            legacyClear = CLEAR_FOG;
            break;
        default:
            legacyClear = CLEAR_BLACK;
            break;
    }
    pie_ScreenFlip(legacyClear);
}

//-----------------------------------------------------------------------------
// State Management
//-----------------------------------------------------------------------------

void SetDepthMode(DepthMode mode)
{
    // Map new DepthMode enum to legacy DEPTH_MODE
    DEPTH_MODE legacyDepth;
    switch (mode)
    {
        case DepthMode::TestAndWrite:
            legacyDepth = DEPTH_CMP_LEQ_WRT_ON;
            break;
        case DepthMode::TestOnly:
            legacyDepth = DEPTH_CMP_LEQ_WRT_OFF;
            break;
        case DepthMode::AlwaysWrite:
            legacyDepth = DEPTH_CMP_ALWAYS_WRT_ON;
            break;
        case DepthMode::Disabled:
            legacyDepth = DEPTH_CMP_ALWAYS_WRT_OFF;
            break;
        default:
            legacyDepth = DEPTH_CMP_LEQ_WRT_ON;
            break;
    }
    pie_SetDepthBufferStatus(legacyDepth);
}

void SetBlendMode(BlendMode mode)
{
    // Map new BlendMode enum to legacy REND_MODE
    // The existing system uses pie_SetRendMode with complex mode combinations
    switch (mode)
    {
        case BlendMode::Opaque:
            pie_SetRendMode(REND_GOURAUD_TEX);
            break;
        case BlendMode::Alpha:
            pie_SetRendMode(REND_ALPHA_TEX);
            break;
        case BlendMode::Additive:
            pie_SetRendMode(REND_ADDITIVE_TEX);
            break;
        case BlendMode::Filter:
            pie_SetRendMode(REND_FILTER_FLAT);
            break;
    }
}

void SetFogEnabled(BOOL enable)
{
    pie_SetFogStatus(enable);
}

void SetFogColor(uint32_t color)
{
    pie_SetFogColour(color);
}

uint32_t GetFogColor()
{
    return pie_GetFogColour();
}

BOOL IsFogEnabled()
{
    return pie_GetFogStatus();
}

void SetTexturePage(int32_t pageIndex)
{
    pie_SetTexturePage(pageIndex);
}

void SetBilinearFilter(BOOL enable)
{
    pie_SetBilinear(enable);
}

BOOL GetBilinearFilter()
{
    return pie_GetBilinear();
}

void SetColor(uint32_t color)
{
    pie_SetColour(color);
}

uint32_t GetColor()
{
    return pie_GetColour();
}

//-----------------------------------------------------------------------------
// 2D Drawing
//-----------------------------------------------------------------------------

void DrawLine(int x0, int y0, int x1, int y1, uint32_t color)
{
    pie_Line(x0, y0, x1, y1, color);
}

void DrawBox(int x0, int y0, int x1, int y1, uint32_t color)
{
    pie_Box(x0, y0, x1, y1, color);
}

void DrawFilledBox(int x0, int y0, int x1, int y1, uint32_t color)
{
    pie_BoxFill(x0, y0, x1, y1, color);
}

void DrawFilledBoxIndex(int x0, int y0, int x1, int y1, uint8_t colorIndex)
{
    pie_BoxFillIndex(x0, y0, x1, y1, colorIndex);
}

void DrawTransBox(int x0, int y0, int x1, int y1)
{
    pie_TransBoxFill(x0, y0, x1, y1);
}

void DrawTransBoxColored(int x0, int y0, int x1, int y1, uint32_t rgb, uint32_t transparency)
{
    pie_UniTransBoxFill(x0, y0, x1, y1, rgb, transparency);
}

void DrawImage(IMAGEFILE* imageFile, uint16_t imageID, int x, int y)
{
    pie_ImageFileID(imageFile, imageID, x, y);
}

void DrawImageTile(IMAGEFILE* imageFile, uint16_t imageID, int x, int y,
                   int srcX, int srcY, int width, int height)
{
    pie_ImageFileIDTile(imageFile, imageID, x, y, srcX, srcY, width, height);
}

//-----------------------------------------------------------------------------
// 3D Drawing
//-----------------------------------------------------------------------------

void Draw3DShape(iIMDShape* shape, int frame, int team,
                 uint32_t color, uint32_t specular,
                 int pieFlag, int pieFlagData)
{
    pie_Draw3DShape(shape, frame, team, color, specular, pieFlag, pieFlagData);
}

//-----------------------------------------------------------------------------
// Screen Queries
//-----------------------------------------------------------------------------

uint32_t GetScreenWidth()
{
    return pie_GetVideoBufferWidth();
}

uint32_t GetScreenHeight()
{
    return pie_GetVideoBufferHeight();
}

uint32_t GetScalingFactor()
{
    return pie_GetResScalingFactor();
}

//-----------------------------------------------------------------------------
// Backdrop/Background
//-----------------------------------------------------------------------------

void LoadBackdrop(SCREENTYPE screenType)
{
    pie_LoadBackDrop(screenType, FALSE);
}

void ResetBackdrop()
{
    pie_ResetBackDrop();
}

//-----------------------------------------------------------------------------
// Direct DX9 Access
//-----------------------------------------------------------------------------

IDirect3DDevice9* GetDevice()
{
    return DX9Context::GetDevice();
}

IDirect3D9* GetD3D()
{
    return DX9Context::GetD3D();
}

} // namespace Renderer
