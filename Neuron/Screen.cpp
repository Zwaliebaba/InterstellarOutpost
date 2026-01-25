/*
 * Screen.cpp
 *
 * DirectX 9 Display System Implementation
 * Handles device creation, present, and screen management
 *
 * NOTE: Device ownership has been moved to DeviceManager.
 * This file now forwards most device operations to DeviceManager
 * while maintaining backward compatibility with existing code.
 */
#include "pch.h"
#include "FrameInt.h"
#include "DeviceManager.h"

/* The Current screen size and bit depth */
UDWORD screenWidth = 0;
UDWORD screenHeight = 0;
UDWORD screenDepth = 0;

/* The current screen mode (full screen/windowed) */
SCREEN_MODE screenMode = SCREEN_WINDOWED;

/* Which mode (of operation) the library is running in */
DISPLAY_MODES displayMode;

/* The handle for the main application window */
extern HWND hWndMain;

/*
 * LEGACY COMPATIBILITY:
 * These pointers now forward to DeviceManager.
 * They are kept for code that directly references them.
 * New code should use DeviceManager::Get().GetDevice() instead.
 */
IDirect3D9* g_pD3D = nullptr;           // Updated by screenInitialize
IDirect3DDevice9* g_pD3DDevice = nullptr;  // Updated by screenInitialize

// These are now managed by DeviceManager
static IDirect3DSurface9* g_pBackBuffer = nullptr;
static IDirect3DSurface9* g_pDepthStencil = nullptr;
static D3DPRESENT_PARAMETERS g_d3dpp;

/* Back buffer and depth format */
static D3DFORMAT g_BackBufferFormat = D3DFMT_X8R8G8B8;
static D3DFORMAT g_DepthFormat = D3DFMT_D16;

/* The actual palette entries for the display palette (legacy support) */
#define PAL_MAX				256
static PALETTEENTRY asPalEntries[PAL_MAX];

// The current flip state
FLIP_STATE screenFlipState;

// The critical section for the screen flipping
CRITICAL_SECTION sScreenFlipCritical;

// The semaphore for the screen flipping
HANDLE hScreenFlipSemaphore;

//backDrop
#define BACKDROP_WIDTH	640
#define BACKDROP_HEIGHT	480

static UWORD* pBackDropData = nullptr;
static BOOL bBackDrop = FALSE;

//fog
D3DCOLOR fogColour = 0;

/* flag forcing buffers into video memory */
static BOOL g_bVidMem;

static UDWORD backDropWidth = BACKDROP_WIDTH;
static UDWORD backDropHeight = BACKDROP_HEIGHT;

/* Device lost state */
static BOOL g_bDeviceLost = FALSE;

/*
 * FindDepthStencilFormat
 *
 * Finds a compatible depth/stencil format for the given adapter and back buffer format
 */
static D3DFORMAT FindDepthStencilFormat(D3DFORMAT backBufferFormat)
{
  /* Preferred depth formats in order */
  D3DFORMAT depthFormats[] = {
    D3DFMT_D24S8,    /* 24-bit depth, 8-bit stencil */
    D3DFMT_D24X8,    /* 24-bit depth, no stencil */
    D3DFMT_D16,      /* 16-bit depth */
    D3DFMT_D32,      /* 32-bit depth */
  };

  for (int i = 0; i < ARRAYSIZE(depthFormats); i++)
  {
    /* Check if depth format is valid for adapter */
    HRESULT hr = g_pD3D->CheckDeviceFormat(
      D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, backBufferFormat,
      D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, depthFormats[i]);

    if (SUCCEEDED(hr))
    {
      /* Check if depth/stencil format is compatible with render target */
      hr = g_pD3D->CheckDepthStencilMatch(
        D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, backBufferFormat,
        backBufferFormat, depthFormats[i]);

      if (SUCCEEDED(hr))
      {
        DBPRINTF(("D3D9: Using depth format %d\n", static_cast<int>(depthFormats[i])));
        return depthFormats[i];
      }
    }
  }

  DBPRINTF(("D3D9: No compatible depth format found, using D3DFMT_D16\n"));
  return D3DFMT_D16;
}

/*
 * SetupPresentParameters
 *
 * Configure D3D present parameters for windowed or fullscreen mode
 */
static void SetupPresentParameters(BOOL fullScreen, UDWORD width, UDWORD height)
{
  ZeroMemory(&g_d3dpp, sizeof(g_d3dpp));

  g_d3dpp.Windowed = !fullScreen;
  g_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
  g_d3dpp.BackBufferCount = 1;
  g_d3dpp.hDeviceWindow = hWndMain;
  g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE; /* VSync */

  if (fullScreen)
  {
    g_d3dpp.BackBufferWidth = width;
    g_d3dpp.BackBufferHeight = height;
    g_d3dpp.BackBufferFormat = D3DFMT_X8R8G8B8;
    g_d3dpp.FullScreen_RefreshRateInHz = D3DPRESENT_RATE_DEFAULT;
  }
  else
  {
    /* Windowed mode - use desktop format */
    D3DDISPLAYMODE desktopMode;
    g_pD3D->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &desktopMode);
    g_d3dpp.BackBufferFormat = desktopMode.Format;
    g_d3dpp.BackBufferWidth = width;
    g_d3dpp.BackBufferHeight = height;
  }

  g_BackBufferFormat = g_d3dpp.BackBufferFormat;

  /* Enable depth buffer */
  g_d3dpp.EnableAutoDepthStencil = TRUE;
  g_d3dpp.AutoDepthStencilFormat = FindDepthStencilFormat(g_d3dpp.BackBufferFormat);
  g_DepthFormat = g_d3dpp.AutoDepthStencilFormat;

  /* No multisampling for now */
  g_d3dpp.MultiSampleType = D3DMULTISAMPLE_NONE;
  g_d3dpp.MultiSampleQuality = 0;
}

/*
 * CreateD3DDevice
 *
 * Create the Direct3D9 device
 */
static BOOL CreateD3DDevice(BOOL fullScreen, UDWORD width, UDWORD height)
{
  HRESULT hr;

  SetupPresentParameters(fullScreen, width, height);

  /* Try hardware vertex processing first */
  D3DCAPS9 caps;
  g_pD3D->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps);

  DWORD behaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;
  if (caps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
  {
    behaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
    DBPRINTF(("D3D9: Using hardware vertex processing\n"));
  }

  hr = g_pD3D->CreateDevice(
    D3DADAPTER_DEFAULT,
    D3DDEVTYPE_HAL,
    hWndMain,
    behaviorFlags,
    &g_d3dpp,
    &g_pD3DDevice);

  if (FAILED(hr))
  {
    /* Fallback to software vertex processing */
    DBPRINTF(("D3D9: Hardware VP failed (0x%x), trying software\n", hr));
    behaviorFlags = D3DCREATE_SOFTWARE_VERTEXPROCESSING;

    hr = g_pD3D->CreateDevice(
      D3DADAPTER_DEFAULT,
      D3DDEVTYPE_HAL,
      hWndMain,
      behaviorFlags,
      &g_d3dpp,
      &g_pD3DDevice);

    if (FAILED(hr))
    {
      /* Try reference rasterizer as last resort */
      DBPRINTF(("D3D9: HAL failed, trying REF\n"));
      hr = g_pD3D->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_REF,
        hWndMain,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING,
        &g_d3dpp,
        &g_pD3DDevice);

      if (FAILED(hr))
      {
        DBERROR(("D3D9: CreateDevice failed (0x%x)", hr));
        return FALSE;
      }
    }
  }

  /* Get back buffer surface */
  hr = g_pD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &g_pBackBuffer);
  if (FAILED(hr))
  {
    DBPRINTF(("D3D9: GetBackBuffer failed (0x%x)\n", hr));
  }

  /* Get depth stencil surface */
  hr = g_pD3DDevice->GetDepthStencilSurface(&g_pDepthStencil);
  if (FAILED(hr))
  {
    DBPRINTF(("D3D9: GetDepthStencilSurface failed (0x%x)\n", hr));
  }

  DBPRINTF(("D3D9: Device created - %dx%d %s\n",
            g_d3dpp.BackBufferWidth, g_d3dpp.BackBufferHeight,
            fullScreen ? "fullscreen" : "windowed"));

  g_bDeviceLost = FALSE;
  return TRUE;
}

/*
 * SetupWindowForMode
 *
 * Configure window style for windowed or fullscreen mode
 */
static void SetupWindowForMode(BOOL fullScreen, UDWORD width, UDWORD height)
{
  if (fullScreen)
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
    (void)AdjustWindowRectEx(&sWinSize, WIN_STYLE, FALSE, WIN_EXSTYLE);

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

/* Initialize the display system */
BOOL screenInitialize(UDWORD width, UDWORD height, UDWORD bitDepth, BOOL fullScreen, BOOL bVidMem, BOOL bDDraw, HWND hWindow)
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

  /*
   * Initialize via DeviceManager (new unified path)
   */
  if (!DeviceManager::Get().Initialize(hWindow, width, height, !fullScreen))
  {
    /* Try the other mode if the requested mode failed */
    if (fullScreen)
    {
      DBPRINTF(("D3D9: Fullscreen failed, trying windowed via DeviceManager\n"));
      screenMode = SCREEN_WINDOWED;
      SetupWindowForMode(FALSE, width, height);
      if (!DeviceManager::Get().Initialize(hWindow, width, height, TRUE))
      {
        return FALSE;
      }
    }
    else
    {
      DBPRINTF(("D3D9: Windowed failed, trying fullscreen via DeviceManager\n"));
      screenMode = SCREEN_FULLSCREEN;
      SetupWindowForMode(TRUE, width, height);
      if (!DeviceManager::Get().Initialize(hWindow, width, height, FALSE))
      {
        return FALSE;
      }
    }
  }

  /* Update legacy globals for backward compatibility */
  g_pD3D = DeviceManager::Get().GetD3D();
  g_pD3DDevice = DeviceManager::Get().GetDevice();
  g_pBackBuffer = DeviceManager::Get().GetBackBuffer();
  g_pDepthStencil = DeviceManager::Get().GetDepthStencil();

  /* Copy present params for legacy code */
  memcpy(&g_d3dpp, &DeviceManager::Get().GetPresentParams(), sizeof(D3DPRESENT_PARAMETERS));

  /* NOTE: RenderStateManager removed - using direct D3D calls for state management */

  /* Initialize synchronization */
  screenFlipState = FLIP_IDLE;
  InitializeCriticalSection(&sScreenFlipCritical);
  hScreenFlipSemaphore = CreateSemaphore(nullptr, 0, 1, nullptr);
  if (hScreenFlipSemaphore == nullptr)
  {
    DBERROR(("Couldn't create flip semaphore"));
    return FALSE;
  }

  return TRUE;
}

/* Release the D3D objects */
void screenShutDown(void)
{
  /* Clear legacy pointers (DeviceManager owns them now) */
  g_pDepthStencil = nullptr;
  g_pBackBuffer = nullptr;
  g_pD3DDevice = nullptr;
  g_pD3D = nullptr;

  /* Shutdown DeviceManager (releases all D3D resources) */
  DeviceManager::Get().Shutdown();

  DeleteCriticalSection(&sScreenFlipCritical);
  CloseHandle(hScreenFlipSemaphore);

  DBPRINTF(("D3D9: Shutdown complete\n"));
}

/* Return a pointer to the Direct3D9 object */
IDirect3D9* screenGetD3D(void) { return DeviceManager::Get().GetD3D(); }

/* Return a pointer to the Direct3D9 device */
IDirect3DDevice9* screenGetDevice(void) { return DeviceManager::Get().GetDevice(); }

/* Return a pointer to the back buffer surface */
IDirect3DSurface9* screenGetBackBuffer(void) { return DeviceManager::Get().GetBackBuffer(); }

/* Get back buffer format */
D3DFORMAT screenGetBackBufferFormat(void) { return g_BackBufferFormat; }

/* Get depth buffer format */
D3DFORMAT screenGetDepthFormat(void) { return g_DepthFormat; }

/*
 * screenTestCooperativeLevel
 *
 * Test if device is available, handles device lost scenarios
 * Now delegates to DeviceManager
 */
BOOL screenTestCooperativeLevel(void)
{
  return DeviceManager::Get().CheckDeviceState(TRUE);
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

void screen_SetBackDrop(UWORD* newBackDropBmp, UDWORD width, UDWORD height)
{
  bBackDrop = TRUE;
  pBackDropData = newBackDropBmp;
  backDropWidth = width;
  backDropHeight = height;
}

void screen_StopBackDrop(void) { bBackDrop = FALSE; }

void screen_RestartBackDrop(void) { bBackDrop = TRUE; }

void screen_Upload(UWORD* newBackDropBmp)
{
  /* TODO: Implement texture-based backdrop upload for DX9 */
  /* This would require creating a texture and copying data to it */
  if (newBackDropBmp == nullptr)
    return;

  DBPRINTF(("screen_Upload: Not yet implemented for DX9\n"));
}

void screen_SetFogColour(UDWORD newFogColour)
{
  /* Convert to D3DCOLOR (ARGB format) */
  UDWORD red = (newFogColour >> 16) & 0xFF;
  UDWORD green = (newFogColour >> 8) & 0xFF;
  UDWORD blue = newFogColour & 0xFF;
  fogColour = D3DCOLOR_XRGB(red, green, blue);
}

/* Clear the back buffer */
void screenClear(D3DCOLOR color)
{
  IDirect3DDevice9* pDevice = DeviceManager::Get().GetDevice();
  if (pDevice == nullptr)
    return;

  pDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, color, 1.0f, 0);
}

/* Flip back and front buffers (Present) */
void screenFlip(BOOL clearBackBuffer)
{
  IDirect3DDevice9* pDevice = DeviceManager::Get().GetDevice();
  if (pDevice == nullptr || DeviceManager::Get().GetState() == DeviceState::Lost)
    return;

  EnterCriticalSection(&sScreenFlipCritical);
  screenFlipState = FLIP_STARTED;

  /* Present the back buffer */
  HRESULT hr = pDevice->Present(nullptr, nullptr, nullptr, nullptr);
  if (FAILED(hr))
  {
    if (hr == D3DERR_DEVICELOST)
    {
      DBPRINTF(("D3D9: Device lost during present\n"));
      g_bDeviceLost = TRUE;
    }
    else
    {
      DBERROR(("D3D9: Present failed (0x%x)", hr));
    }
  }

  screenFlipState = FLIP_FINISHED;

  /* Clear the back buffer if requested */
  if (clearBackBuffer)
  {
    D3DCOLOR clearColor = fogColour;

    /* Handle backdrop rendering */
    if (bBackDrop && pBackDropData != nullptr)
    {
      /* TODO: Render backdrop texture */
      /* For now, just clear to fog color */
    }

    pDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clearColor, 1.0f, 0);
  }

  LeaveCriticalSection(&sScreenFlipCritical);
  ReleaseSemaphore(hScreenFlipSemaphore, 1, nullptr);
}

/* Swap between windowed and full screen mode */
void screenToggleMode(void)
{
  if (displayMode == MODE_WINDOWED || displayMode == MODE_FULLSCREEN)
    return;

  BOOL newFullScreen = (screenMode == SCREEN_WINDOWED);

  /* Setup for new mode */
  SetupWindowForMode(newFullScreen, screenWidth, screenHeight);

  /* Use DeviceManager to resize/reset */
  if (!DeviceManager::Get().Resize(screenWidth, screenHeight))
  {
    DBERROR(("D3D9: Mode toggle failed via DeviceManager"));
    frameShutDown();
    return;
  }

  /* Update legacy pointers */
  g_pBackBuffer = DeviceManager::Get().GetBackBuffer();
  g_pDepthStencil = DeviceManager::Get().GetDepthStencil();

  screenMode = newFullScreen ? SCREEN_FULLSCREEN : SCREEN_WINDOWED;
  DBPRINTF(("D3D9: Toggled to %s mode\n", newFullScreen ? "fullscreen" : "windowed"));
}

SCREEN_MODE screenGetMode(void) { return screenMode; }

/* Legacy palette support (not used in DX9 but kept for compatibility) */
void screenSetPalette(UDWORD first, UDWORD count, PALETTEENTRY* psPalette)
{
  if (psPalette == nullptr || first + count > PAL_MAX)
    return;

  memcpy(&asPalEntries[first], psPalette, count * sizeof(PALETTEENTRY));
}

uint8_t screenGetPalEntry(uint8_t red, uint8_t green, uint8_t blue)
{
  /* Find best match in palette */
  UDWORD bestMatch = 0;
  UDWORD bestDist = UINT_MAX;

  for (UDWORD i = 0; i < PAL_MAX; i++)
  {
    SDWORD dr = (SDWORD)red - (SDWORD)asPalEntries[i].peRed;
    SDWORD dg = (SDWORD)green - (SDWORD)asPalEntries[i].peGreen;
    SDWORD db = (SDWORD)blue - (SDWORD)asPalEntries[i].peBlue;
    UDWORD dist = dr * dr + dg * dg + db * db;

    if (dist < bestDist)
    {
      bestDist = dist;
      bestMatch = i;
    }
  }

  return static_cast<uint8_t>(bestMatch);
}

UDWORD screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue)
{
  /* Return D3DCOLOR format */
  return D3DCOLOR_XRGB(red, green, blue);
}
