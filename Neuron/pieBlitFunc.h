#pragma once

#include "pieDef.h"

/*
 *	Global Definitions
 */

#define BACKDROP_WIDTH	640
#define BACKDROP_HEIGHT	480

/*
 *	Global Variables
 */

/*
 *	Global ProtoTypes
 */

/* Pack an RGB triple into a 16-bit 565 colour (backdrop buffer format). */
inline UWORD pie_PackRGB565(uint8_t r, uint8_t g, uint8_t b)
{
  return static_cast<UWORD>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

extern void pie_Line(int x0, int y0, int x1, int y1, uint32 colour);
extern void pie_Box(int x0, int y0, int x1, int y1, uint32 colour);
extern void pie_BoxFillIndex(int x0, int y0, int x1, int y1, uint32 colour);
extern void pie_BoxFill(int x0, int y0, int x1, int y1, uint32 colour);
extern void pie_DrawImageFileID(IMAGEFILE* ImageFile, UWORD ID, int x, int y);
extern void pie_ImageFileID(const IMAGEFILE* ImageFile, UWORD ID, int x, int y);
extern void pie_ImageFileIDTile(IMAGEFILE* ImageFile, UWORD ID, int x, int y, int x0, int y0, int Width, int Height);

extern void pie_TransBoxFill(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1);
extern void pie_UniTransBoxFill(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, UDWORD rgb, UDWORD transparency);

extern void pie_DrawRect(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, UDWORD colour, BOOL bClip);

extern void pie_DownLoadRadar(const DWORD* buffer, UDWORD texPageID);
extern void pie_RenderRadar(IMAGEDEF* Image, const DWORD* Bmp, UDWORD Modulus, int x, int y);

extern void pie_UploadDisplayBuffer(const char* DisplayBuffer);

extern void pie_D3DSetupRenderForFlip(SDWORD surfaceOffsetX, SDWORD surfaceOffsetY, UWORD* pSrcData, SDWORD srcWidth, SDWORD srcHeight,
                                      SDWORD srcStride);
extern void pie_D3DRenderForFlip(void);

using SCREENTYPE = enum _screenType
{
  SCREEN_RANDOMBDROP,
  SCREEN_CREDITS,
  SCREEN_MISSIONEND,
  SCREEN_SLIDE1,
  SCREEN_SLIDE2,
  SCREEN_SLIDE3,
  SCREEN_SLIDE4,
  SCREEN_SLIDE5,
  SCREEN_COVERMOUNT,
};

extern void pie_LoadBackDrop(SCREENTYPE screenType, BOOL b3DFX);
extern void pie_ResetBackDrop(void);
