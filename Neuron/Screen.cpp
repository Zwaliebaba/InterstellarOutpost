/*
 * Screen.cpp
 *
 * DirectX 9 Display System Implementation
 * Handles device creation, present, and screen management
 *
 * NOTE: Device ownership is in DX9Backend (via Renderer).
 * This file maintains backward compatibility with existing code.
 */
#include "pch.h"
#include "FrameInt.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "d3drender.h"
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

/*
 * LEGACY COMPATIBILITY:
 * Public Screen.cpp accessors still forward to DX9Backend for older call sites.
 * Screen.cpp itself no longer caches duplicate D3D objects.
 */

/* Back buffer and depth format */
static D3DFORMAT g_BackBufferFormat = D3DFMT_X8R8G8B8;
static D3DFORMAT g_DepthFormat = D3DFMT_D16;

// The current flip state
FLIP_STATE screenFlipState;

// The critical section for the screen flipping
CRITICAL_SECTION sScreenFlipCritical;

// The semaphore for the screen flipping
HANDLE hScreenFlipSemaphore;

//backDrop
#define BACKDROP_WIDTH	640
#define BACKDROP_HEIGHT	480

static uint16_t* pBackDropData = nullptr;
static bool bBackDrop = false;
static IDirect3DTexture9* pBackDropTexture = nullptr;
static bool bBackDropTextureDirty = true;

// DX12: backdrop texture as a DX12DrawLayer registry index (-1 == none).
static int g_dx12BackdropTexture = -1;

// Vertex structure for backdrop quad
struct BACKDROP_VERTEX
{
  float x, y, z, rhw;
  float u, v;
};
#define BACKDROP_FVF (D3DFVF_XYZRHW | D3DFVF_TEX1)

//fog
D3DCOLOR fogColour = 0;

/* flag forcing buffers into video memory */
static bool g_bVidMem;

static uint32_t backDropWidth = BACKDROP_WIDTH;
static uint32_t backDropHeight = BACKDROP_HEIGHT;

static void SyncPresentFormatsFromBackend(DX9Backend* backend)
{
  if (!backend)
    return;

  const D3DPRESENT_PARAMETERS& presentParams = backend->GetPresentParams();
  g_BackBufferFormat = presentParams.BackBufferFormat;
  g_DepthFormat = presentParams.AutoDepthStencilFormat;
}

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
  screenDepth = bitDepth;  /* Note: DX9 uses 32-bit color, this is kept for compatibility */

  hWndMain = hWindow;
  g_bVidMem = bVidMem;

  /* Setup window for the requested mode */
  SetupWindowForMode(fullScreen, width, height);

  screenMode = fullScreen ? SCREEN_FULLSCREEN : SCREEN_WINDOWED;
  displayMode = MODE_BOTH;

  /* Initialize the render surface. Critical for PIE clipping and for the 3D
     projection (rendSurface.xcentre / xpshift) -- both render modes need it,
     so it must run before the DX12 early-return below. */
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

  /* DirectX 12 path (DX12 migration Phase 2c): bring up GraphicsCore and the
     DX12 draw layer instead of the DX9 device. */
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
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

  /*
   * Initialize via Renderer (which creates DX9Backend)
   */
  if (!Renderer::Initialize(hWindow, width, height, !fullScreen))
  {
    /* Try the other mode if the requested mode failed */
    if (fullScreen)
    {
      DebugTrace("D3D9: Fullscreen failed, trying windowed via Renderer\n");
      screenMode = SCREEN_WINDOWED;
      SetupWindowForMode(false, width, height);
      if (!Renderer::Initialize(hWindow, width, height, true))
      {
        return false;
      }
    }
    else
    {
      DebugTrace("D3D9: Windowed failed, trying fullscreen via Renderer\n");
      screenMode = SCREEN_FULLSCREEN;
      SetupWindowForMode(true, width, height);
      if (!Renderer::Initialize(hWindow, width, height, false))
      {
        return false;
      }
    }
  }

  /* Get DX9Backend for compatibility access */
  DX9Backend* backend = Renderer::GetDX9Backend();
  if (!backend)
  {
    Fatal("screenInitialize: Failed to get DX9Backend");
    return false;
  }

  SyncPresentFormatsFromBackend(backend);

  /* Initialize the remaining legacy DX9 helper state */
  D3DINFO d3dInfo = {};
  d3dInfo.bZBufferOn = true;
  d3dInfo.bAlphaKey = true;
  if (!InitD3D(&d3dInfo))
  {
    Fatal("screenInitialize: InitD3D failed");
    return false;
  }

  /* NOTE: RenderStateManager removed - using direct D3D calls for state management */

  /* Initialize synchronization */
  screenFlipState = FLIP_IDLE;
  InitializeCriticalSection(&sScreenFlipCritical);
  hScreenFlipSemaphore = CreateSemaphore(nullptr, 0, 1, nullptr);
  if (hScreenFlipSemaphore == nullptr)
  {
    Fatal("Couldn't create flip semaphore");
    return false;
  }

  return true;
}

/* Release the D3D objects */
void screenShutDown(void)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    DX12DrawLayer::Shutdown();
    Neuron::Graphics::Core::Shutdown();
    DebugTrace("DX12: Shutdown complete\n");
    return;
  }

  /* Release backdrop texture before shutting down renderer */
  screen_ReleaseBackDropTexture();

  /* Shutdown Renderer (releases all D3D resources via DX9Backend) */
  Renderer::Shutdown();

  DeleteCriticalSection(&sScreenFlipCritical);
  CloseHandle(hScreenFlipSemaphore);

  DebugTrace("D3D9: Shutdown complete\n");
}

/* Get back buffer format */
D3DFORMAT screenGetBackBufferFormat(void) { return g_BackBufferFormat; }

/* Get depth buffer format */
D3DFORMAT screenGetDepthFormat(void) { return g_DepthFormat; }

/*
 * screenTestCooperativeLevel
 *
 * Test if device is available, handles device lost scenarios
 * Now delegates to DX9Backend
 */
bool screenTestCooperativeLevel(void)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return true; // DX12 has no cooperative-level / lost-device concept

  DX9Backend* backend = Renderer::GetDX9Backend();
  return backend ? backend->CheckDeviceState(true) : false;
}

/*
 * screenRestoreSurfaces
 *
 * Handle device lost/reset (DX9 equivalent of surface restore)
 */
void screenRestoreSurfaces(void)
{
  screenTestCooperativeLevel();
}

void screen_SetBackDrop(uint16_t* newBackDropBmp, uint32_t width, uint32_t height)
{
  bBackDrop = true;
  pBackDropData = newBackDropBmp;
  backDropWidth = width;
  backDropHeight = height;
  bBackDropTextureDirty = true;  // Mark texture for update
}

void screen_StopBackDrop(void) { bBackDrop = false; }

void screen_RestartBackDrop(void) { bBackDrop = true; }

void screen_Upload(uint16_t* newBackDropBmp)
{
  /* TODO: Implement texture-based backdrop upload for DX9 */
  /* This would require creating a texture and copying data to it */
  if (newBackDropBmp == nullptr)
    return;

  DebugTrace("screen_Upload: Not yet implemented for DX9\n");
}

void screen_SetFogColour(uint32_t newFogColour)
{
  /* Convert to D3DCOLOR (ARGB format) */
  uint32_t red = (newFogColour >> 16) & 0xFF;
  uint32_t green = (newFogColour >> 8) & 0xFF;
  uint32_t blue = newFogColour & 0xFF;
  fogColour = D3DCOLOR_XRGB(red, green, blue);
}

/* Clear the back buffer */
void screenClear(D3DCOLOR color)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return; // DX12 clears as part of each frame (PrepareDX12Frame)

  DX9Backend* backend = Renderer::GetDX9Backend();
  if (!backend)
    return;

  IDirect3DDevice9* pDevice = backend->GetDevice();
  if (pDevice == nullptr)
    return;

  pDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, color, 1.0f, 0);
}

/* Update the backdrop texture from pixel data */
static void UpdateBackDropTexture(IDirect3DDevice9* pDevice)
{
  if (!pBackDropData || !bBackDropTextureDirty)
    return;

  /* Create texture if needed */
  if (!pBackDropTexture)
  {
    HRESULT hr = pDevice->CreateTexture(
      backDropWidth, backDropHeight, 1,
      0, D3DFMT_R5G6B5, D3DPOOL_MANAGED,
      &pBackDropTexture, nullptr);
    if (FAILED(hr))
    {
      Fatal("UpdateBackDropTexture: CreateTexture failed (0x{:x})", hr);
    }
  }

  /* Lock and copy pixel data */
  D3DLOCKED_RECT lockedRect;
  HRESULT hr = pBackDropTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (SUCCEEDED(hr))
  {
    uint16_t* pSrc = pBackDropData;
    uint8_t* pDst = static_cast<uint8_t*>(lockedRect.pBits);
    
    for (uint32_t y = 0; y < backDropHeight; y++)
    {
      memcpy(pDst, pSrc, backDropWidth * sizeof(uint16_t));
      pSrc += backDropWidth;
      pDst += lockedRect.Pitch;
    }
    
    pBackDropTexture->UnlockRect(0);
    bBackDropTextureDirty = false;
  }
}

/* Render the backdrop as a full-screen quad */
static void RenderBackDrop(IDirect3DDevice9* pDevice)
{
  if (!pBackDropTexture)
    return;

  /* Set up vertices for full-screen quad */
  float w = static_cast<float>(screenWidth);
  float h = static_cast<float>(screenHeight);
  
  BACKDROP_VERTEX vertices[4] = {
    { 0.0f - 0.5f, 0.0f - 0.5f, 0.0f, 1.0f, 0.0f, 0.0f },
    { w - 0.5f,    0.0f - 0.5f, 0.0f, 1.0f, 1.0f, 0.0f },
    { 0.0f - 0.5f, h - 0.5f,    0.0f, 1.0f, 0.0f, 1.0f },
    { w - 0.5f,    h - 0.5f,    0.0f, 1.0f, 1.0f, 1.0f }
  };

  /* Save render states */
  DWORD oldZEnable, oldLighting, oldAlphaBlend, oldCullMode;
  pDevice->GetRenderState(D3DRS_ZENABLE, &oldZEnable);
  pDevice->GetRenderState(D3DRS_LIGHTING, &oldLighting);
  pDevice->GetRenderState(D3DRS_ALPHABLENDENABLE, &oldAlphaBlend);
  pDevice->GetRenderState(D3DRS_CULLMODE, &oldCullMode);

  /* Set render states for 2D backdrop */
  pDevice->SetRenderState(D3DRS_ZENABLE, false);
  pDevice->SetRenderState(D3DRS_LIGHTING, false);
  pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, false);
  pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

  /* Set texture */
  pDevice->SetTexture(0, pBackDropTexture);
  pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
  pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
  pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);

  /* Draw the quad */
  pDevice->SetFVF(BACKDROP_FVF);
  pDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(BACKDROP_VERTEX));

  /* Restore render states */
  pDevice->SetRenderState(D3DRS_ZENABLE, oldZEnable);
  pDevice->SetRenderState(D3DRS_LIGHTING, oldLighting);
  pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, oldAlphaBlend);
  pDevice->SetRenderState(D3DRS_CULLMODE, oldCullMode);
  pDevice->SetTexture(0, nullptr);
}

/* Release backdrop texture */
void screen_ReleaseBackDropTexture(void)
{
  if (pBackDropTexture)
  {
    pBackDropTexture->Release();
    pBackDropTexture = nullptr;
  }
  bBackDropTextureDirty = true;
}

/* Set a pre-created DDS native texture as the backdrop directly */
void screen_SetBackDropTexture(IDirect3DTexture9* pTex)
{
  if (pBackDropTexture)
  {
    pBackDropTexture->Release();
    pBackDropTexture = nullptr;
  }
  pBackDropTexture = pTex;
  if (pBackDropTexture)
    pBackDropTexture->AddRef();
  pBackDropData = nullptr;
  bBackDrop = true;
  bBackDropTextureDirty = false;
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
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    using namespace Neuron::Graphics;
    // Present the frame just recorded, then open the next one.
    Core::GetGpuResourceStateTracker()->TransitionResource(Core::GetRenderTarget(), D3D12_RESOURCE_STATE_PRESENT, true);
    Core::Present();
    PrepareDX12Frame();
    return;
  }

  DX9Backend* backend = Renderer::GetDX9Backend();
  if (!backend || backend->GetDeviceState() == DX9DeviceState::Lost)
    return;

  IDirect3DDevice9* pDevice = backend->GetDevice();
  if (pDevice == nullptr)
    return;

  EnterCriticalSection(&sScreenFlipCritical);
  screenFlipState = FLIP_STARTED;

  /* Present the back buffer */
  HRESULT hr = pDevice->Present(nullptr, nullptr, nullptr, nullptr);
  if (FAILED(hr))
  {
    if (hr == D3DERR_DEVICELOST)
    {
      DebugTrace("D3D9: Device lost during present\n");
    }
    else
    {
      Fatal("D3D9: Present failed (0x{:x})", hr);
    }
  }

  screenFlipState = FLIP_FINISHED;

  /* Clear the back buffer and optionally render backdrop for next frame */
  if (clearBackBuffer)
  {
    D3DCOLOR clearColor = fogColour;
    pDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clearColor, 1.0f, 0);

    /* Render backdrop texture if enabled - needs BeginScene/EndScene wrapper */
    if (bBackDrop && pBackDropData != nullptr)
    {
      pDevice->BeginScene();
      UpdateBackDropTexture(pDevice);
      RenderBackDrop(pDevice);
      pDevice->EndScene();
    }
  }

  LeaveCriticalSection(&sScreenFlipCritical);
  ReleaseSemaphore(hScreenFlipSemaphore, 1, nullptr);
}

/* Swap between windowed and full screen mode */
void screenToggleMode(void)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
    return; // DX12 windowed/fullscreen toggle not handled yet

  if (displayMode == MODE_WINDOWED || displayMode == MODE_FULLSCREEN)
    return;

  bool newFullScreen = (screenMode == SCREEN_WINDOWED);

  /* Setup for new mode */
  SetupWindowForMode(newFullScreen, screenWidth, screenHeight);

  /* Use DX9Backend to resize/reset */
  DX9Backend* backend = Renderer::GetDX9Backend();
  if (!backend || !backend->Resize(screenWidth, screenHeight))
  {
    Fatal("D3D9: Mode toggle failed via DX9Backend");
    frameShutDown();
    return;
  }

  SyncPresentFormatsFromBackend(backend);

  screenMode = newFullScreen ? SCREEN_FULLSCREEN : SCREEN_WINDOWED;
  DebugTrace("D3D9: Toggled to {} mode\n", newFullScreen ? "fullscreen" : "windowed");
}

SCREEN_MODE screenGetMode(void) { return screenMode; }

uint32_t screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue)
{
  /* Return D3DCOLOR format */
  return D3DCOLOR_XRGB(red, green, blue);
}
