/*
 * Renderer.cpp
 *
 * Facade implementation for the unified rendering API.
 * Routes calls to IRenderBackend (DX9 or DX12).
 *
 * Part of the DX12 migration preparation - Phase 4: Facade Consolidation
 */
#include "pch.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "RenderTransforms.h"

// Include existing PIE system headers (for legacy compatibility during transition)
#include "pieMode.h"
#include "pieState.h"
#include "pieBlitFunc.h"
#include "pieClip.h"
#include "piedef.h"
#include "piePalette.h"
#include "pieMatrix.h"
#include "d3drender.h"
#include "Screen.h"

namespace Renderer
{

//-----------------------------------------------------------------------------
// Internal State
//-----------------------------------------------------------------------------

static IRenderBackend* s_pBackend = nullptr;
static uint32_t s_screenWidth = 640;
static uint32_t s_screenHeight = 480;
static uint32_t s_fogColor = 0;
static bool s_fogEnabled = false;
static bool s_fogCapability = false;
static IMAGEFILE* s_mouseImageFile = nullptr;
static uint16_t s_mouseImageID = 0;

//-----------------------------------------------------------------------------
// Lifecycle
//-----------------------------------------------------------------------------

BOOL Initialize(HWND hwnd, uint32_t width, uint32_t height, BOOL windowed, BOOL useDX12)
{
    if (s_pBackend)
        return TRUE; // Already initialized

    // Try DX12 if requested
    if (useDX12)
    {
        s_pBackend = CreateDX12Backend();
    }

    // Fall back to DX9
    if (!s_pBackend)
    {
        s_pBackend = CreateDX9Backend();
    }

    if (!s_pBackend)
        return FALSE;

    if (!s_pBackend->Initialize(hwnd, width, height, windowed != FALSE))
    {
        delete s_pBackend;
        s_pBackend = nullptr;
        return FALSE;
    }

    s_screenWidth = width;
    s_screenHeight = height;

    return TRUE;
}

BOOL InitializeLegacy(int32_t mode)
{
    // Legacy path - still uses PIE system
    // This allows gradual migration
    return pie_Initialize(mode);
}

void Shutdown()
{
    if (s_pBackend)
    {
        s_pBackend->Shutdown();
        delete s_pBackend;
        s_pBackend = nullptr;
    }

    // Also shutdown legacy PIE system if it was used
    pie_ShutDown();
}

IRenderBackend* GetBackend()
{
    return s_pBackend;
}

const BackendCaps* GetCaps()
{
    if (!s_pBackend)
        return nullptr;
    return &s_pBackend->GetCaps();
}

//-----------------------------------------------------------------------------
// Frame Management
//-----------------------------------------------------------------------------

void BeginFrame()
{
    if (s_pBackend)
    {
        s_pBackend->BeginFrame();
    }
    else
    {
        // Legacy fallback
        pie_GlobalRenderBegin();
    }
}

void EndFrame()
{
    if (s_pBackend)
    {
        s_pBackend->EndFrame();
    }
    else
    {
        // Legacy fallback
        pie_GlobalRenderEnd();
    }
}

void Present(ClearMode clearMode)
{
    if (s_pBackend)
    {
        // Clear based on mode
        switch (clearMode)
        {
            case ClearMode::Black:
                s_pBackend->Clear(true, true, 0x00000000, 1.0f);
                break;
            case ClearMode::Fog:
                s_pBackend->Clear(true, true, s_fogColor, 1.0f);
                break;
            case ClearMode::None:
            default:
                // No clear
                break;
        }
        s_pBackend->Present(true);
    }
    else
    {
        // Legacy fallback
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
}

//-----------------------------------------------------------------------------
// State Management
//-----------------------------------------------------------------------------

void SetDepthMode(DepthMode mode)
{
    if (s_pBackend)
    {
        // Create pipeline state with depth settings
        PipelineStateDesc desc;
        switch (mode)
        {
            case DepthMode::TestAndWrite:
                desc.depthEnable = true;
                desc.depthWriteEnable = true;
                desc.depthFunc = CompareFunc::LessEqual;
                break;
            case DepthMode::TestOnly:
                desc.depthEnable = true;
                desc.depthWriteEnable = false;
                desc.depthFunc = CompareFunc::LessEqual;
                break;
            case DepthMode::AlwaysWrite:
                desc.depthEnable = true;
                desc.depthWriteEnable = true;
                desc.depthFunc = CompareFunc::Always;
                break;
            case DepthMode::Disabled:
            default:
                desc.depthEnable = false;
                desc.depthWriteEnable = false;
                break;
        }
        PipelineStateHandle pso = s_pBackend->GetOrCreatePipelineState(desc);
        s_pBackend->SetPipelineState(pso);
    }
    else
    {
        // Legacy fallback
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
}

void SetBlendMode(BlendMode mode)
{
    if (s_pBackend)
    {
        PipelineStateDesc desc;
        switch (mode)
        {
            case BlendMode::Opaque:
                desc.blendEnable = false;
                break;
            case BlendMode::Alpha:
                desc.blendEnable = true;
                desc.srcBlend = BlendFactor::SrcAlpha;
                desc.destBlend = BlendFactor::InvSrcAlpha;
                break;
            case BlendMode::Additive:
                desc.blendEnable = true;
                desc.srcBlend = BlendFactor::SrcAlpha;
                desc.destBlend = BlendFactor::One;
                break;
            case BlendMode::Filter:
                desc.blendEnable = true;
                desc.srcBlend = BlendFactor::DestColor;
                desc.destBlend = BlendFactor::Zero;
                break;
        }
        PipelineStateHandle pso = s_pBackend->GetOrCreatePipelineState(desc);
        s_pBackend->SetPipelineState(pso);
    }
    else
    {
        // Legacy fallback - Map new BlendMode enum to legacy REND_MODE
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
}

void SetFogEnabled(BOOL enable)
{
    s_fogEnabled = (enable != FALSE);
    if (s_pBackend)
    {
        s_pBackend->SetFogEnabled(s_fogEnabled);
    }
    else
    {
        pie_SetFogStatus(enable);
    }
}

void SetFogColor(uint32_t color)
{
    s_fogColor = color;
    if (s_pBackend)
    {
        s_pBackend->SetFogColor(color);
    }
    else
    {
        pie_SetFogColour(color);
    }
}

uint32_t GetFogColor()
{
    return s_fogColor;
}

BOOL IsFogEnabled()
{
    return s_fogEnabled ? TRUE : FALSE;
}

void SetFogCapability(BOOL hasFog)
{
    s_fogCapability = (hasFog != FALSE);
    pie_EnableFog(hasFog);
}

void EnableFog(BOOL enable)
{
    // Only enable fog if capability is set
    if (s_fogCapability)
    {
        SetFogEnabled(enable);
    }
    pie_EnableFog(enable);
}

//-----------------------------------------------------------------------------
// Mouse Cursor
//-----------------------------------------------------------------------------

void SetMouseCursor(IMAGEFILE* imageFile, uint16_t imageID)
{
    s_mouseImageFile = imageFile;
    s_mouseImageID = imageID;
    pie_SetMouse(imageFile, imageID);
}

void DrawMouseCursor(int32_t x, int32_t y)
{
    pie_DrawMouse(x, y);
}

void SetTexturePage(int32_t pageIndex)
{
    // Legacy texture page system - will be replaced with TextureHandle
    pie_SetTexturePage(pageIndex);
}

void SetBilinearFilter(BOOL enable)
{
    if (s_pBackend)
    {
        SamplerDesc desc;
        desc.filter = enable ? FilterMode::Bilinear : FilterMode::Point;
        s_pBackend->SetSamplerState(0, desc);
    }
    else
    {
        pie_SetBilinear(enable);
    }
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

// Helper to convert palette color to ARGB
static uint32_t PaletteToARGB(uint32_t colorIndex)
{
    iColour* psPalette = pie_GetGamePal();
    if (psPalette)
    {
        return MAKE_COLOR_ARGB(255,
            psPalette[colorIndex].r,
            psPalette[colorIndex].g,
            psPalette[colorIndex].b);
    }
    return 0xFFFFFFFF;
}

void DrawLine(int x0, int y0, int x1, int y1, uint32_t color)
{
    if (s_pBackend)
    {
        uint32_t argbColor = PaletteToARGB(color);

        TransformedVertex vertices[2];
        vertices[0].x = static_cast<float>(x0);
        vertices[0].y = static_cast<float>(y0);
        vertices[0].z = 0.0f;
        vertices[0].rhw = 1.0f;
        vertices[0].diffuse = argbColor;
        vertices[0].specular = 0;
        vertices[0].u = 0.0f;
        vertices[0].v = 0.0f;

        vertices[1].x = static_cast<float>(x1);
        vertices[1].y = static_cast<float>(y1);
        vertices[1].z = 0.0f;
        vertices[1].rhw = 1.0f;
        vertices[1].diffuse = argbColor;
        vertices[1].specular = 0;
        vertices[1].u = 0.0f;
        vertices[1].v = 0.0f;

        s_pBackend->BindTexture(0, TextureHandle::Invalid());
        s_pBackend->DrawPrimitivesImmediate(PrimitiveTopology::LineList, vertices, 2);
    }
    else
    {
        pie_Line(x0, y0, x1, y1, color);
    }
}

void DrawBox(int x0, int y0, int x1, int y1, uint32_t color)
{
    if (s_pBackend)
    {
        // Draw 4 lines
        DrawLine(x0, y0, x1, y0, color);
        DrawLine(x1, y0, x1, y1, color);
        DrawLine(x1, y1, x0, y1, color);
        DrawLine(x0, y1, x0, y0, color);
    }
    else
    {
        pie_Box(x0, y0, x1, y1, color);
    }
}

void DrawFilledBox(int x0, int y0, int x1, int y1, uint32_t color)
{
    if (s_pBackend)
    {
        TransformedVertex vertices[4];
        float fx0 = static_cast<float>(x0);
        float fy0 = static_cast<float>(y0);
        float fx1 = static_cast<float>(x1);
        float fy1 = static_cast<float>(y1);

        for (int i = 0; i < 4; ++i)
        {
            vertices[i].z = 0.0f;
            vertices[i].rhw = 1.0f;
            vertices[i].diffuse = color;
            vertices[i].specular = 0;
            vertices[i].u = 0.0f;
            vertices[i].v = 0.0f;
        }

        vertices[0].x = fx0; vertices[0].y = fy0;
        vertices[1].x = fx1; vertices[1].y = fy0;
        vertices[2].x = fx1; vertices[2].y = fy1;
        vertices[3].x = fx0; vertices[3].y = fy1;

        s_pBackend->BindTexture(0, TextureHandle::Invalid());
        s_pBackend->DrawPrimitivesImmediate(PrimitiveTopology::TriangleFan, vertices, 4);
    }
    else
    {
        pie_BoxFill(x0, y0, x1, y1, color);
    }
}

void DrawFilledBoxIndex(int x0, int y0, int x1, int y1, uint8_t colorIndex)
{
    if (s_pBackend)
    {
        uint32_t argbColor = PaletteToARGB(colorIndex);
        DrawFilledBox(x0, y0, x1, y1, argbColor);
    }
    else
    {
        pie_BoxFillIndex(x0, y0, x1, y1, colorIndex);
    }
}

void DrawTransBox(int x0, int y0, int x1, int y1)
{
    if (s_pBackend)
    {
        // Semi-transparent box with default color
        uint32_t transColor = MAKE_COLOR_ARGB(128, 16, 16, 128);
        
        PipelineStateDesc desc;
        desc.blendEnable = true;
        desc.srcBlend = BlendFactor::SrcAlpha;
        desc.destBlend = BlendFactor::InvSrcAlpha;
        PipelineStateHandle pso = s_pBackend->GetOrCreatePipelineState(desc);
        s_pBackend->SetPipelineState(pso);
        
        DrawFilledBox(x0, y0, x1, y1, transColor);
    }
    else
    {
        pie_TransBoxFill(x0, y0, x1, y1);
    }
}

void DrawTransBoxColored(int x0, int y0, int x1, int y1, uint32_t rgb, uint32_t transparency)
{
    if (s_pBackend)
    {
        uint32_t transColor = MAKE_COLOR_ARGB(transparency, COLOR_GET_R(rgb), COLOR_GET_G(rgb), COLOR_GET_B(rgb));
        
        PipelineStateDesc desc;
        desc.blendEnable = true;
        desc.srcBlend = BlendFactor::SrcAlpha;
        desc.destBlend = BlendFactor::InvSrcAlpha;
        PipelineStateHandle pso = s_pBackend->GetOrCreatePipelineState(desc);
        s_pBackend->SetPipelineState(pso);
        
        DrawFilledBox(x0, y0, x1, y1, transColor);
    }
    else
    {
        pie_UniTransBoxFill(x0, y0, x1, y1, rgb, transparency);
    }
}

void DrawImage(IMAGEFILE* imageFile, uint16_t imageID, int x, int y)
{
    // Images still use legacy system during transition
    pie_ImageFileID(imageFile, imageID, x, y);
}

void DrawImageTile(IMAGEFILE* imageFile, uint16_t imageID, int x, int y,
                   int srcX, int srcY, int width, int height)
{
    // Images still use legacy system during transition
    pie_ImageFileIDTile(imageFile, imageID, x, y, srcX, srcY, width, height);
}

//-----------------------------------------------------------------------------
// 3D Drawing
//-----------------------------------------------------------------------------

void Draw3DShape(iIMDShape* shape, int frame, int team,
                 uint32_t color, uint32_t specular,
                 int pieFlag, int pieFlagData)
{
    // 3D shapes still use legacy system during transition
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

void SetScreenSize(uint32_t width, uint32_t height)
{
    s_screenWidth = width;
    s_screenHeight = height;
    pie_SetVideoBufferWidth(width);
    pie_SetVideoBufferHeight(height);
}

uint32_t GetScalingFactor()
{
    return pie_GetResScalingFactor();
}

void SetGeometricOffset(int32_t x, int32_t y)
{
    pie_SetGeometricOffset(x, y);
    RenderTransforms::Get().SetGeometricOffset(x, y);
}

//-----------------------------------------------------------------------------
// Transform Stack
//-----------------------------------------------------------------------------

void PushMatrix()
{
    RenderTransforms::Get().PushMatrix();
}

void PopMatrix()
{
    RenderTransforms::Get().PopMatrix();
}

void Translate(int32_t x, int32_t y, int32_t z)
{
    RenderTransforms::Get().Translate(x, y, z);
}

void RotateX(int32_t angle)
{
    RenderTransforms::Get().RotateX(angle);
}

void RotateY(int32_t angle)
{
    RenderTransforms::Get().RotateY(angle);
}

void RotateZ(int32_t angle)
{
    RenderTransforms::Get().RotateZ(angle);
}

int32_t RotateProject(int32_t x, int32_t y, int32_t z, int32_t* outX, int32_t* outY)
{
    iVector v3d;
    iPoint v2d;
    v3d.x = x;
    v3d.y = y;
    v3d.z = z;
    int32_t depth = pie_RotProj(&v3d, &v2d);
    if (outX) *outX = v2d.x;
    if (outY) *outY = v2d.y;
    return depth;
}


//-----------------------------------------------------------------------------
// Backdrop/Background
//-----------------------------------------------------------------------------

void LoadBackdrop(SCREENTYPE screenType)
{
    // Still uses legacy system
    pie_LoadBackDrop(screenType, FALSE);
}

void ResetBackdrop()
{
    pie_ResetBackDrop();
}

//-----------------------------------------------------------------------------
// Resource Management (new API)
//-----------------------------------------------------------------------------

TextureHandle CreateTexture(const TextureDesc& desc)
{
    if (s_pBackend)
    {
        return s_pBackend->CreateTexture(desc);
    }
    return TextureHandle::Invalid();
}

void DestroyTexture(TextureHandle handle)
{
    if (s_pBackend)
    {
        s_pBackend->DestroyTexture(handle);
    }
}

void BindTexture(uint32_t slot, TextureHandle handle)
{
    if (s_pBackend)
    {
        s_pBackend->BindTexture(slot, handle);
    }
}

//-----------------------------------------------------------------------------
// Pipeline State (new API)
//-----------------------------------------------------------------------------

PipelineStateHandle GetPipelineState(const PipelineStateDesc& desc)
{
    if (s_pBackend)
    {
        return s_pBackend->GetOrCreatePipelineState(desc);
    }
    return PipelineStateHandle::Invalid();
}

void SetPipelineState(PipelineStateHandle handle)
{
    if (s_pBackend)
    {
        s_pBackend->SetPipelineState(handle);
    }
}

//-----------------------------------------------------------------------------
// Immediate Drawing (new API)
//-----------------------------------------------------------------------------

void DrawVertices(PrimitiveTopology topology,
                  const TransformedVertex* vertices,
                  uint32_t vertexCount)
{
    if (s_pBackend && vertices && vertexCount > 0)
    {
        s_pBackend->DrawPrimitivesImmediate(topology, vertices, vertexCount);
    }
}

} // namespace Renderer
