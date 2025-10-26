/*
 * Screen.h
 *
 * Interface to the Direct Draw double buffered display.
 *
 */
#ifndef _screen_h
#define _screen_h

#include <ddraw.h>

/* Free up a COM object */
#undef RELEASE
#define RELEASE(x) if ((x) != NULL) {(void)(x)->Release(); (x) = NULL;}

/* Return a pointer to the Direct Draw objects */
extern LPDIRECTDRAW4 screenGetDDObject(void);

/* Return a pointer to the Direct Draw back buffer surface */
extern LPDIRECTDRAWSURFACE4 screenGetSurface(void);

/* Return a pointer to the front buffer pixel format */
extern DDPIXELFORMAT* screenGetFrontBufferPixelFormat(void);

/* Return a pointer to the back buffer pixel format */
extern DDPIXELFORMAT* screenGetBackBufferPixelFormat(void);

/* Flip back and front buffers */
extern void screenFlip(BOOL clearBackBuffer);

/* backDrop */
extern void screen_SetBackDrop(UWORD* newBackDropBmp, UDWORD width, UDWORD height);
extern void screen_StopBackDrop(void);
extern void screen_RestartBackDrop(void);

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

/* Set palette entries for the display buffer
 * first specifies the first palette entry. count the number of entries
 * The psPalette should have at least first + count entries in it.
 */
extern void screenSetPalette(UDWORD first, UDWORD count, PALETTEENTRY* psPalette);

/* Return the best colour match when in a palettised mode */
extern uint8_t screenGetPalEntry(uint8_t red, uint8_t green, uint8_t blue);

/* Blit the source rectangle of the surface
 * to the back buffer at the given location.
 * The blit is clipped to the screen size.
 */
extern void screenBlit(SDWORD destX, SDWORD destY,		// The location on screen
                       LPDIRECTDRAWSURFACE4 psSurf,		// The surface to blit from
                       UDWORD srcX, UDWORD srcY, UDWORD width, UDWORD height);	// The source rectangle from the surface

// The tile number

/* Return the actual value that will be poked into screen memory
 * given an RGB value.  The value is padded with zeros up to a
 * UDWORD but is based on the bit depth of the screen mode.
 */
extern UDWORD screenGetCacheColour(uint8_t red, uint8_t green, uint8_t blue);

/* Draw an ellipse, and therefore circles too by specifying bounding box */

#endif
