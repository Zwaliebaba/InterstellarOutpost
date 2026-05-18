/*
 * Renderer.cpp
 *
 * Facade implementation for the unified rendering API.
 * Routes calls to IRenderBackend (DX9 or DX12).
 */
#include "pch.h"
#include "Renderer.h"
#include "DX12DrawLayer.h"

// Include existing PIE system headers
#include "pieMode.h"
#include "pieState.h"
#include "pieBlitFunc.h"
#include "pieClip.h"
#include "piedef.h"
#include "ivisdef.h"
#include "Transform.h"
#include "Screen.h"

uint16_t backDropBmp[BACKDROP_WIDTH * BACKDROP_HEIGHT * 2];

namespace Renderer
{

//-----------------------------------------------------------------------------
// Internal State
//-----------------------------------------------------------------------------

static uint32_t s_screenWidth = 640;
static uint32_t s_screenHeight = 480;
static IMAGEFILE* s_mouseImageFile = nullptr;
static uint16_t s_mouseImageID = 0;
//-----------------------------------------------------------------------------
// Lifecycle
//-----------------------------------------------------------------------------

bool Initialize(HWND hwnd, uint32_t width, uint32_t height, bool windowed)
{
    // DX12: Core and DX12DrawLayer are brought up by the DX12 frame owner.
    (void)hwnd;
    (void)windowed;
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
    // DX12: the DX12 frame owner tears down Core / DX12DrawLayer.
}

//-----------------------------------------------------------------------------
// Frame Management
//-----------------------------------------------------------------------------


void BeginFrame()
{
    // DX12: the frame is opened by PrepareDX12Frame / screenFlip.
}

void EndFrame()
{
    // DX12: the frame owner drives Core::Present.
}

void Present(ClearMode clearMode)
{
    (void)clearMode;
    // Present the frame recorded so far and open the next one.
    // screenFlip ignores its argument in DX12 mode (PrepareDX12Frame
    // always clears).
    screenFlip(true);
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
    // Stub: the DX9 backend was the fog state writer. DX12 fog is not yet
    // wired through this facade; retained as a no-op for existing callers.
    (void)enable;
}

void SetFogColor(uint32_t color)
{
    // Stub: the DX9 backend was the fog colour writer. DX12 fog is not yet
    // wired through this facade; retained as a no-op for existing callers.
    (void)color;
}

uint32_t GetFogColor()
{
    // Stub: no fog backend in DX12-only mode yet; return a neutral default.
    return 0;
}

bool IsFogEnabled()
{
    // Stub: no fog backend in DX12-only mode yet; report disabled.
    return false;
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
    DX12DrawLayer::DrawLine(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                            static_cast<float>(y1), 1.0f, color, DX12DrawLayer::BlendMode::Alpha);
}

void DrawBox(int x0, int y0, int x1, int y1, uint32_t color)
{
    DX12DrawLayer::DrawRectOutline(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                                   static_cast<float>(y1), 1.0f, color, DX12DrawLayer::BlendMode::Alpha);
}

void DrawFilledBox(int x0, int y0, int x1, int y1, uint32_t color)
{
    DX12DrawLayer::DrawQuad(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                            static_cast<float>(y1), color, DX12DrawLayer::BlendMode::Alpha);
}

void DrawFilledBoxIndex(int x0, int y0, int x1, int y1, uint32_t color)
{
    DrawFilledBox(x0, y0, x1, y1, color);
}

void DrawTransBox(int x0, int y0, int x1, int y1)
{
    DX12DrawLayer::DrawQuad(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                            static_cast<float>(y1), MAKE_COLOR_ARGB(128, 16, 16, 128),
                            DX12DrawLayer::BlendMode::Alpha);
}

void DrawTransBoxColored(int x0, int y0, int x1, int y1, uint32_t rgb, uint32_t transparency)
{
    DX12DrawLayer::DrawQuad(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1),
                            static_cast<float>(y1),
                            MAKE_COLOR_ARGB(transparency, COLOR_GET_R(rgb), COLOR_GET_G(rgb), COLOR_GET_B(rgb)),
                            DX12DrawLayer::BlendMode::Alpha);
}

void DrawImage(IMAGEFILE* imageFile, uint16_t imageID, int x, int y, uint32_t color)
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
}

void DrawImageTile(IMAGEFILE* imageFile, uint16_t imageID, int x, int y,
                   int srcX, int srcY, int width, int height)
{
    (void)srcX;
    (void)srcY;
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
  srand(static_cast<unsigned>(time(nullptr)));
  uint32_t chooser1 = rand() % 7;

  char backd[128];
  switch (screenType)
  {
    case SCREEN_RANDOMBDROP:
      sprintf(backd, "texpages\\bdrops\\0%u-bdrop.dds", (unsigned) (chooser1));
      break;
    case SCREEN_COVERMOUNT:
      sprintf(backd, "texpages\\bdrops\\demo-bdrop.dds");
      break;
    case SCREEN_MISSIONEND:
      sprintf(backd, "texpages\\bdrops\\missionend.dds");
      break;
    case SCREEN_SLIDE1:
      sprintf(backd, "texpages\\slides\\slide1.dds");
      break;
    case SCREEN_SLIDE2:
      sprintf(backd, "texpages\\slides\\slide2.dds");
      break;
    case SCREEN_SLIDE3:
      sprintf(backd, "texpages\\slides\\slide3.dds");
      break;
    case SCREEN_SLIDE4:
      sprintf(backd, "texpages\\slides\\slide4.dds");
      break;
    case SCREEN_SLIDE5:
      sprintf(backd, "texpages\\slides\\slide4.dds");// no slide5 asset, reuse slide4
      break;
    case SCREEN_CREDITS:
    default:
      sprintf(backd, "texpages\\bdrops\\credits.dds");
      break;
  }

  uint8_t *pData = nullptr;
  uint32_t dataSize = 0;
  if (!loadFile2(backd, &pData, &dataSize, true))
  {
    DebugTrace("pie_LoadBackDrop: failed to load '{}'", backd);
    return;
  }

  const int textureIndex = DX12DrawLayer::LoadTextureFromMemory(pData, dataSize);
  free(pData);
  if (textureIndex < 0)
  {
    DebugTrace("pie_LoadBackDrop: DX12 DDS load failed for '{}'", backd);
    return;
  }
  screen_SetBackDropTextureDX12(textureIndex);
}

void ResetBackdrop()
{
  screen_SetBackDrop(backDropBmp, BACKDROP_WIDTH, BACKDROP_HEIGHT);
}

} // namespace Renderer
