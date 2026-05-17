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
bool frameInitialize(HINSTANCE hInstance, const char* pWindowName, uint32_t width, uint32_t height, uint32_t bitDepth, bool fullScreen,
                            bool bVidMem);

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
uint32_t frameGetFrameNumber(void);

/* Return the current frame rate */
uint32_t frameGetFrameRate(void);

/* The handle for the application window */
HWND frameGetWinHandle(void);

//enumerate all available direct draw devices
bool frameDDEnumerate(void);

// Return a string for a windows error code
char* winErrorToString(int32_t error);

/* The default window procedure for the library.
 * This is initially set to the standard DefWindowProc, but can be changed
 * by this function.
 * Call this function with NULL to reset to DefWindowProc.
 */
using DEFWINPROCTYPE = LRESULT(*)(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);

/* Load the file with name pointed to by pFileName into a memory buffer. */
bool loadFile(const char* pFileName,		// The filename
                     uint8_t** ppFileData,	// A buffer containing the file contents
                     uint32_t* pFileSize);	// The size of this buffer

/* Load the file with name pointed to by pFileName into a memory buffer. */
// if allocate mem is true then the memory is allocated ... else it is already in ppFileData, and the max size is in pFileSize ... this is adjusted to the actual loaded file size
//   
bool loadFile2(const char* pFileName, uint8_t** ppFileData, uint32_t* pFileSize, bool AllocateMem);

/* Save the data in the buffer into the given file */
bool saveFile(char* pFileName, uint8_t* pFileData, uint32_t fileSize);

// load a file from disk into a fixed memory buffer
bool loadFileToBuffer(const char* pFileName, uint8_t* pFileBuffer, uint32_t bufferSize, uint32_t* pSize);

UINT HashString(const char* String);
UINT HashStringIgnoreCase(const char* String);
