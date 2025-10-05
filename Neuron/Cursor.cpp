#include "pch.h"
#include "Cursor.h"
#include "DXInput.h"
#include "FrameInt.h"
#include "LegacyDebug.h"
#include "Surface.h"

// The size of the cursor save buffer
#define CURSOR_SAVEWIDTH		32
#define CURSOR_SAVEHEIGHT		32

// The video memory surface for the cursor bitmap
static LPDIRECTDRAWSURFACE4 psCursorSurface;
// The video memory surface for the save buffer
static LPDIRECTDRAWSURFACE4 psCursorSave;

// The size and number of frames of the current cursor
static SDWORD cursorWidth, cursorHeight, cursorFrames;

// The length of the animation if any
static SDWORD frameTime;

// The thread handle and thread id
static HANDLE hCursorThread;
static DWORD cursorThreadID;

// Whether the thread should exit
static BOOL cursorExitThread;
//static BOOL		cursorThreadRunning;

// Whether the save buffer contains valid data
static BOOL saveValid;

// Location of save buffer
static SDWORD saveX, saveY;

// Critical section to control access to the surface
static CRITICAL_SECTION sSurfaceCritical;

// The cursor thread update routine
static DWORD WINAPI cursorThreadUpdate(LPVOID param);

// Initialize the cursor system, specifying the maximum size of cursor bitmap

// Load the cursor image data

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
static DWORD WINAPI cursorThreadUpdate(LPVOID param)
{
  HRESULT ddrval;
  RECT sSaveRect, sScreenRect, sCursorRect;
  SDWORD mx, my, buttons;//, diff;
  DDBLTFX sBltFX;
  SDWORD waitRet;
  SDWORD currFrame, currTime;

  param = param;

  //	DBPRINTF(("cursorThread start\n"));
  threadCount = 0;
  threadStart = GetTickCount();
  currFrame = 0;

  while (!cursorExitThread)
  {
    DInpGetMouseState(&mx, &my, &buttons);
    sSaveRect.left = 0;
    sSaveRect.top = 0;
    sSaveRect.right = CURSOR_SAVEWIDTH;
    sSaveRect.bottom = CURSOR_SAVEHEIGHT;

    waitRet = WaitForSingleObjectEx(hScreenFlipSemaphore, 15, FALSE);
    if (waitRet == WAIT_TIMEOUT)
    {
      // Make sure we don't get a flip while showing the cursor
      EnterCriticalSection(&sScreenFlipCritical);

      // Restore the save buffer if necessary
      if (saveValid && screenFlipState == FLIP_IDLE)
      {
        setRects(&sScreenRect, &sSaveRect, saveX, saveY, CURSOR_SAVEWIDTH, CURSOR_SAVEHEIGHT);
        ddrval = psFront->Blt(&sScreenRect, psCursorSave, &sSaveRect, DDBLT_WAIT, nullptr);
        ASSERT_TEXT(ddrval == DD_OK, "cursorThread: save buffer restore failed");
      }

      LeaveCriticalSection(&sScreenFlipCritical);
    }

    // reset the flip state
    if (screenFlipState == FLIP_FINISHED)
      screenFlipState = FLIP_IDLE;

    // Store the current cursor location
    setRects(&sScreenRect, &sSaveRect, mx, my, CURSOR_SAVEWIDTH, CURSOR_SAVEHEIGHT);
    if (sScreenRect.left != sScreenRect.right && sScreenRect.top != sScreenRect.bottom)
    {
      ddrval = psCursorSave->Blt(&sSaveRect, psFront, &sScreenRect, DDBLT_WAIT, nullptr);
      ASSERT_TEXT(ddrval == DD_OK, "cursorThread: save buffer copy failed");
      saveX = mx;
      saveY = my;
      saveValid = TRUE;
    }
    else
      saveValid = FALSE;

    // Blit the cursor
    EnterCriticalSection(&sSurfaceCritical);
    if (cursorFrames > 0)
    {
      setRects(&sScreenRect, &sCursorRect, mx, my, cursorWidth, cursorHeight);

      // Choose the right frame if there is an animation
      if (cursorFrames > 1)
      {
        currTime = GetTickCount();
        currTime -= threadStart;
        currFrame = (currTime / frameTime) % cursorFrames;
        sCursorRect.left += currFrame * cursorWidth;
        sCursorRect.right += currFrame * cursorWidth;
      }
      if (sScreenRect.left != sScreenRect.right && sScreenRect.top != sScreenRect.bottom)
      {
        memset(&sBltFX, 0, sizeof(DDBLTFX));
        sBltFX.dwSize = sizeof(DDBLTFX);
        sBltFX.ddckSrcColorkey.dwColorSpaceLowValue = 0;
        sBltFX.ddckSrcColorkey.dwColorSpaceHighValue = 0;

        ddrval = psFront->Blt(&sScreenRect, psCursorSurface, &sCursorRect, DDBLT_WAIT | DDBLT_KEYSRCOVERRIDE, &sBltFX);
        ASSERT_TEXT(ddrval == DD_OK, "cursorThread: cursor blit failed");
      }
    }
    LeaveCriticalSection(&sSurfaceCritical);

    threadCount += 1;
  }

  //	DBPRINTF(("cursorThreadExit\n"));

  return 0;
}

// Start displaying the cursor

// Stop displaying the cursor
