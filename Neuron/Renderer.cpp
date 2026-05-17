/*
 * Renderer.cpp
 *
 * Facade implementation for the unified rendering API.
 * Routes calls to IRenderBackend (DX9 or DX12).
 */
#include "pch.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "DX12DrawLayer.h"

// Include existing PIE system headers
#include "pieMode.h"
#include "pieState.h"
#include "pieBlitFunc.h"
#include "pieClip.h"
#include "piedef.h"
#include "ivisdef.h"
#include "Transform.h"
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
static IMAGEFILE* s_mouseImageFile = nullptr;
static uint16_t s_mouseImageID = 0;
static RenderMode s_mode = RenderMode::DX9;

//-----------------------------------------------------------------------------
// Renderer mode
//-----------------------------------------------------------------------------

void SetRenderMode(RenderMode mode)
{
    s_mode = mode;
}

RenderMode GetRenderMode()
{
    return s_mode;
}

//-----------------------------------------------------------------------------
// Lifecycle
//-----------------------------------------------------------------------------

bool Initialize(HWND hwnd, uint32_t width, uint32_t height, bool windowed)
{
    if (s_mode == RenderMode::DX12)
    {
        // DX12: Core and DX12DrawLayer are brought up by the DX12 frame owner.
        s_screenWidth = width;
        s_screenHeight = height;
        return true;
    }

    if (s_pBackend)
        return true; // Already initialized

    s_pBackend = CreateDX9Backend();

    if (!s_pBackend)
        return false;

    if (!s_pBackend->Initialize(hwnd, width, height, windowed != false))
    {
        delete s_pBackend;
        s_pBackend = nullptr;
        return false;
    }

    s_screenWidth = width;
    s_screenHeight = height;

    return true;
}

bool InitializeLegacy(int32_t mode)
{
    return pie_Initialize(mode);
}

void Shutdown()
{
    if (s_mode == RenderMode::DX12)
        return;

    if (s_pBackend)
    {
        s_pBackend->Shutdown();
        delete s_pBackend;
        s_pBackend = nullptr;
    }

    pie_ShutDown();
}

IRenderBackend* GetBackend()
{
    return s_pBackend;
}

DX9Backend* GetDX9Backend()
{
    // Dynamic cast to DX9Backend - returns nullptr if not DX9
    return dynamic_cast<DX9Backend*>(s_pBackend);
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
    if (s_mode == RenderMode::DX12)
    {
        DX12DrawLayer::BeginFrame();
        return;
    }

    if (s_pBackend)
    {
        s_pBackend->BeginFrame();
    }
}

void EndFrame()
{
    if (s_mode == RenderMode::DX12)
        return; // the DX12 frame owner drives Core::Present

    if (s_pBackend)
    {
        s_pBackend->EndFrame();
    }
}

void Present(ClearMode clearMode)
{
    if (s_mode == RenderMode::DX12)
        return; // the DX12 frame owner drives Core::Present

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
    pie_SetBlendMode(mode);
}

void SetFogEnabled(bool enable)
{
    if (s_pBackend)
    {
        s_pBackend->SetFogEnabled(enable != false);
    }
}

void SetFogColor(uint32_t color)
{
    // Apply legacy fog-capability conversion here so PIE no longer has to
    // round-trip back into this function. PIE still owns the capability flag
    // itself (pie_SetFogCap / pie_GetFogCap) as gameplay-facing state.
    switch (pie_GetFogCap())
    {
        case FOG_CAP_GREY:
        {
            uint32_t grey = (color & 0xff)
                          + ((color >> 8) & 0xff)
                          + ((color >> 16) & 0xff);
            grey = (grey / 3) & 0xff;
            color = grey | (grey << 8) | (grey << 16);
            break;
        }
        case FOG_CAP_NO:
            color = 0;
            break;
        default:
            break;
    }

    if (s_pBackend)
    {
        s_pBackend->SetFogColor(color);
    }
}

uint32_t GetFogColor()
{
    return s_pBackend ? s_pBackend->GetFogColor() : 0;
}

bool IsFogEnabled()
{
    return (s_pBackend && s_pBackend->GetFogEnabled()) ? true : false;
}

void SetFogCapability(bool hasFog)
{
    pie_SetFogCap(hasFog != false ? FOG_CAP_COLOURED : FOG_CAP_NO);
    if (hasFog == false)
    {
        SetFogEnabled(false);
    }
    pie_EnableFog(hasFog);
}

void EnableFog(bool enable)
{
    const bool hasFogCapability = (pie_GetFogCap() != FOG_CAP_NO) ? true : false;
    if (hasFogCapability)
    {
        SetFogEnabled(enable);
    }
    else if (!enable)
    {
        SetFogEnabled(false);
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
    pie_SetTexturePage(pageIndex);
}

void SetBilinearFilter(bool enable)
{
    // Route through PIE so the DX9 fixed-function sampler path and
    // pie_GetBilinear() (read back by GetBilinearFilter()) stay consistent.
    pie_SetBilinear(enable);
}


bool GetBilinearFilter()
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
    if (s_mode == RenderMode::DX12)
    {
        DX12DrawLayer::DrawLine(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                                static_cast<float>(y1), 1.0f, color, DX12DrawLayer::BlendMode::Alpha);
        return;
    }

    if (s_pBackend)
    {
        uint32_t argbColor = color;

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
    if (s_mode == RenderMode::DX12)
    {
        DX12DrawLayer::DrawRectOutline(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                                       static_cast<float>(y1), 1.0f, color, DX12DrawLayer::BlendMode::Alpha);
        return;
    }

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
    if (s_mode == RenderMode::DX12)
    {
        DX12DrawLayer::DrawQuad(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                                static_cast<float>(y1), color, DX12DrawLayer::BlendMode::Alpha);
        return;
    }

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

void DrawFilledBoxIndex(int x0, int y0, int x1, int y1, uint32_t color)
{
    if (s_mode == RenderMode::DX12)
    {
        DrawFilledBox(x0, y0, x1, y1, color);
        return;
    }

    if (s_pBackend)
    {
        DrawFilledBox(x0, y0, x1, y1, color);
    }
    else
    {
        pie_BoxFillIndex(x0, y0, x1, y1, color);
    }
}

void DrawTransBox(int x0, int y0, int x1, int y1)
{
    if (s_mode == RenderMode::DX12)
    {
        DX12DrawLayer::DrawQuad(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                                static_cast<float>(y1), MAKE_COLOR_ARGB(128, 16, 16, 128),
                                DX12DrawLayer::BlendMode::Alpha);
        return;
    }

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
    if (s_mode == RenderMode::DX12)
    {
        DX12DrawLayer::DrawQuad(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                                static_cast<float>(y1),
                                MAKE_COLOR_ARGB(transparency, COLOR_GET_R(rgb), COLOR_GET_G(rgb), COLOR_GET_B(rgb)),
                                DX12DrawLayer::BlendMode::Alpha);
        return;
    }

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

void DrawImage(IMAGEFILE* imageFile, uint16_t imageID, int x, int y, uint32_t color)
{
    if (s_mode == RenderMode::DX12)
    {
        if (imageFile && imageID < imageFile->Header.NumImages)
        {
            const IMAGEDEF& image = imageFile->ImageDefs[imageID];
            const int page = imageFile->TPageIDs[image.TPageID];
            const float left = static_cast<float>(x + image.XOffset);
            const float top = static_cast<float>(y + image.YOffset);
            DX12DrawLayer::DrawImageRegion(page, image.Tu, image.Tv, image.Width, image.Height, left, top,
                                           left + image.Width, top + image.Height, color,
                                           DX12DrawLayer::BlendMode::Alpha);
        }
        return;
    }
    pie_ImageFileID(imageFile, imageID, x, y);
}

void DrawImageTile(IMAGEFILE* imageFile, uint16_t imageID, int x, int y,
                   int srcX, int srcY, int width, int height)
{
    if (s_mode == RenderMode::DX12)
    {
        if (imageFile && imageID < imageFile->Header.NumImages)
        {
            const IMAGEDEF& image = imageFile->ImageDefs[imageID];
            const int page = imageFile->TPageIDs[image.TPageID];
            // First pass: stretch the image over the tile rectangle; exact
            // repeat-tiling is a later refinement.
            DX12DrawLayer::DrawImageRegion(page, image.Tu, image.Tv, image.Width, image.Height,
                                           static_cast<float>(x), static_cast<float>(y),
                                           static_cast<float>(x + width), static_cast<float>(y + height),
                                           0xFFFFFFFFu, DX12DrawLayer::BlendMode::Alpha);
        }
        return;
    }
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
    Transform::SetScreenCenter(x, y);
}

//-----------------------------------------------------------------------------
// Transform Stack - Direct calls to Transform
//-----------------------------------------------------------------------------

void PushMatrix()
{
    Transform::Push();
}

void PopMatrix()
{
    Transform::Pop();
}

void Translate(int32_t x, int32_t y, int32_t z)
{
    Transform::Translate(x, y, z);
}

void RotateX(int32_t angle)
{
    Transform::RotateX(angle);
}

void RotateY(int32_t angle)
{
    Transform::RotateY(angle);
}

void RotateZ(int32_t angle)
{
    Transform::RotateZ(angle);
}

int32_t RotateProject(int32_t x, int32_t y, int32_t z, int32_t* outX, int32_t* outY)
{
    iVector v3d;
    iPoint v2d;
    v3d.x = x;
    v3d.y = y;
    v3d.z = z;
    int32_t depth = Transform::Project(&v3d, &v2d);
    if (outX) *outX = v2d.x;
    if (outY) *outY = v2d.y;
    return depth;
}


//-----------------------------------------------------------------------------
// Backdrop/Background
//-----------------------------------------------------------------------------

void LoadBackdrop(SCREENTYPE screenType)
{
    pie_LoadBackDrop(screenType, false);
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
