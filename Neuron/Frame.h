#pragma once

#include "Block.h"
#include "dderror.h"
#include "LegacyDebug.h"
#include "DXInput.h"
#include "Font.h"
#include "Fractions.h"
#include "FrameResource.h"
#include "Heap.h"
#include "Image.h"
#include "input.h"
#include "ListMacs.h"
#include "mem.h"
#include "screen.h"
#include "StrRes.h"
#include "surface.h"
#include "Treap.h"
#include "Trig.h"
#include "w95trace.h"

/* Initialize the frame work library */
extern BOOL frameInitialize(HINSTANCE hInstance, const STRING* pWindowName, UDWORD width, UDWORD height, UDWORD bitDepth, BOOL fullScreen,
                            BOOL bVidMem);

/* Shut down the framework library.
 * This clears up all the Direct Draw stuff and ensures
 * that Windows gets restored properly after Full screen mode.
 */
extern void frameShutDown(void);

/* The current status of the framework */
using FRAME_STATUS = enum _frame_status
{
  FRAME_OK,			// Everything normal
  FRAME_KILLFOCUS,	// The main app window has lost focus (might well want to pause)
  FRAME_SETFOCUS,		// The main app window has focus back
  FRAME_QUIT,			// The main app window has been told to quit
};

/* Call this each cycle to allow the framework to deal with
 * windows messages, and do general house keeping.
 *
 * Returns FRAME_STATUS.
 */
extern FRAME_STATUS frameUpdate(void);

/* If cursor on is TRUE the windows cursor will be displayed over the game window
 * (and in full screen mode).  If it is FALSE the cursor will not be displayed.
 */
extern void frameShowCursor(BOOL cursorOn);

/* Set the current cursor from a cursor handle */
extern void frameSetCursor(HCURSOR hNewCursor);

/* Set the current cursor from a Resource ID
 * This is the same as calling:
 *       frameSetCursor(LoadCursor(MAKEINTRESOURCE(resID)));
 * but with a bit of extra error checking.
 */
extern void frameSetCursorFromRes(WORD resID);

/* Returns the current frame we're on - used to establish whats on screen */
extern UDWORD frameGetFrameNumber(void);

/* Return the current frame rate */
extern UDWORD frameGetFrameRate(void);

/* Return the overall frame rate */
extern UDWORD frameGetOverallRate(void);

/* Return the frame rate for the last second */
extern UDWORD frameGetRecentRate(void);

/* The handle for the application window */
extern HWND frameGetWinHandle(void);

//enumerate all available direct draw devices
extern BOOL frameDDEnumerate(void);

extern SDWORD frameGetNumDDDevices(void);

extern char* frameGetDDDeviceName(SDWORD);

// Return a string for a windows error code
extern STRING* winErrorToString(SDWORD error);

/* The default window procedure for the library.
 * This is initially set to the standard DefWindowProc, but can be changed
 * by this function.
 * Call this function with NULL to reset to DefWindowProc.
 */
using DEFWINPROCTYPE = LRESULT(*)(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
extern void frameSetWindowProc(DEFWINPROCTYPE winProc);

/* Load the file with name pointed to by pFileName into a memory buffer. */
extern BOOL loadFile(const STRING* pFileName,		// The filename
                     UBYTE** ppFileData,	// A buffer containing the file contents
                     UDWORD* pFileSize);	// The size of this buffer

/* Load the file with name pointed to by pFileName into a memory buffer. */
// if allocate mem is true then the memory is allocated ... else it is already in ppFileData, and the max size is in pFileSize ... this is adjusted to the actual loaded file size
//   
BOOL loadFile2(const STRING* pFileName, UBYTE** ppFileData, UDWORD* pFileSize, BOOL AllocateMem);

/* Save the data in the buffer into the given file */
extern BOOL saveFile(STRING* pFileName, UBYTE* pFileData, UDWORD fileSize);

#ifdef _WIN32
// load a file from disk into a fixed memory buffer
extern BOOL loadFileToBuffer(const STRING* pFileName, UBYTE* pFileBuffer, UDWORD bufferSize, UDWORD* pSize);
// as above but returns quietly if no file found
extern BOOL loadFileToBufferNoError(const STRING* pFileName, UBYTE* pFileBuffer, UDWORD bufferSize, UDWORD* pSize);

extern SDWORD ftol(float f);

#endif

UINT HashString(const char* String);
UINT HashStringIgnoreCase(const char* String);
