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
inline uint16_t pie_PackRGB565(uint8_t r, uint8_t g, uint8_t b)
{
  return static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

void pie_Line(int x0, int y0, int x1, int y1, uint32 colour);
void pie_Box(int x0, int y0, int x1, int y1, uint32 colour);
void pie_BoxFillIndex(int x0, int y0, int x1, int y1, uint32 colour);
void pie_BoxFill(int x0, int y0, int x1, int y1, uint32 colour);
void pie_DrawImageFileID(IMAGEFILE* ImageFile, uint16_t ID, int x, int y);
void pie_ImageFileID(const IMAGEFILE* ImageFile, uint16_t ID, int x, int y);
void pie_ImageFileIDTile(IMAGEFILE* ImageFile, uint16_t ID, int x, int y, int x0, int y0, int Width, int Height);

void pie_TransBoxFill(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
void pie_UniTransBoxFill(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgb, uint32_t transparency);

void pie_DrawRect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, bool bClip);

void pie_DownLoadRadar(const DWORD* buffer, uint32_t texPageID);
void pie_RenderRadar(IMAGEDEF* Image, const DWORD* Bmp, uint32_t Modulus, int x, int y);

void pie_UploadDisplayBuffer(const char* DisplayBuffer);

void pie_D3DSetupRenderForFlip(int32_t surfaceOffsetX, int32_t surfaceOffsetY, uint16_t* pSrcData, int32_t srcWidth, int32_t srcHeight,
                                      int32_t srcStride);
void pie_D3DRenderForFlip(void);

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

void pie_LoadBackDrop(SCREENTYPE screenType, bool b3DFX);
void pie_ResetBackDrop(void);
