/*
 * Screen.h
 *
 * Interface to the DirectX 9 display system.
 *
 */
#ifndef _screen_h
#define _screen_h

#include <d3d9.h>

/* Free up a COM object */
#undef RELEASE
#define RELEASE(x) if ((x) != NULL) {(void)(x)->Release(); (x) = NULL;}

/* Get back buffer format */
D3DFORMAT screenGetBackBufferFormat(void);

/* Get depth buffer format */
D3DFORMAT screenGetDepthFormat(void);

/* Flip back and front buffers (Present) */
void screenFlip(BOOL clearBackBuffer);

/* backDrop */
void screen_SetBackDrop(UWORD* newBackDropBmp, UDWORD width, UDWORD height);
void screen_SetBackDropTexture(IDirect3DTexture9* pTex);
void screen_StopBackDrop(void);
void screen_RestartBackDrop(void);
void screen_ReleaseBackDropTexture(void);

void screen_Upload(UWORD* newBackDropBmp);

/* fog */
void screen_SetFogColour(UDWORD newFogColour);

/* Toggle the display between full screen or windowed */
void screenToggleMode(void);

using SCREEN_MODE = enum _screen_mode
{
  SCREEN_FULLSCREEN,
  SCREEN_WINDOWED,
  SCREEN_FULLSCREEN_VIDEO
};

/* Get display mode (windowed or full screen) */
SCREEN_MODE screenGetMode(void);

/* Return the actual value that will be poked into screen memory
 * given an RGB value.
 */
UDWORD screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue);

/* Clear the back buffer */
void screenClear(D3DCOLOR color);

/* Test cooperative level and handle device lost */
BOOL screenTestCooperativeLevel(void);

#endif
