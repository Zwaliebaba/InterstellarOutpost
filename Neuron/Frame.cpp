#include "pch.h"
#include "FrameInt.h"

#define MAX_CURSORS 26

struct CURSOR_RESOURCE
{
  WORD resID;
  HCURSOR hCursor;
};

/* Program hInstance */
HINSTANCE hInstance;

/* Handle for the main window */
HWND hWndMain;

/* Flag if directdraw is active*/
static bool bActiveDDraw;

// window class name
#define WINDOW_CLASS_NAME	"Neuron"

/* Handle for the cursor */
static HCURSOR hCursor;
/* Handle for the internal cursor */
static HCURSOR hInternalCursor;

static WORD currentCursorResID = UINT16_MAX;
static int32_t nextCursor;
CURSOR_RESOURCE aCursors[MAX_CURSORS];

/* The default window function */
static DEFWINPROCTYPE frameWinProc;

/* Stores whether a windows quit message has been received */
static bool winQuit = false;

using FOCUS_STATE = enum _focus_state
{
  FOCUS_OUT,
  // Window does not have the focus
  FOCUS_SET,
  // Just received WM_SETFOCUS
  FOCUS_IN,
  // Window has got the focus
  FOCUS_KILL,
  // Just received WM_KILLFOCUS
};

FOCUS_STATE focusState, focusLast;

/* Whether the mouse is currently being displayed or not */
static bool mouseOn = true;

/* Whether the mouse should be displayed in the app workspace */
static bool displayMouse = true;

/* Graphics data for a default bitmap */
#define DEF_CURSOR_WIDTH	32
#define DEF_CURSOR_HEIGHT	32
#define DEF_CURSOR_X		0
#define DEF_CURSOR_Y		0
static uint32_t aCursorData[DEF_CURSOR_HEIGHT] = {
  0x00000000, 0x00000000, 0x00000040, 0x00000060, 0x00000070, 0x00000078, 0x0000007C, 0x0000007E, 0x0000007F, 0x0000807F, 0x0000007C,
  0x0000006C, 0x00000046, 0x00000006, 0x00000003, 0x00000003, 0x00008001, 0x00008001, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static uint32_t aCursorMask[DEF_CURSOR_HEIGHT] = {
  0xffffff7f, 0xffffff3f, 0xffffff1f, 0xffffff0f, 0xffffff07, 0xffffff03, 0xffffff01, 0xffffff00, 0xffff7f00, 0xffff3f00, 0xffff1f00,
  0xffffff01, 0xffffff10, 0xffffff30, 0xffff7f78, 0xffff7ff8, 0xffff3ffc, 0xffff3ffc, 0xffff7ffe, 0xffffffff, 0xffffffff, 0xffffffff,
  0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff,
};

/************************************************************************************
 *
 * Alex's frame rate stuff
 */

/* Over how many seconds is the average required? */
#define	TIMESPAN	5

/* Initial filler value for the averages - arbitrary */
#define  IN_A_FRAME 70

/* Global variables for the frame rate stuff */
static int32_t FrameCounts[TIMESPAN];
static int32_t Frames; // Number of frames elapsed since start
static int32_t LastFrames;
static int32_t RecentFrames; // Number of frames in last second
static int32_t PresSeconds; // Number of seconds since execution started
static int32_t LastSeconds;
static int32_t FrameRate; // Average frame rate since start
static int32_t FrameIndex;
static int32_t Total;
static int32_t RecentAverage; // Average frame rate over last TIMSPAN seconds

/* InitFrameStuff - needs to be called once before frame loop commences */
static void InitFrameStuff(void)
{
  for (int32_t i = 0; i < TIMESPAN; i++)
    FrameCounts[i] = IN_A_FRAME;

  Frames = 0;
  LastFrames = 0;
  RecentFrames = 0;
  RecentAverage = 0;
  PresSeconds = 0;
  LastSeconds = 0;
  LastSeconds = PresSeconds;
  FrameIndex = 0;
}

/* MaintainFrameStuff - call this during completion of each frame loop */
static void MaintainFrameStuff(void)
{
  PresSeconds = ::clock() / CLOCKS_PER_SEC;
  if (PresSeconds != LastSeconds)
  {
    LastSeconds = PresSeconds;
    RecentFrames = Frames - LastFrames;
    LastFrames = Frames;
    FrameCounts[FrameIndex++] = RecentFrames;
    if (FrameIndex >= TIMESPAN)
      FrameIndex = 0;

    Total = 0;
    for (int32_t i = 0; i < TIMESPAN; i++)
      Total += FrameCounts[i];
    RecentAverage = Total / TIMESPAN;

    FrameRate = Frames / PresSeconds;
  }
  Frames++;
}

/* Return the current frame rate */
uint32_t frameGetFrameRate(void) { return RecentAverage; }

uint32_t frameGetFrameNumber(void) { return Frames; }

/* Return the handle for the application window */
HWND frameGetWinHandle(void) { return hWndMain; }

// string buffer for windows error string
static char winErrorString[255];

// Return a string for a windows error code
char* winErrorToString(int32_t error)
{
  char* lpMsgBuf;

  FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM, nullptr, error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                // Default language
                (LPTSTR)&lpMsgBuf, 0, nullptr);

  // Copy the string.
  strncpy(winErrorString, lpMsgBuf, 254);
  winErrorString[255] = '0';

  // Free the buffer.
  LocalFree(lpMsgBuf);

  return winErrorString;
}

/* Set the current cursor from a cursor handle */
void frameSetCursor(HCURSOR hNewCursor)
{
  if (hNewCursor == nullptr)
  {
    Fatal("frameSetCursor: NULL cursor handle");
    return;
  }
  hCursor = hNewCursor;
  SetCursor(hCursor);
}

/* Set the current cursor from a Resource ID */
void frameSetCursorFromRes(WORD resID)
{
  HCURSOR hNewCursor = nullptr;

  ASSERT_TEXT(resID != 0, "frameSetCursorFromRes: null resource ID");

  //If we are already using this cursor then  return
  if (resID != currentCursorResID)
  {
    //if its loaded then get cursor handle
    for (int32_t i = 0; i < nextCursor && hNewCursor == nullptr; i++)
    {
      if (aCursors[i].resID == resID)
        hNewCursor = aCursors[i].hCursor;
    }

    //if cursor wasnt loaded, load the cursor and add it to array
    if (hNewCursor == nullptr)
    {
      ASSERT_TEXT(nextCursor < MAX_CURSORS, "frameSetCursorFromRes: Attempting to load too many cursors\n");

      if (nextCursor >= MAX_CURSORS)
        nextCursor = MAX_CURSORS - 1;
      hNewCursor = LoadCursorA(hInstance, MAKEINTRESOURCEA(resID));
      if (hNewCursor != nullptr)
      {
        //store it
        aCursors[nextCursor].resID = resID;
        aCursors[nextCursor].hCursor = hNewCursor;
        nextCursor++;
      }
    }

    ASSERT_TEXT(hNewCursor != NULL, "frameSetCursorFromRes: LoadCursor failed:\n");

    //if we got a new cursor set it
    if (hNewCursor != nullptr)
    {
      frameSetCursor(hNewCursor);
      currentCursorResID = resID;
    }
  }
}

/*
 * Wndproc
 *
 * The windows message processing function.
 */
static LRESULT CALLBACK Wndproc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  int32_t res;

  if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST || message >= WM_KEYFIRST && message <= WM_KEYLAST)
  {
    inputProcessMessages(message, wParam, lParam);
    return 0;
  }
  switch (message)
  {
  case WM_SETFOCUS: DBP1("WM_SETFOCUS\n");
    if (focusState != FOCUS_IN)
    {
      DBP1("FOCUS_SET\n");
      focusState = FOCUS_SET;
      DInpMouseAcc(DINP_MOUSEACQUIRE);
    }
    return 0;
  case WM_KILLFOCUS: DBP1("WM_KILLFOCUS\n");
    if (focusState != FOCUS_OUT)
    {
      DBP1("FOCUS_KILL\n");
      focusState = FOCUS_KILL;
      DInpMouseAcc(DINP_MOUSERELEASE);
    }
    /* Have to tell the input system that we've lost focus */
    inputProcessMessages(message, wParam, lParam);
    return 0;
  /* might need to catch this as well for direct input
       - but I think it is covered by WM_ACTIVATEAPP

        case WM_ACTIVATE:
          res = LOWORD(wParam);
          if (res == WA_ACTIVE || res == WA_CLICKACTIVE)
          {
          }
          else
          {
          }
          break;*/
  case WM_ACTIVATEAPP:
    /* Surprise Surprise windows doesn't always sent a WM_SETFOCUS
     * or WM_KILLFOCUS when the active application changes, so we've
     * got to look at WM_ACTIVATEAPP as well.
     */
    if (static_cast<bool>(wParam))
    {
      /* We are being activated */
      DBP1("WM_ACTIVATEAPP  TRUE\n");
      PostMessage(hWndMain, WM_SETFOCUS, 0, 0);
    }
    else
    {
      /* We are being deactivated */
      DBP1("WM_ACTIVATEAPP  FALSE\n");
      PostMessage(hWndMain, WM_KILLFOCUS, 0, 0);
    }
    return 0;
  case WM_SYSCOMMAND:
    if ((wParam & 0xfff0) == SC_SCREENSAVE)
      return 0;
    break;
  case WM_SETCURSOR:
    {
      if (LOWORD(lParam) == HTCLIENT)
      {
        /* Turn off the cursor if necessary */
        if (!displayMouse && mouseOn)
        {
          res = ShowCursor(false);
          if (res >= 0)
            Fatal("WM_SETCURSOR off: cursor count out of sync");
          mouseOn = false;
        }
        //				if (GetCursor() != hCursor)
        {
          SetCursor(hCursor);
        }
        return 0;
      }
      if (LOWORD(lParam) == HTCAPTION)
      {
        if (!mouseOn)
        {
          res = ShowCursor(true);
          if (res < 0)
            Fatal("WM_SETCURSOR on: cursor count out of sync");
          mouseOn = true;
        }
        SetCursor(hInternalCursor);
        return 0;
      }
    }
    break;
  case WM_CLOSE:
    /* Request for the application to end */
    res = MessageBoxA(hWndMain, "Do you want to quit?", "Confirmation", MB_ICONQUESTION | MB_YESNO);
    if (res == IDYES)
      winQuit = true;
    return 0;
  case WM_DESTROY:
    /* Shut down the game and quit */
    winQuit = true;
    return 0;
  case WM_SIZE:
    /* Just ignore this */
    return 0;
  case WM_ERASEBKGND:
    // Tell windows we have erased the background - cos we will when we draw next.
    return 1;
  default:
    break;
  }

  /* Default behaviour for any messages not dealt with above */
  if (frameWinProc)
    return frameWinProc(hWnd, message, wParam, lParam);

  // No extra window procedure set, use the default one
  return DefWindowProc(hWnd, message, wParam, lParam);
}

static bool winInitApp(HINSTANCE hInstance, const char* pWindowName, uint32_t width, uint32_t height)
{
  WNDCLASSA wc;
  RECT sWinSize;
  char* pMsgBuf;

  /* Create the default cursor for the app - a simple arrow */
  hInternalCursor = CreateCursor(hInstance, DEF_CURSOR_X, DEF_CURSOR_Y, DEF_CURSOR_WIDTH, DEF_CURSOR_HEIGHT, aCursorMask, aCursorData);
  if (hInternalCursor == nullptr)
  {
    FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM, nullptr, GetLastError(),
                  MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), // Default language
                  (LPTSTR)&pMsgBuf, 0, nullptr);
    Fatal("Create Cursor failed:\n{}", pMsgBuf);
    // Free the message buffer.
    LocalFree(pMsgBuf);

    return false;
  }
  hCursor = hInternalCursor;

  /* Create a windows class for the application */
  wc.style = CS_DBLCLKS | // Want to get double click messages
    CS_PARENTDC; // Single DC for the window - should speed things
  // up a bit
  wc.lpfnWndProc = Wndproc;
  wc.cbClsExtra = 0;
  wc.cbWndExtra = 0;
  wc.hInstance = hInstance;
  wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  wc.hCursor = nullptr;
  wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
  wc.lpszMenuName = nullptr;
  wc.lpszClassName = WINDOW_CLASS_NAME;

  bool rc = RegisterClassA(&wc);
  if (!rc)
  {
    Fatal("Failed to register windows class");
    return false;
  }

  /* When the requested resolution fills (or exceeds) the desktop, create a
     borderless window so title bars/borders don't push the client area
     off-screen. Otherwise use a normal decorated window. */
  const bool bBorderless = (static_cast<int>(width) >= GetSystemMetrics(SM_CXSCREEN)
                            && static_cast<int>(height) >= GetSystemMetrics(SM_CYSCREEN));
  const DWORD dwStyle = bBorderless ? (WS_POPUP | WS_VISIBLE) : WIN_STYLE;
  const DWORD dwExStyle = bBorderless ? WS_EX_APPWINDOW : WIN_EXSTYLE;

  /* Get the actual size of window we want (including the size of
     title bars etc.) */
  (void)SetRect(&sWinSize, 0, 0, width, height);
  if (!bBorderless)
  {
    (void)AdjustWindowRectEx(&sWinSize, dwStyle, false, dwExStyle);

    /* The rectangle returned has values for the window edges relative to
       the display area origin, i.e. left and top are negative - so we have
       to adjust */
    sWinSize.right -= sWinSize.left;
    sWinSize.left = 0;
    sWinSize.bottom -= sWinSize.top;
    sWinSize.top = 0;
  }

  /* Create the main window */
  hWndMain = CreateWindowExA(dwExStyle, WINDOW_CLASS_NAME, pWindowName, dwStyle, 0, 0, sWinSize.right, sWinSize.bottom, nullptr,
                             nullptr, hInstance, nullptr);

  if (!hWndMain)
  {
    Fatal("Couldn't create main window.");
    return false;
  }

  /* Store the default window procedure */
  frameWinProc = nullptr;

  return true;
}

bool frameInitialize(HINSTANCE hInst, const char* pWindowName, uint32_t width, uint32_t height, uint32_t bitDepth, bool fullScreen,
                     bool bVidMem)
{
  HWND hWndPrev;

  /* exit if existing window with pWindowName name (i.e. only run one version) */
  if ((hWndPrev = FindWindowA(WINDOW_CLASS_NAME, pWindowName)) != nullptr)
  {
    SetForegroundWindow(hWndPrev);
    return false;
  }

  winQuit = false;
  focusState = FOCUS_IN;
  focusLast = FOCUS_IN;
  mouseOn = true;
  displayMouse = true;
  hInstance = hInst;
  bActiveDDraw = true;

  /* Initialize the windows stuff and open a window */
  if (!winInitApp(hInstance, pWindowName, width, height))
    return false;

  /* Initialize the Direct Draw Buffers */
  if (!screenInitialize(width, height, bitDepth, fullScreen, bVidMem, bActiveDDraw, hWndMain))
    return false;

  /* Initialize the input system */
  inputInitialize();
  /* Initialize the frame rate stuff */
  InitFrameStuff();

  // Initialize the resource stuff
  if (!resInitialize())
    return false;

  return true;
}

/*
 * frameUpdate
 *
 * Call this each cycle to allow the framework to deal with
 * windows messages, and do general house keeping.
 *
 * Returns FRAME_STATUS.
 */
FRAME_STATUS frameUpdate(void)
{
  MSG sMsg;

  /* Tell the input system about the start of another frame */
  inputNewFrame();

  /* Deal with any windows messages */
  while (PeekMessage(&sMsg, nullptr, 0, 0, PM_REMOVE))
  {
    if (sMsg.message == WM_QUIT)
      break;
    TranslateMessage(&sMsg);
    (void)DispatchMessage(&sMsg);
  }

  /* Now figure out what to return */
  FRAME_STATUS retVal = FRAME_OK;
  if (winQuit)
    retVal = FRAME_QUIT;
  else if (focusState == FOCUS_SET && focusLast == FOCUS_OUT)
  {
    DBP1("Returning SETFOCUS\n");
    focusState = FOCUS_IN;
    retVal = FRAME_SETFOCUS;
  }
  else if (focusState == FOCUS_KILL && focusLast == FOCUS_IN)
  {
    DBP1("Returning KILLFOCUS\n");
    focusState = FOCUS_OUT;
    retVal = FRAME_KILLFOCUS;
  }

  if (focusState == FOCUS_SET || focusState == FOCUS_KILL)
    /* Got a SET or KILL when we were already in or out of
       focus respectively */
    focusState = focusLast;
  else if (focusLast != focusState)
  {
    DBP1(("focusLast changing from %d to %d\n", focusLast, focusState));
    focusLast = focusState;
  }

  /* If things are running normally, restore the surfaces and update the framerate */
  if (!winQuit && focusState == FOCUS_IN)
  {
    /* Restore any surfaces that have been lost */
    if (bActiveDDraw)
      screenRestoreSurfaces();

    /* Update the frame rate stuff */
    MaintainFrameStuff();
  }

  return retVal;
}

void frameShutDown(void)
{
  if (bActiveDDraw)
  {
    surfShutDown();

    screenShutDown();
  }
  /* DX9: D3D object is managed by screen module */

  /* Free the default cursor */
  DestroyCursor(hCursor);

  /* Destroy the Application window */
  DestroyWindow(hWndMain);

  // Shutdown the resource stuff
  resShutDown();

  //unregister the windows class (incase we want to recreate it
  UnregisterClassA(WINDOW_CLASS_NAME, hInstance);
}

bool loadFile(const char* pFileName, uint8_t** ppFileData, uint32_t* pFileSize) { return loadFile2(pFileName, ppFileData, pFileSize, true); }

/* Load the file with name pointed to by pFileName into a memory buffer. */
// if allocate mem is true then the memory is allocated ... else it is already in ppFileData, and the max size is in pFileSize ... this is adjusted to the actual loaded file size
//   
bool loadFile2(const char* pFileName, uint8_t** ppFileData, uint32_t* pFileSize, bool AllocateMem)
{
  FILE* pFileHandle;
  uint32_t FileSize;

  // Not in WDG so we try to load it the old fashion way !
  // This will never work on the final build of the PSX because we can *ONLY* load files
  // directly from CD, i.e. from the WDG's normal fopen/fread calls will never work!
#ifdef _DEBUG
  DebugTrace("FOPEN ! {}\n", pFileName);
#endif

  std::string fullname = to_string(FileSys::GetHomeDirectory()) + pFileName;
  pFileHandle = fopen(fullname.c_str(), "rb");
  if (pFileHandle == nullptr)
    Fatal("Couldn't open {}", pFileName);

  /* Get the length of the file */
  if (fseek(pFileHandle, 0, SEEK_END) != 0)
    Fatal("SEEK_END failed for {}", pFileName);
  FileSize = ftell(pFileHandle);
  if (fseek(pFileHandle, 0, SEEK_SET) != 0)
    Fatal("SEEK_SET failed for {}", pFileName);

  if (AllocateMem == true)
  {
    *ppFileData = static_cast<uint8_t*>(malloc(FileSize+1));
    if (*ppFileData == nullptr)
      Fatal("Out of memory");
  }
  else
  {
    if (FileSize > *pFileSize)
      Fatal("no room for file");
    ASSERT(*ppFileData != NULL);
  }
  /* Load the file data */
  if (fread(*ppFileData, 1, FileSize, pFileHandle) != FileSize)
    Fatal("Read failed for {}", pFileName);

  if (fclose(pFileHandle) != 0)
    Fatal("Close failed for {}", pFileName);

  // Add the terminating zero
  *(*ppFileData + FileSize) = 0;
  *pFileSize = FileSize; // always set to correct size
  return true;
}

// load a file from disk into a fixed memory buffer
bool loadFileToBuffer(const char* pFileName, uint8_t* pFileBuffer, uint32_t bufferSize, uint32_t* pSize)
{
  DWORD bytesRead;

  // try and open the file
  const std::string fullname = to_string(FileSys::GetHomeDirectory()) + pFileName;
  HANDLE hFile = CreateFileA(fullname.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (hFile == INVALID_HANDLE_VALUE)
    Fatal("Couldn't open {}\n{}", pFileName, winErrorToString(GetLastError()));

  // get the size of the file
  *pSize = GetFileSize(hFile, nullptr);
  if (*pSize >= bufferSize)
    Fatal("file too big !!:{} size {}\n", pFileName, *pSize);

  // load the file into the buffer
  bool retVal = ReadFile(hFile, pFileBuffer, *pSize, &bytesRead, nullptr);
  if (!retVal || *pSize != bytesRead)
    Fatal("Couldn't read data from {}\n{}", pFileName, winErrorToString(GetLastError()));
  pFileBuffer[*pSize] = 0;

  retVal = CloseHandle(hFile);
  if (!retVal)
    Fatal("Couldn't close {}\n{}", pFileName, winErrorToString(GetLastError()));

  return true;
}

// as above but returns quietly if no file found

/* Save the data in the buffer into the given file */
bool saveFile(char* pFileName, uint8_t* pFileData, uint32_t fileSize)
{
  /* open the file */
  FILE* pFile = fopen(pFileName, "wb");
  if (!pFile)
    Fatal("Couldn't open {}", pFileName);

  if (fwrite(pFileData, fileSize, 1, pFile) != 1)
    Fatal("Write failed for {}: {}", pFileName, winErrorToString(GetLastError()));

  if (fclose(pFile) != 0)
    Fatal("Close failed for {}", pFileName);

  return true;
}

/* next four used in HashPJW */
#define	BITS_IN_int		32
#define	THREE_QUARTERS	((UINT) ((BITS_IN_int * 3) / 4))
#define	ONE_EIGHTH		((UINT) (BITS_IN_int / 8))
#define	HIGH_BITS		( ~((UINT)(~0) >> ONE_EIGHTH ))

///////////////////////////////////////////////////////////////////

/*
 * HashString
 *
 * Adaptation of Peter Weinberger's (PJW) generic hashing algorithm listed
 * in Binstock+Rex, "Practical Algorithms" p 69.
 *
 * Accepts string and returns hashed integer.
 */

UINT HashString(const char* String)
{
  UINT iHashValue, i;
  const char* c = String;

  ASSERT(String != NULL);
  ASSERT(*String != 0x0);

  for (iHashValue = 0; *c; ++c)
  {
    iHashValue = (iHashValue << ONE_EIGHTH) + *c;

    if ((i = iHashValue & HIGH_BITS) != 0)
      iHashValue = (iHashValue ^ i >> THREE_QUARTERS) & ~HIGH_BITS;
  }

  return iHashValue;
}

UINT HashStringIgnoreCase(const char* String)
{
  UINT iHashValue, i;
  const CHAR* c = String;

  ASSERT(String != NULL);
  ASSERT(*String != 0x0);

  for (iHashValue = 0; *c; ++c)
  {
    iHashValue = (iHashValue << ONE_EIGHTH) + (*c & 0xdf);

    if ((i = iHashValue & HIGH_BITS) != 0)
      iHashValue = (iHashValue ^ i >> THREE_QUARTERS) & ~HIGH_BITS;
  }

  return iHashValue;
}

#ifdef _DEBUG

int32_t PercentFunc(const char* File, uint32_t Line, int32_t a, int32_t b)
{
  if (b)
    return a * 100 / b;
  DebugTrace("Divide by 0 (PERCENT) in {} line %d\n", File, Line);

  return 100;
}

int32_t PerNumFunc(const char* File, uint32_t Line, int32_t range, int32_t a, int32_t b)
{
  if (b)
    return a * range / b;

  DebugTrace("Divide by 0 (PERNUM) in {} line %d\n", File, Line);

  return range;
}

#endif
