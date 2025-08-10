#include "pch.h"
#include "pieBlitFunc.h"
#include <time.h>
#include "Screen.h"
#include "dx6TexMan.h"
#include "pcx.h"
#include "pieClip.h"
#include "pieFunc.h"
#include "pieMode.h"
#include "piePalette.h"
#include "pieState.h"
#include "piedef.h"
#include "rendMode.h"

#ifndef PIEPSX
UWORD backDropBmp[BACKDROP_WIDTH * BACKDROP_HEIGHT * 2];
SDWORD gSurfaceOffsetX;
SDWORD gSurfaceOffsetY;
UWORD* pgSrcData = NULL;
SDWORD gSrcWidth;
SDWORD gSrcHeight;
SDWORD gSrcStride;

#define COLOURINTENSITY 0xffffffff

PIESTYLE rendStyle;
POINT rectVerts[4];

void pie_Line(const int x0, const int y0, const int x1, const int y1, const uint32 colour)
{
  PIELIGHT light;
  iColour* psPalette;

  pie_SetRendMode(REND_FLAT);
  pie_SetColour(colour);
  pie_SetTexturePage(-1);

  switch (pie_GetRenderEngine())
  {
    case ENGINE_D3D:
      /* Get our colour values from the ivis palette */
      psPalette = pie_GetGamePal();
      light.byte.r = psPalette[colour].r;
      light.byte.g = psPalette[colour].g;
      light.byte.b = psPalette[colour].b;
      light.byte.a = MAX_UB_LIGHT;
      pie_DrawLine(x0, y0, x1, y1, light.argb, TRUE);
    default:
      break;
  }
}

void pie_Box(int x0, int y0, int x1, int y1, const uint32 colour)
{
  PIELIGHT light;
  iColour* psPalette;

  pie_SetRendMode(REND_FLAT);
  pie_SetColour(colour);
  pie_SetTexturePage(-1);

  if (x0 > psRendSurface->clip.right || x1 < psRendSurface->clip.left || y0 > psRendSurface->clip.bottom || y1 < psRendSurface->clip
    .top)
    return;

  if (x0 < psRendSurface->clip.left)
    x0 = psRendSurface->clip.left;
  if (x1 > psRendSurface->clip.right)
    x1 = psRendSurface->clip.right;
  if (y0 < psRendSurface->clip.top)
    y0 = psRendSurface->clip.top;
  if (y1 > psRendSurface->clip.bottom)
    y1 = psRendSurface->clip.bottom;

  psPalette = pie_GetGamePal();
  /* Get our colour values from the ivis palette */
  light.byte.r = psPalette[colour].r;
  light.byte.g = psPalette[colour].g;
  light.byte.b = psPalette[colour].b;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawLine(x0, y0, x1, y0, light.argb, FALSE);
  pie_DrawLine(x1, y0, x1, y1, light.argb, FALSE);
  pie_DrawLine(x1, y1, x0, y1, light.argb, FALSE);
  pie_DrawLine(x0, y1, x0, y0, light.argb, FALSE);
}

void pie_BoxFillIndex(int x0, int y0, int x1, int y1, const UBYTE colour)
{
  PIELIGHT light;
  iColour* psPalette;

  pie_SetRendMode(REND_FLAT);
  pie_SetTexturePage(-1);

  if (x0 > psRendSurface->clip.right || x1 < psRendSurface->clip.left || y0 > psRendSurface->clip.bottom || y1 < psRendSurface->clip
    .top)
    return;

  if (x0 < psRendSurface->clip.left)
    x0 = psRendSurface->clip.left;
  if (x1 > psRendSurface->clip.right)
    x1 = psRendSurface->clip.right;
  if (y0 < psRendSurface->clip.top)
    y0 = psRendSurface->clip.top;
  if (y1 > psRendSurface->clip.bottom)
    y1 = psRendSurface->clip.bottom;

  /* Get our colour values from the ivis palette */
  psPalette = pie_GetGamePal();
  light.byte.r = psPalette[colour].r;
  light.byte.g = psPalette[colour].g;
  light.byte.b = psPalette[colour].b;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawRect(x0, y0, x1, y1, light.argb, FALSE);
}

void pie_BoxFill(int x0, int y0, int x1, int y1, const uint32 colour)
{
  PIELIGHT light;

  pie_SetRendMode(REND_FLAT);
  pie_SetTexturePage(-1);

  if (x0 > psRendSurface->clip.right || x1 < psRendSurface->clip.left || y0 > psRendSurface->clip.bottom || y1 < psRendSurface->clip
    .top)
    return;

  if (x0 < psRendSurface->clip.left)
    x0 = psRendSurface->clip.left;
  if (x1 > psRendSurface->clip.right)
    x1 = psRendSurface->clip.right;
  if (y0 < psRendSurface->clip.top)
    y0 = psRendSurface->clip.top;
  if (y1 > psRendSurface->clip.bottom)
    y1 = psRendSurface->clip.bottom;

  /* Get our colour values from the ivis palette */
  light.argb = colour;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawRect(x0, y0, x1, y1, light.argb, FALSE);
}

void pie_TransBoxFill(const SDWORD x0, const SDWORD y0, const SDWORD x1, const SDWORD y1)
{
  UDWORD rgb = (pie_FILLRED << 16) | (pie_FILLGREEN << 8) | pie_FILLBLUE;//blue
  UDWORD transparency = pie_FILLTRANS;
  pie_UniTransBoxFill(x0, y0, x1, y1, rgb, transparency);
}

void pie_UniTransBoxFill(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, const UDWORD rgb, UDWORD transparency)
{
  UDWORD light;

  if (x0 > psRendSurface->clip.right || x1 < psRendSurface->clip.left || y0 > psRendSurface->clip.bottom || y1 < psRendSurface->clip
    .top)
    return;

  if (x0 < psRendSurface->clip.left)
    x0 = psRendSurface->clip.left;
  if (x1 > psRendSurface->clip.right)
    x1 = psRendSurface->clip.right;
  if (y0 < psRendSurface->clip.top)
    y0 = psRendSurface->clip.top;
  if (y1 > psRendSurface->clip.bottom)
    y1 = psRendSurface->clip.bottom;

  if (transparency == 0)
    transparency = 127;
  pie_SetTexturePage(-1);
  pie_SetRendMode(REND_ALPHA_FLAT);
  light = (rgb & 0x00ffffff) + (transparency << 24);
  pie_DrawRect(x0, y0, x1, y1, light, FALSE);
}

void pie_DrawImageFileID(const IMAGEFILE* ImageFile, const UWORD ID, int x, int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  assert(ID < ImageFile->Header.NumImages);
  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  pieImage.texPage = ImageFile->TPageIDs[Image->TPageID];
  pieImage.tu = Image->Tu;
  pieImage.tv = Image->Tv;
  pieImage.tw = Image->Width;
  pieImage.th = Image->Height;
  dest.x = x + Image->XOffset;
  dest.y = y + Image->YOffset;
  dest.w = Image->Width;
  dest.h = Image->Height;
  pie_DrawImage(&pieImage, &dest, &rendStyle);
}

BOOL bAddSprites = FALSE;
UDWORD addSpriteLevel;

void pie_SetAdditiveSprites(const BOOL val) { bAddSprites = val; }

void pie_SetAdditiveSpriteLevel(const UDWORD val) { addSpriteLevel = val; }

BOOL pie_GetAdditiveSprites(void) { return (bAddSprites); }

void pie_ImageFileID(const IMAGEFILE* ImageFile, const UWORD ID, int x, int y)
{
  iBitmap* bmp;
  UDWORD modulus;
  PIEIMAGE pieImage;
  PIERECT dest;
  SDWORD width;
  SDWORD height;
  SDWORD delta;

  assert(ID < ImageFile->Header.NumImages);
  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  if (pie_GetAdditiveSprites())
  {
    pie_SetBilinear(TRUE);
    pie_SetRendMode(REND_ALPHA_TEX);
    pie_SetColour(addSpriteLevel);
    pie_SetColourKeyedBlack(TRUE);
  }
  else
  {
    pie_SetBilinear(FALSE);
    pie_SetRendMode(REND_GOURAUD_TEX);
    pie_SetColour(COLOURINTENSITY);
    pie_SetColourKeyedBlack(TRUE);
  }

  pieImage.texPage = ImageFile->TPageIDs[Image->TPageID];
  pieImage.tu = Image->Tu;
  pieImage.tv = Image->Tv;
  pieImage.tw = Image->Width;
  pieImage.th = Image->Height;
  dest.x = x + Image->XOffset;
  dest.y = y + Image->YOffset;
  dest.w = Image->Width;
  dest.h = Image->Height;
  pie_DrawImage(&pieImage, &dest, &rendStyle);
}

void pie_ImageFileIDTile(const IMAGEFILE* ImageFile, const UWORD ID, const int x, const int y, const int x0, const int y0,
                         const int Width, const int Height)
{
  SDWORD hRep, hRemainder, vRep, vRemainder;
  PIEIMAGE pieImage;
  PIERECT dest;
  assert(ID < ImageFile->Header.NumImages);

  assert(x0 == 0);
  assert(y0 == 0);

  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  pie_SetBilinear(FALSE);
  pie_SetRendMode(REND_GOURAUD_TEX);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(TRUE);

  pieImage.texPage = ImageFile->TPageIDs[Image->TPageID];
  pieImage.tu = Image->Tu;
  pieImage.tv = Image->Tv;
  pieImage.tw = Image->Width;
  pieImage.th = Image->Height;

  dest.x = x + Image->XOffset;
  dest.y = y + Image->YOffset;
  dest.w = Image->Width;
  dest.h = Image->Height;

  vRep = Height / Image->Height;
  vRemainder = Height - (vRep * Image->Height);

  while (vRep > 0)
  {
    hRep = Width / Image->Width;
    hRemainder = Width - (hRep * Image->Width);
    pieImage.tw = Image->Width;
    dest.x = x + Image->XOffset;
    dest.w = Image->Width;
    while (hRep > 0)
    {
      pie_DrawImage(&pieImage, &dest, &rendStyle);
      hRep--;
      dest.x += Image->Width;
    }
    //draw remainder
    if (hRemainder > 0)
    {
      pieImage.tw = hRemainder;
      dest.w = hRemainder;
      pie_DrawImage(&pieImage, &dest, &rendStyle);
    }
    vRep--;
    dest.y += Image->Height;
  }
  //draw remainder
  if (vRemainder > 0)
  {
    hRep = Width / Image->Width;
    hRemainder = Width - (hRep * Image->Width);
    pieImage.th = vRemainder;
    dest.h = vRemainder;
    //as above
    {
      pieImage.tw = Image->Width;
      dest.x = x + Image->XOffset;
      dest.w = Image->Width;
      while (hRep > 0)
      {
        pie_DrawImage(&pieImage, &dest, &rendStyle);
        hRep--;
        dest.x += Image->Width;
      }
      //draw remainder
      if (hRemainder > 0)
      {
        pieImage.tw = hRemainder;
        dest.w = hRemainder;
        pie_DrawImage(&pieImage, &dest, &rendStyle);
      }
    }
  }
}

void pie_ImageFileIDStretch(const IMAGEFILE* ImageFile, const UWORD ID, const int x, const int y, const int Width, const int Height)
{
  PIEIMAGE pieImage;
  PIERECT dest;
  assert(ID < ImageFile->Header.NumImages);

  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  pie_SetBilinear(FALSE);
  pie_SetRendMode(REND_GOURAUD_TEX);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(TRUE);

      pieImage.texPage = ImageFile->TPageIDs[Image->TPageID];
      pieImage.tu = Image->Tu;
      pieImage.tv = Image->Tv;
      pieImage.tw = Image->Width;
      pieImage.th = Image->Height;

      dest.x = x + Image->XOffset;
      dest.y = y + Image->YOffset;
      dest.w = Width;
      dest.h = Height;
      pie_DrawImage(&pieImage, &dest, &rendStyle);
}

void pie_ImageDef(const IMAGEDEF* Image, iBitmap* Bmp, const UDWORD Modulus, const int x, const int y, const BOOL bBilinear)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  pie_SetBilinear(bBilinear);	//changed by alex 19 oct 98
  pie_SetRendMode(REND_GOURAUD_TEX);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(TRUE);

  pieImage.texPage = Image->TPageID;
  pieImage.tu = Image->Tu;
  pieImage.tv = Image->Tv;
  pieImage.tw = Image->Width;
  pieImage.th = Image->Height;
  dest.x = x + Image->XOffset;
  dest.y = y + Image->YOffset;
  dest.w = Image->Width;
  dest.h = Image->Height;
  pie_DrawImage(&pieImage, &dest, &rendStyle);
  pie_SetBilinear(FALSE);	//changed by alex 19 oct 98
}

void pie_ImageDefTrans(IMAGEDEF* Image, iBitmap* Bmp, const UDWORD Modulus, const int x, const int y, int TransRate)
{
  pie_ImageDef(Image, Bmp, Modulus, x, y,FALSE);
}

void pie_UploadDisplayBuffer(UBYTE* DisplayBuffer)
{
  //only call inside D3D render
  pie_GlobalRenderEnd(FALSE);
  screen_Upload(DisplayBuffer);
  screen_SetBackDrop(DisplayBuffer, pie_GetVideoBufferWidth(), pie_GetVideoBufferHeight());
  pie_GlobalRenderBegin();
}

BOOL pie_InitRadar(void) { return TRUE; }

BOOL pie_ShutdownRadar(void) { return TRUE; }

void pie_DownLoadRadar(unsigned char* buffer, UDWORD texPageID) { dtm_LoadRadarSurface(buffer); }

void pie_RenderRadar(IMAGEDEF* Image, iBitmap* Bmp, const UDWORD Modulus, const int x, const int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;
  pie_SetBilinear(TRUE);
  pie_SetRendMode(REND_GOURAUD_TEX);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(TRUE);
  //special case function because texture is held outside of texture list
  pieImage.texPage = RADAR_TEXPAGE_D3D;
  pieImage.tu = 0;
  pieImage.tv = 0;
  pieImage.tw = dtm_GetRadarTexImageSize();
  pieImage.th = dtm_GetRadarTexImageSize();
  dest.x = x;
  dest.y = y;
  dest.w = 128;
  dest.h = 128;
  pie_DrawImage(&pieImage, &dest, &rendStyle);
}

void pie_RenderRadarRotated(IMAGEDEF* Image, iBitmap* Bmp, const UDWORD Modulus, const int x, const int y, int angle)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  pie_SetBilinear(TRUE);
  pie_SetRendMode(REND_GOURAUD_TEX);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(TRUE);
  //special case function because texture is held outside of texture list
  pieImage.texPage = RADAR_TEXPAGE_D3D;
  pieImage.tu = 0;
  pieImage.tv = 0;
  pieImage.tw = dtm_GetRadarTexImageSize();
  pieImage.th = dtm_GetRadarTexImageSize();
  dest.x = x;
  dest.y = y;
  dest.w = 128;
  dest.h = 128;
  pie_DrawImage(&pieImage, &dest, &rendStyle);
}

/*	Converts an 8 bit raw (palettised) source image to
	a 16 bit argb destination image 
*/
void bufferTo16Bit(const UBYTE* origBuffer, UWORD* newBuffer, const BOOL b3DFX)
{
  BYTE ap = 0, ac = 0, rp = 0, rc = 0, gp = 0, gc = 0, bp = 0, bc = 0;

  if (b3DFX)
  {
    // 565 RGB
    ap = 16;
    ac = 0;
    rp = 11;
    rc = 5;
    gp = 5;
    gc = 6;
    bp = 0;
    bc = 5;
  }
  else
  {
    DDPIXELFORMAT* DDPixelFormat = screenGetBackBufferPixelFormat();
    /*
    // Cannot playback if not 16bit mode 
    */
    if (DDPixelFormat->dwRGBBitCount == 16)
    {
      /*
      // Find out the RGB type of the surface and tell the codec...
      */
      ULONG mask = DDPixelFormat->dwRGBAlphaBitMask;
      if (mask != 0)
      {
        while (!(mask & 1))
        {
          mask >>= 1;
          ap++;
        }
      }
      while ((mask & 1))
      {
        mask >>= 1;
        ac++;
      }

      mask = DDPixelFormat->dwRBitMask;
      if (mask != 0)
      {
        while (!(mask & 1))
        {
          mask >>= 1;
          rp++;
        }
      }
      while ((mask & 1))
      {
        mask >>= 1;
        rc++;
      }

      mask = DDPixelFormat->dwGBitMask;
      if (mask != 0)
      {
        while (!(mask & 1))
        {
          mask >>= 1;
          gp++;
        }
      }
      while ((mask & 1))
      {
        mask >>= 1;
        gc++;
      }

      mask = DDPixelFormat->dwBBitMask;
      if (mask != 0)
      {
        while (!(mask & 1))
        {
          mask >>= 1;
          bp++;
        }
      }
      while ((mask & 1))
      {
        mask >>= 1;
        bc++;
      }
    }
  }

  /*
    640*480, 8 bit colour source image 
    640*480, 16 bit colour destination image
  */
  UDWORD size = BACKDROP_WIDTH * BACKDROP_HEIGHT;//pie_GetVideoBufferWidth()*pie_GetVideoBufferHeight();
  for (UDWORD i = 0; i < size; i++)
  {
    iColour* psPalette = pie_GetGamePal();
    /* Get the next colour */
    UBYTE paletteIndex = *origBuffer++;
    /* Flush out destination word (and alpha bits) */
    UWORD newColour = 0;
    /* Get red bits - 5 */
    UWORD gun = (UWORD)(psPalette[paletteIndex].r >> (8 - rc));
    gun = gun << rp;
    newColour += gun;
    /* Get green bits - 6 */
    gun = (UWORD)(psPalette[paletteIndex].g >> (8 - gc));
    gun = gun << gp;
    newColour += gun;
    /* Get blue bits - 5 */
    gun = (UWORD)(psPalette[paletteIndex].b >> (8 - bc));
    gun = gun << bp;
    newColour += gun;
    /* Copy over */
    *newBuffer++ = newColour;
  }
}

void pie_ResetBackDrop(void) { screen_SetBackDrop(backDropBmp, BACKDROP_WIDTH, BACKDROP_HEIGHT); }

void pie_LoadBackDrop(const SCREENTYPE screenType, const BOOL b3DFX)
{
  iSprite backDropSprite;
  iBitmap tempBmp[BACKDROP_WIDTH * BACKDROP_HEIGHT];
  CHAR backd[128];
  SDWORD bitDepth;

  if (b3DFX)
    bitDepth = 16;
  else
  {
    DDPIXELFORMAT* pDDPixelFormat = screenGetBackBufferPixelFormat();
    if (pDDPixelFormat->dwRGBBitCount == 16)
      bitDepth = 16;
    else
      bitDepth = 8;
  }

  //randomly load in a backdrop piccy.
  srand((unsigned)time(NULL));

  UDWORD chooser0 = 0;
  UDWORD chooser1 = rand() % 7;

  backDropSprite.width = BACKDROP_WIDTH;
  backDropSprite.height = BACKDROP_HEIGHT;
  if (bitDepth == 8)
    backDropSprite.bmp = (UBYTE*)backDropBmp;
  else
    backDropSprite.bmp = tempBmp;

  switch (screenType)
  {
    case SCREEN_RANDOMBDROP:
      sprintf(backd, "texpages\\bdrops\\%d%d-bdrop.pcx", chooser0, chooser1);
      break;
    case SCREEN_COVERMOUNT:
      sprintf(backd, "texpages\\bdrops\\demo-bdrop.pcx");
      break;
    case SCREEN_MISSIONEND:
      sprintf(backd, "texpages\\bdrops\\missionend.pcx");
      break;
    case SCREEN_SLIDE1:
      sprintf(backd, "texpages\\slides\\slide1.pcx");
      break;
    case SCREEN_SLIDE2:
      sprintf(backd, "texpages\\slides\\slide2.pcx");
      break;
    case SCREEN_SLIDE3:
      sprintf(backd, "texpages\\slides\\slide3.pcx");
      break;
    case SCREEN_SLIDE4:
      sprintf(backd, "texpages\\slides\\slide4.pcx");
      break;
    case SCREEN_SLIDE5:
      sprintf(backd, "texpages\\slides\\slide5.pcx");
      break;

    case SCREEN_CREDITS:
      sprintf(backd, "texpages\\bdrops\\credits.pcx");
      break;

    default:
      sprintf(backd, "texpages\\bdrops\\credits.pcx");
      break;
  }
  if (!pie_PCXLoadToBuffer(backd, &backDropSprite, NULL))
    return;

  if (bitDepth != 8)
    bufferTo16Bit(tempBmp, backDropBmp, b3DFX);		// convert

  screen_SetBackDrop(backDropBmp, BACKDROP_WIDTH, BACKDROP_HEIGHT);
}

void pie_D3DSetupRenderForFlip(const SDWORD surfaceOffsetX, const SDWORD surfaceOffsetY, UWORD* pSrcData, const SDWORD srcWidth,
                               const SDWORD srcHeight, const SDWORD srcStride)
{
  gSurfaceOffsetX = surfaceOffsetX;
  gSurfaceOffsetY = surfaceOffsetY;
  pgSrcData = pSrcData;
  gSrcWidth = srcWidth;
  gSrcHeight = srcHeight;
  gSrcStride = srcStride;
}

void pie_D3DRenderForFlip(void)
{
  if (pgSrcData != NULL)
  {
    pie_RenderImageToSurface(screenGetSurface(), gSurfaceOffsetX, gSurfaceOffsetY, pgSrcData, gSrcWidth, gSrcHeight, gSrcStride);
    pgSrcData = NULL;
  }
}

#endif
