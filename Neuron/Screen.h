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

/* Return a pointer to the Direct3D9 object.
 * Legacy compatibility only; prefer Renderer::GetDX9Backend()->GetD3D().
 */
extern IDirect3D9* screenGetD3D(void);

/* Return a pointer to the Direct3D9 device.
 * Legacy compatibility only; prefer Renderer::GetDX9Backend()->GetDevice().
 */
extern IDirect3DDevice9* screenGetDevice(void);

/* Return a pointer to the back buffer surface.
 * Legacy compatibility only; prefer Renderer::GetDX9Backend()->GetBackBuffer().
 */
extern IDirect3DSurface9* screenGetBackBuffer(void);

/* Get back buffer format */
extern D3DFORMAT screenGetBackBufferFormat(void);

/* Get depth buffer format */
extern D3DFORMAT screenGetDepthFormat(void);

/* Flip back and front buffers (Present) */
extern void screenFlip(BOOL clearBackBuffer);

/* backDrop */
extern void screen_SetBackDrop(UWORD* newBackDropBmp, UDWORD width, UDWORD height);
extern void screen_StopBackDrop(void);
extern void screen_RestartBackDrop(void);
extern void screen_ReleaseBackDropTexture(void);

extern void screen_Upload(UWORD* newBackDropBmp);

/* fog */
void screen_SetFogColour(UDWORD newFogColour);

/* Toggle the display between full screen or windowed */
extern void screenToggleMode(void);

using SCREEN_MODE = enum _screen_mode
{
  SCREEN_FULLSCREEN,
  SCREEN_WINDOWED,
  SCREEN_FULLSCREEN_VIDEO
};

/* Get display mode (windowed or full screen) */
extern SCREEN_MODE screenGetMode(void);

/* Set palette entries (legacy support) */
extern void screenSetPalette(UDWORD first, UDWORD count, PALETTEENTRY* psPalette);

/* Return the best colour match when in a palettised mode */
extern uint8_t screenGetPalEntry(uint8_t red, uint8_t green, uint8_t blue);

/* Return the actual value that will be poked into screen memory
 * given an RGB value.
 */
extern UDWORD screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue);

/* Clear the back buffer */
extern void screenClear(D3DCOLOR color);

/* Test cooperative level and handle device lost */
extern BOOL screenTestCooperativeLevel(void);

#endif
