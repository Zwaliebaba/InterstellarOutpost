#include "pch.h"
#include "Screen.h"
#include "DX12DrawLayer.h"
#include "Renderer.h"
#include "pieBlitFunc.h"
#include "pieMode.h"
#include "pieState.h"
#include "pieclip.h"
#include "piedef.h"
#include "rendmode.h"

int32_t gSurfaceOffsetX;
int32_t gSurfaceOffsetY;
uint16_t* pgSrcData = nullptr;
int32_t gSrcWidth;
int32_t gSrcHeight;
int32_t gSrcStride;

#define COLOURINTENSITY 0xffffffff

/*
 *	Local Variables
 */

PIESTYLE rendStyle;

void pie_DrawImageFileID(IMAGEFILE* ImageFile, uint16_t ID, int x, int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  ASSERT(ID < ImageFile->Header.NumImages);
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

bool bAddSprites = false;
uint32_t addSpriteLevel;

bool pie_GetAdditiveSprites(void) { return (bAddSprites); }

void pie_ImageFileID(const IMAGEFILE* ImageFile, uint16_t ID, int x, int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  ASSERT(ID < ImageFile->Header.NumImages);
  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  if (pie_GetAdditiveSprites())
  {
    pie_SetBilinear(true);
    pie_SetBlendMode(BlendMode::Alpha);
    pie_SetColour(addSpriteLevel);
    pie_SetColourKeyedBlack(true);
  }
  else
  {
    pie_SetBilinear(false);
    pie_SetBlendMode(BlendMode::Opaque);
    pie_SetColour(COLOURINTENSITY);
    pie_SetColourKeyedBlack(true);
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

void pie_ImageFileIDTile(IMAGEFILE* ImageFile, uint16_t ID, int x, int y, int x0, int y0, int Width, int Height)
{
  int32_t hRep, hRemainder;
  PIEIMAGE pieImage;
  PIERECT dest;
  ASSERT(ID < ImageFile->Header.NumImages);

  ASSERT(x0 == 0);
  ASSERT(y0 == 0);

  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  pie_SetBilinear(false);
  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(true);

  pieImage.texPage = ImageFile->TPageIDs[Image->TPageID];
  pieImage.tu = Image->Tu;
  pieImage.tv = Image->Tv;
  pieImage.tw = Image->Width;
  pieImage.th = Image->Height;

  dest.x = x + Image->XOffset;
  dest.y = y + Image->YOffset;
  dest.w = Image->Width;
  dest.h = Image->Height;

  int32_t vRep = Height / Image->Height;
  int32_t vRemainder = Height - (vRep * Image->Height);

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

void pie_UploadDisplayBuffer(const char* DisplayBuffer)
{
  //only call inside D3D render
  pie_GlobalRenderEnd();
  screen_Upload((uint16_t*)DisplayBuffer);
  screen_SetBackDrop((uint16_t*)DisplayBuffer, pie_GetVideoBufferWidth(), pie_GetVideoBufferHeight());
  pie_GlobalRenderBegin();
}

void pie_DownLoadRadar(const DWORD* buffer, uint32_t texPageID)
{
  // Upload the 128x128 radar buffer into the DX12 radar texture (page 31).
  DX12DrawLayer::UpdateRadarTexture(static_cast<int>(texPageID),
                                    reinterpret_cast<const uint8_t*>(buffer), 128, 128);
}

void pie_RenderRadar(IMAGEDEF* Image, const DWORD* Bmp, uint32_t Modulus, int x, int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  pie_SetBilinear(true);
  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(true);
  //special case function because texture is held outside of texture list
  pieImage.texPage = RADAR_TEXPAGE_D3D;
  pieImage.tu = 0;
  pieImage.tv = 0;
  // Radar data is 128x128 pixels within the larger texture
  pieImage.tw = 128;
  pieImage.th = 128;
  dest.x = x;
  dest.y = y;
  dest.w = 128;
  dest.h = 128;
  pie_DrawImage(&pieImage, &dest, &rendStyle);
}
