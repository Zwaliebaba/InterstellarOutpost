#pragma once

#include "dderror.h"
#include "LegacyDebug.h"
#include "DXInput.h"
#include "Fractions.h"
#include "FrameResource.h"
#include "input.h"
#include "ListMacs.h"
#include "StrRes.h"
#include "surface.h"
#include "Treap.h"
#include "Trig.h"

/* Initialize the frame work library */
BOOL frameInitialize(HINSTANCE hInstance, const char* pWindowName, UDWORD width, UDWORD height, UDWORD bitDepth, BOOL fullScreen,
                            BOOL bVidMem);

/* Shut down the framework library.
 * This clears up all the Direct Draw stuff and ensures
 * that Windows gets restored properly after Full screen mode.
 */
void frameShutDown(void);

/* The current status of the framework */
enum FRAME_STATUS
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
FRAME_STATUS frameUpdate(void);

/* Set the current cursor from a cursor handle */
void frameSetCursor(HCURSOR hNewCursor);

/* Set the current cursor from a Resource ID
 * This is the same as calling:
 *       frameSetCursor(LoadCursor(MAKEINTRESOURCE(resID)));
 * but with a bit of extra error checking.
 */
void frameSetCursorFromRes(WORD resID);

/* Returns the current frame we're on - used to establish whats on screen */
UDWORD frameGetFrameNumber(void);

/* Return the current frame rate */
UDWORD frameGetFrameRate(void);

/* The handle for the application window */
HWND frameGetWinHandle(void);

//enumerate all available direct draw devices
BOOL frameDDEnumerate(void);

// Return a string for a windows error code
char* winErrorToString(SDWORD error);

/* The default window procedure for the library.
 * This is initially set to the standard DefWindowProc, but can be changed
 * by this function.
 * Call this function with NULL to reset to DefWindowProc.
 */
using DEFWINPROCTYPE = LRESULT(*)(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);

/* Load the file with name pointed to by pFileName into a memory buffer. */
BOOL loadFile(const char* pFileName,		// The filename
                     uint8_t** ppFileData,	// A buffer containing the file contents
                     UDWORD* pFileSize);	// The size of this buffer

/* Load the file with name pointed to by pFileName into a memory buffer. */
// if allocate mem is true then the memory is allocated ... else it is already in ppFileData, and the max size is in pFileSize ... this is adjusted to the actual loaded file size
//   
BOOL loadFile2(const char* pFileName, uint8_t** ppFileData, UDWORD* pFileSize, BOOL AllocateMem);

/* Save the data in the buffer into the given file */
BOOL saveFile(char* pFileName, uint8_t* pFileData, UDWORD fileSize);

// load a file from disk into a fixed memory buffer
BOOL loadFileToBuffer(const char* pFileName, uint8_t* pFileBuffer, UDWORD bufferSize, UDWORD* pSize);

UINT HashString(const char* String);
UINT HashStringIgnoreCase(const char* String);
