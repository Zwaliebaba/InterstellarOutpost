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
static int32_t cursorWidth = 0, cursorHeight = 0, cursorFrames = 0;

// The length of the animation if any
static int32_t frameTime = 0;

// The thread handle and thread id
static HANDLE hCursorThread = nullptr;
static DWORD cursorThreadID = 0;

// Whether the thread should exit
static bool cursorExitThread = false;

// Whether the save buffer contains valid data
static bool saveValid = false;

// Location of save buffer
static int32_t saveX = 0, saveY = 0;

// Critical section to control access to the surface
static CRITICAL_SECTION sSurfaceCritical;

// Cursor visibility
static bool cursorVisible = false;
static int32_t cursorX = 0, cursorY = 0;

// Forward declarations
static DWORD WINAPI cursorThreadUpdate(LPVOID param);
void cursorStop(void);


// Set the screen and cursor surface rectangles
static void setRects(RECT* psScreen, RECT* psCursor, int32_t x, int32_t y, int32_t width, int32_t height)
{
  int32_t diff;

  psScreen->left = x;
  psScreen->top = y;
  psScreen->right = x + width;
  psScreen->bottom = y + height;

  psCursor->left = 0;
  psCursor->top = 0;
  psCursor->right = width;
  psCursor->bottom = height;

  if (psScreen->right >= static_cast<int32_t>(screenWidth))
  {
    diff = psScreen->right - static_cast<int32_t>(screenWidth) + 1;
    psScreen->right -= diff;
    psCursor->right -= diff;
  }
  if (psScreen->bottom >= static_cast<int32_t>(screenHeight))
  {
    diff = psScreen->bottom - static_cast<int32_t>(screenHeight) + 1;
    psScreen->bottom -= diff;
    psCursor->bottom -= diff;
  }
}

int32_t threadCount, threadStart;

// The cursor thread update routine
// Note: In DX9, we don't use a separate thread for cursor rendering
// The cursor is drawn as part of the main render loop
static DWORD WINAPI cursorThreadUpdate(LPVOID param)
{
  int32_t mx, my, buttons;
  int32_t waitRet;
  int32_t currFrame, currTime;

  (void)param;

  threadCount = 0;
  threadStart = GetTickCount();
  currFrame = 0;

  while (!cursorExitThread)
  {
    DInpGetMouseState(&mx, &my, &buttons);

    waitRet = WaitForSingleObjectEx(hScreenFlipSemaphore, 15, false);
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
bool cursorInitialise(void)
{
  InitializeCriticalSection(&sSurfaceCritical);
  cursorVisible = false;
  cursorX = 0;
  cursorY = 0;
  cursorFrames = 0;
  
  DebugTrace("D3D9: Cursor system initialized\n");
  return true;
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
bool cursorLoad(uint8_t* pData, uint32_t width, uint32_t height, uint32_t frames, PALETTEENTRY* psPal, uint32_t animTime)
{
  DX9Backend* backend = Renderer::GetDX9Backend();
  IDirect3DDevice9* pDevice = backend ? backend->GetDevice() : nullptr;
  if (pDevice == nullptr)
    return false;

  EnterCriticalSection(&sSurfaceCritical);

  // Release existing cursor texture
  RELEASE(psCursorTexture);

  cursorWidth = width;
  cursorHeight = height;
  cursorFrames = frames;
  frameTime = animTime / frames;

  // Create cursor texture (width * frames for animation frames)
  uint32_t texWidth = width * frames;
  uint32_t texHeight = height;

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
    return false;
  }

  // Load pixel data
  D3DLOCKED_RECT lockedRect;
  hr = psCursorTexture->LockRect(0, &lockedRect, nullptr, 0);
  if (SUCCEEDED(hr))
  {
    for (uint32_t y = 0; y < texHeight; y++)
    {
      DWORD* pDest = reinterpret_cast<DWORD*>(static_cast<uint8_t*>(lockedRect.pBits) + y * lockedRect.Pitch);
      uint8_t* pSrc = pData + y * texWidth;

      for (uint32_t x = 0; x < texWidth; x++)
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
  return true;
}

/*
 * cursorStart
 *
 * Start displaying the cursor
 */
bool cursorStart(void)
{
  if (hCursorThread != nullptr)
    return true;  // Already running

  cursorExitThread = false;
  cursorVisible = true;

  hCursorThread = CreateThread(nullptr, 0, cursorThreadUpdate, nullptr, 0, &cursorThreadID);
  if (hCursorThread == nullptr)
  {
    Fatal("cursorStart: Failed to create cursor thread");
    return false;
  }

  // Set thread priority
  SetThreadPriority(hCursorThread, THREAD_PRIORITY_ABOVE_NORMAL);

  DebugTrace("D3D9: Cursor thread started\n");
  return true;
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

  cursorExitThread = true;
  cursorVisible = false;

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
  int32_t currFrame = 0;
  if (cursorFrames > 1)
  {
    int32_t currTime = GetTickCount() - threadStart;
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
void cursorGetPosition(int32_t* px, int32_t* py)
{
  if (px) *px = cursorX;
  if (py) *py = cursorY;
}

/*
 * cursorIsVisible
 *
 * Check if cursor is visible
 */
bool cursorIsVisible(void)
{
  return cursorVisible;
}
