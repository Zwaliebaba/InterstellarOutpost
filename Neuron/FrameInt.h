#pragma once

/* Define the style and extended style of the window.
 * Need these to calculate the size the window should be when returning to
 * window mode.
 *
 * create a title bar, minimise button on the title bar,
 * automatic ShowWindow, get standard system menu on title bar
 */
#define WIN_STYLE (WS_CAPTION | WS_MINIMIZEBOX | WS_VISIBLE | WS_SYSMENU)

#define WIN_EXSTYLE	 WS_EX_APPWINDOW	// Go on task bar when iconified
#include "Screen.h"

/* Program hInstance */
extern HINSTANCE hInstance;

/* Handle for the main window */
extern HWND hWndMain;

/* Initialize the double buffered display */

bool screenInitialize(uint32_t width,			// Display width
                             uint32_t height,			// Display height
                             uint32_t bitDepth,		// Display bit depth
                             bool fullScreen,		// Whether to start windowed
                             // or full screen.
                             bool bVidMem,		// Whether to put surfaces in
                             // video memory
                             bool bDDraw,			// Whether to create ddraw surfaces												// video memory
                             HWND hWindow);		// The main windows handle


/* Release the D3D objects */
void screenShutDown(void);

/* Handle device lost/reset */
void screenRestoreSurfaces(void);

/* Deal with windows messages to maintain the state of the keyboard and mouse */
void inputProcessMessages(UINT message, WPARAM wParam, LPARAM lParam);

/* This is called once a frame so that the system can tell
 * whether a key was pressed this turn or held down from the last frame.
 */
void inputNewFrame(void);

/* Release all the allocated surfaces */
void surfShutDown(void);

/* Free current currently open widget file */
bool FreeCurrentWDG(void);

/* The Direct3D9 objects */
extern IDirect3D9* g_pD3D;
extern IDirect3DDevice9* g_pD3DDevice;

/* The Current screen size and bit depth */
extern uint32_t screenWidth;
extern uint32_t screenHeight;
extern uint32_t screenDepth;

/* Which modes the library can run in */
enum DISPLAY_MODES
{
  MODE_BOTH,			// Can run both windowed and full screen
  MODE_WINDOWED,		// Can only run windowed, not full screen
  MODE_FULLSCREEN,	// Can only run full screen not windowed
  MODE_8BITFUDGE,		// Legacy - not used in DX9
};

/* The current screen mode (full screen/windowed) */
extern SCREEN_MODE screenMode;

/* Which mode (of operation) the library is running in */
extern DISPLAY_MODES displayMode;

// The possible flip states
using FLIP_STATE = enum _flip_state
{
  FLIP_IDLE,
  FLIP_STARTED,
  FLIP_FINISHED,
};
extern FLIP_STATE screenFlipState;

// The critical section for the screen flipping
extern CRITICAL_SECTION sScreenFlipCritical;

// The semaphore for the screen flipping
extern HANDLE hScreenFlipSemaphore;
