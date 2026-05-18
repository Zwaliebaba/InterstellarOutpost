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
void screenFlip(bool clearBackBuffer);

/* backDrop */
void screen_SetBackDrop(uint16_t* newBackDropBmp, uint32_t width, uint32_t height);
void screen_SetBackDropTexture(IDirect3DTexture9* pTex);
/* DX12: set the backdrop from a DX12DrawLayer texture-registry index */
void screen_SetBackDropTextureDX12(int textureIndex);
void screen_StopBackDrop(void);
void screen_RestartBackDrop(void);
void screen_ReleaseBackDropTexture(void);

void screen_Upload(uint16_t* newBackDropBmp);

/* fog */
void screen_SetFogColour(uint32_t newFogColour);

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
uint32_t screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue);

/* Clear the back buffer */
void screenClear(D3DCOLOR color);

/* Test cooperative level and handle device lost */
bool screenTestCooperativeLevel(void);

#endif
