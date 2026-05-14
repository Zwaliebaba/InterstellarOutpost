/*
 * Cursor.cpp
 *
 * DirectX 9 Cursor System
 * Handles custom software cursor rendering using DX9 sprites
 */
#include "pch.h"
#include "Cursor.h"
#include "DXInput.h"
#include "FrameInt.h"
#include "LegacyDebug.h"
#include "Surface.h"
#include "Renderer.h"
#include "DX9Backend.h"

// The size of the cursor save buffer
#define CURSOR_SAVEWIDTH		32
#define CURSOR_SAVEHEIGHT		32

// DX9 cursor texture
static IDirect3DTexture9* psCursorTexture = nullptr;

// The size and number of frames of the current cursor
static SDWORD cursorWidth = 0, cursorHeight = 0, cursorFrames = 0;

// The length of the animation if any
static SDWORD frameTime = 0;

// The thread handle and thread id
static HANDLE hCursorThread = nullptr;
static DWORD cursorThreadID = 0;

// Whether the thread should exit
static BOOL cursorExitThread = FALSE;

// Whether the save buffer contains valid data
static BOOL saveValid = FALSE;

// Location of save buffer
static SDWORD saveX = 0, saveY = 0;

// Critical section to control access to the surface
static CRITICAL_SECTION sSurfaceCritical;

// Cursor visibility
static BOOL cursorVisible = FALSE;
static SDWORD cursorX = 0, cursorY = 0;

// Forward declarations
static DWORD WINAPI cursorThreadUpdate(LPVOID param);
void cursorStop(void);


// Set the screen and cursor surface rectangles
static void setRects(RECT* psScreen, RECT* psCursor, SDWORD x, SDWORD y, SDWORD width, SDWORD height)
{
  SDWORD diff;

  psScreen->left = x;
  psScreen->top = y;
  psScreen->right = x + width;
  psScreen->bottom = y + height;

  psCursor->left = 0;
  psCursor->top = 0;
  psCursor->right = width;
  psCursor->bottom = height;

  if (psScreen->right >= static_cast<SDWORD>(screenWidth))
  {
    diff = psScreen->right - static_cast<SDWORD>(screenWidth) + 1;
    psScreen->right -= diff;
    psCursor->right -= diff;
  }
  if (psScreen->bottom >= static_cast<SDWORD>(screenHeight))
  {
    diff = psScreen->bottom - static_cast<SDWORD>(screenHeight) + 1;
    psScreen->bottom -= diff;
    psCursor->bottom -= diff;
  }
}

SDWORD threadCount, threadStart;

// The cursor thread update routine
// Note: In DX9, we don't use a separate thread for cursor rendering
// The cursor is drawn as part of the main render loop
static DWORD WINAPI cursorThreadUpdate(LPVOID param)
{
  SDWORD mx, my, buttons;
  SDWORD waitRet;
  SDWORD currFrame, currTime;

  (void)param;

  threadCount = 0;
  threadStart = GetTickCount();
  currFrame = 0;

  while (!cursorExitThread)
  {
    DInpGetMouseState(&mx, &my, &buttons);

    waitRet = WaitForSingleObjectEx(hScreenFlipSemaphore, 15, FALSE);
    if (waitRet == WAIT_TIMEOUT)
    {
      EnterCriticalSection(&sScreenFlipCritical);
      // In DX9, cursor rendering is handled in the main render loop
      // Update cursor position for next frame
      cursorX = mx;
      cursorY = my;
      LeaveCriticalSection(&sScreenFlipCritical);
    }

    // reset the flip state
    if (screenFlipState == FLIP_FINISHED)
      screenFlipState = FLIP_IDLE;

    EnterCriticalSection(&sSurfaceCritical);
    if (cursorFrames > 0)
    {
      // Choose the right frame if there is an animation
      if (cursorFrames > 1)
      {
        currTime = GetTickCount();
        currTime -= threadStart;
        currFrame = (currTime / frameTime) % cursorFrames;
      }
      cursorX = mx;
      cursorY = my;
    }
    LeaveCriticalSection(&sSurfaceCritical);

    threadCount += 1;
    Sleep(10);  // Don't spin too fast
  }

  return 0;
}

/*
 * cursorInitialise
 *
 * Initialize the cursor system
 */
BOOL cursorInitialise(void)
{
  InitializeCriticalSection(&sSurfaceCritical);
  cursorVisible = FALSE;
  cursorX = 0;
  cursorY = 0;
  cursorFrames = 0;
  
  DebugTrace("D3D9: Cursor system initialized\n");
  return TRUE;
}

/*
 * cursorShutDown
 *
 * Shutdown the cursor system
 */
void cursorShutDown(void)
{
  cursorStop();
  RELEASE(psCursorTexture);
  DeleteCriticalSection(&sSurfaceCritical);
  
  DebugTrace("D3D9: Cursor system shutdown\n");
}

/*
 * cursorLoad
 *
 * Load cursor image data
 */
BOOL cursorLoad(uint8_t* pData, UDWORD width, UDWORD height, UDWORD frames, PALETTEENTRY* psPal, UDWORD animTime)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  IDirect3DDevice9* pDevice = backend ? backend->GetDevice() : nullptr;
  if (pDevice == nullptr)
    return FALSE;

  EnterCriticalSection(&sSurfaceCritical);

  // Release existing cursor texture
  RELEASE(psCursorTexture);

  cursorWidth = width;
  cursorHeight = height;
  cursorFrames = frames;
  frameTime = animTime / frames;

  // Create cursor texture (width * frames for animation frames)
  UDWORD texWidth = width * frames;
  UDWORD texHeight = height;

  HRESULT hr = pDevice->CreateTexture(
    texWidth,
    texHeight,
    1,
    0,
    D3DFMT_A8R8G8B8,
    D3DPOOL_MANAGED,
    &psCursorTexture,
    nullptr);

  if (FAILED(hr))
  {
    Fatal("cursorLoad: Failed to create cursor texture (0x{:x})", hr);
    LeaveCriticalSection(&sSurfaceCritical);
    return FALSE;
  }

  // Load pixel data
  D3DLOCKED_RECT lockedRect;
  hr = psCursorTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (SUCCEEDED(hr))
  {
    for (UDWORD y = 0; y < texHeight; y++)
    {
      DWORD* pDest = reinterpret_cast<DWORD*>(static_cast<uint8_t*>(lockedRect.pBits) + y * lockedRect.Pitch);
      uint8_t* pSrc = pData + y * texWidth;

      for (UDWORD x = 0; x < texWidth; x++)
      {
        uint8_t palIndex = pSrc[x];
        if (palIndex == 0)
        {
          pDest[x] = 0x00000000;  // Transparent
        }
        else
        {
          pDest[x] = D3DCOLOR_ARGB(255, psPal[palIndex].peRed, psPal[palIndex].peGreen, psPal[palIndex].peBlue);
        }
      }
    }
    psCursorTexture->UnlockRect(0);
  }

  LeaveCriticalSection(&sSurfaceCritical);
  
  DebugTrace("D3D9: Cursor loaded - {}x{}, {} frames\n", width, height, frames);
  return TRUE;
}

/*
 * cursorStart
 *
 * Start displaying the cursor
 */
BOOL cursorStart(void)
{
  if (hCursorThread != nullptr)
    return TRUE;  // Already running

  cursorExitThread = FALSE;
  cursorVisible = TRUE;

  hCursorThread = CreateThread(nullptr, 0, cursorThreadUpdate, nullptr, 0, &cursorThreadID);
  if (hCursorThread == nullptr)
  {
    Fatal("cursorStart: Failed to create cursor thread");
    return FALSE;
  }

  // Set thread priority
  SetThreadPriority(hCursorThread, THREAD_PRIORITY_ABOVE_NORMAL);

  DebugTrace("D3D9: Cursor thread started\n");
  return TRUE;
}

/*
 * cursorStop
 *
 * Stop displaying the cursor
 */
void cursorStop(void)
{
  if (hCursorThread == nullptr)
    return;

  cursorExitThread = TRUE;
  cursorVisible = FALSE;

  // Wait for thread to exit
  WaitForSingleObject(hCursorThread, 1000);
  CloseHandle(hCursorThread);
  hCursorThread = nullptr;

  DebugTrace("D3D9: Cursor thread stopped\n");
}

/*
 * cursorDraw
 *
 * Draw the cursor (called from main render loop)
 * This should be called after all other rendering but before Present()
 */
void cursorDraw(void)
{
  if (!cursorVisible || psCursorTexture == nullptr || cursorFrames == 0)
    return;

  DX9Backend* backend = Renderer::GetDX9Backend();
  IDirect3DDevice9* pDevice = backend ? backend->GetDevice() : nullptr;
  if (pDevice == nullptr)
    return;

  // Get current animation frame
  SDWORD currFrame = 0;
  if (cursorFrames > 1)
  {
    SDWORD currTime = GetTickCount() - threadStart;
    currFrame = (currTime / frameTime) % cursorFrames;
  }

  // Setup source rectangle for current frame
  RECT srcRect;
  srcRect.left = currFrame * cursorWidth;
  srcRect.top = 0;
  srcRect.right = srcRect.left + cursorWidth;
  srcRect.bottom = cursorHeight;

  // Use D3DXSprite for cursor rendering
  // For simplicity, we'll use a textured quad
  // TODO: Implement proper sprite rendering

  // For now, just update position tracking
  // The actual cursor rendering can be done via Windows cursor or sprite system
}

/*
 * cursorGetPosition
 *
 * Get current cursor position
 */
void cursorGetPosition(SDWORD* px, SDWORD* py)
{
  if (px) *px = cursorX;
  if (py) *py = cursorY;
}

/*
 * cursorIsVisible
 *
 * Check if cursor is visible
 */
BOOL cursorIsVisible(void)
{
  return cursorVisible;
}
