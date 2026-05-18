/*
 * Screen.cpp
 *
 * DirectX 12 Display System Implementation
 * Handles device creation, present, and screen management
 */
#include "pch.h"
#include "FrameInt.h"
#include "Renderer.h"
#include "rendmode.h"
#include "ivisdef.h"
#include "GraphicsCore.h"
#include "DX12DrawLayer.h"

/* The Current screen size and bit depth */
uint32_t screenWidth = 0;
uint32_t screenHeight = 0;
uint32_t screenDepth = 0;

/* The current screen mode (full screen/windowed) */
SCREEN_MODE screenMode = SCREEN_WINDOWED;

/* Which mode (of operation) the library is running in */
DISPLAY_MODES displayMode;

/* The handle for the main application window */
extern HWND hWndMain;

// The current flip state
FLIP_STATE screenFlipState;

// The critical section for the screen flipping
CRITICAL_SECTION sScreenFlipCritical;

// The semaphore for the screen flipping
HANDLE hScreenFlipSemaphore;

static bool bBackDrop = false;

// DX12: backdrop texture as a DX12DrawLayer registry index (-1 == none).
static int g_dx12BackdropTexture = -1;

//fog
uint32_t fogColour = 0;

/*
 * SetupWindowForMode
 *
 * Configure window style for windowed or fullscreen mode
 */
static void SetupWindowForMode(bool fullScreen, uint32_t width, uint32_t height)
{
  /* A window that fills the desktop is treated as borderless full-screen,
     even when the D3D device itself stays in windowed mode. This keeps the
     style consistent with the borderless window created in winInitApp. */
  const bool bBorderless = fullScreen
    || (static_cast<int>(width) >= GetSystemMetrics(SM_CXSCREEN)
        && static_cast<int>(height) >= GetSystemMetrics(SM_CYSCREEN));

  if (bBorderless)
  {
    /* Make the app window completely undecorated for fullscreen */
    (void)SetWindowLong(hWndMain, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    (void)SetWindowLong(hWndMain, GWL_EXSTYLE, 0);
    (void)SetWindowPos(hWndMain, HWND_TOP, 0, 0, width, height,
                       SWP_FRAMECHANGED | SWP_SHOWWINDOW);
  }
  else
  {
    /* Reset the style of the window to have title bars, etc. */
    (void)SetWindowLong(hWndMain, GWL_STYLE, WIN_STYLE);
    (void)SetWindowLong(hWndMain, GWL_EXSTYLE, WIN_EXSTYLE);

    /* Get the actual size of window we want (including title bar) */
    RECT sWinSize;
    (void)SetRect(&sWinSize, 0, 0, width, height);
    (void)AdjustWindowRectEx(&sWinSize, WIN_STYLE, false, WIN_EXSTYLE);

    sWinSize.right -= sWinSize.left;
    sWinSize.left = 0;
    sWinSize.bottom -= sWinSize.top;
    sWinSize.top = 0;

    (void)SetWindowPos(hWndMain, nullptr, 0, 0, sWinSize.right, sWinSize.bottom,
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    (void)SetWindowPos(hWndMain, HWND_NOTOPMOST, 0, 0, 0, 0,
                       SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOCOPYBITS);
  }
}

/*
 * PrepareDX12Frame
 *
 * DX12 frame setup: open the command list, bind and clear the back buffer and
 * begin the draw layer's frame. Mirrors the "clear for the next frame" tail of
 * the DX9 screenFlip. Used only when the renderer mode is DX12.
 */
static void PrepareDX12Frame()
{
  using namespace Neuron::Graphics;
  Core::Prepare();

  auto* commandList = Core::GetCommandList();
  const D3D12_CPU_DESCRIPTOR_HANDLE rtv = Core::GetRenderTargetView();
  const D3D12_CPU_DESCRIPTOR_HANDLE dsv = Core::GetDepthStencilView();
  commandList->OMSetRenderTargets(1, &rtv, FALSE, &dsv);

  const float clearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  commandList->ClearRenderTargetView(rtv, clearColor, 0, nullptr);
  commandList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

  DX12DrawLayer::BeginFrame();

  // Draw the menu backdrop (if loaded) as a full-screen quad behind the UI.
  if (bBackDrop && g_dx12BackdropTexture >= 0)
    DX12DrawLayer::DrawQuad(0.0f, 0.0f, static_cast<float>(screenWidth), static_cast<float>(screenHeight),
                            0xFFFFFFFFu, DX12DrawLayer::BlendMode::Opaque, g_dx12BackdropTexture);
}

/* Initialize the display system */
bool screenInitialize(uint32_t width, uint32_t height, uint32_t bitDepth, bool fullScreen, bool bVidMem, bool bDDraw, HWND hWindow)
{
  /* Store the screen information */
  screenWidth = width;
  screenHeight = height;
  screenDepth = bitDepth;

  hWndMain = hWindow;

  /* Setup window for the requested mode */
  SetupWindowForMode(fullScreen, width, height);

  screenMode = fullScreen ? SCREEN_FULLSCREEN : SCREEN_WINDOWED;
  displayMode = MODE_BOTH;

  /* Initialize the render surface. Critical for PIE clipping and for the 3D
     projection (rendSurface.xcentre / xpshift). */
  rendSurface.width = width;
  rendSurface.height = height;
  rendSurface.xcentre = width / 2;
  rendSurface.ycentre = height / 2;
  rendSurface.xpshift = 10;  // Perspective shift for X (1 << 10 = 1024)
  rendSurface.ypshift = 10;  // Perspective shift for Y (1 << 10 = 1024)
  rendSurface.clip.left = 0;
  rendSurface.clip.top = 0;
  rendSurface.clip.right = width - 1;
  rendSurface.clip.bottom = height - 1;
  rendSurface.usr = REND_D3D_RGB;
  rendSurface.flags = REND_SURFACE_SCREEN;
  rendSurface.buffer = nullptr;
  rendSurface.size = width * height;
  for (int i = 0; i < iV_SCANTABLE_MAX; i++)
    rendSurface.scantable[i] = i * width;

  DebugTrace("rendSurface initialized: {}x{}, clip=({},{})-({},{})\n",
             width, height,
             rendSurface.clip.left, rendSurface.clip.top,
             rendSurface.clip.right, rendSurface.clip.bottom);

  /* Bring up GraphicsCore and the DX12 draw layer. */
  try
  {
    Neuron::Graphics::Core::Startup();
    Neuron::Graphics::Core::SetWindow(hWindow, width, height);
    DX12DrawLayer::Initialize();
    PrepareDX12Frame(); // open the first frame
  }
  catch (...)
  {
    Fatal("screenInitialize: DirectX 12 initialisation failed");
    return false;
  }
  screenFlipState = FLIP_IDLE;
  return true;
}

/* Release the display system */
void screenShutDown(void)
{
  DX12DrawLayer::Shutdown();
  Neuron::Graphics::Core::Shutdown();
  DebugTrace("DX12: Shutdown complete\n");
}

/*
 * screenTestCooperativeLevel
 *
 * DX12 has no cooperative-level / lost-device concept.
 */
bool screenTestCooperativeLevel(void)
{
  return true;
}

/*
 * screenRestoreSurfaces
 *
 * Handle device lost/reset (no-op under DX12)
 */
void screenRestoreSurfaces(void)
{
  screenTestCooperativeLevel();
}

void screen_SetBackDrop(uint16_t* newBackDropBmp, uint32_t width, uint32_t height)
{
  UNUSEDPARAMETER(newBackDropBmp);
  UNUSEDPARAMETER(width);
  UNUSEDPARAMETER(height);
  bBackDrop = true;
}

void screen_StopBackDrop(void) { bBackDrop = false; }

void screen_RestartBackDrop(void) { bBackDrop = true; }

void screen_Upload(uint16_t* newBackDropBmp)
{
  if (newBackDropBmp == nullptr)
    return;
}

void screen_SetFogColour(uint32_t newFogColour)
{
  fogColour = newFogColour;
}

/* Release backdrop texture */
void screen_ReleaseBackDropTexture(void)
{
  g_dx12BackdropTexture = -1;
}

/* DX12: set the backdrop from a DX12DrawLayer texture-registry index */
void screen_SetBackDropTextureDX12(int textureIndex)
{
  g_dx12BackdropTexture = textureIndex;
  bBackDrop = true;
}

/* Flip back and front buffers (Present) */
void screenFlip(bool clearBackBuffer)
{
  UNUSEDPARAMETER(clearBackBuffer);

  using namespace Neuron::Graphics;
  // Present the frame just recorded, then open the next one.
  Core::GetGpuResourceStateTracker()->TransitionResource(Core::GetRenderTarget(), D3D12_RESOURCE_STATE_PRESENT, true);
  Core::Present();
  PrepareDX12Frame();
}

/* Swap between windowed and full screen mode */
void screenToggleMode(void)
{
  // DX12 windowed/fullscreen toggle not handled yet
}

SCREEN_MODE screenGetMode(void) { return screenMode; }

uint32_t screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue)
{
  /* Return an opaque 0xAARRGGBB colour */
  return 0xFF000000u
       | (static_cast<uint32_t>(red) << 16)
       | (static_cast<uint32_t>(green) << 8)
       | static_cast<uint32_t>(blue);
}
