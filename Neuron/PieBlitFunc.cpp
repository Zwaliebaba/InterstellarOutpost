#include "pch.h"
#include "Screen.h"
#include "dx6TexMan.h"
#include "DDSTextureLoader.h"
#include "Frame.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "pieBlitFunc.h"
#include "pieMode.h"
#include "piePalette.h"
#include "pieState.h"
#include "pieclip.h"
#include "piedef.h"
#include "piefunc.h"
#include "rendmode.h"

UWORD backDropBmp[BACKDROP_WIDTH * BACKDROP_HEIGHT * 2];
SDWORD gSurfaceOffsetX;
SDWORD gSurfaceOffsetY;
UWORD* pgSrcData = nullptr;
SDWORD gSrcWidth;
SDWORD gSrcHeight;
SDWORD gSrcStride;

#define COLOURINTENSITY 0xffffffff

/*
 *	Local Variables
 */

PIESTYLE rendStyle;
POINT rectVerts[4];

void pie_Line(int x0, int y0, int x1, int y1, uint32 colour)
{
  PIELIGHT light;

  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetColour(colour);
  pie_SetTexturePage(-1);

  /* Get our colour values from the ivis palette */
  iColour* psPalette = pie_GetGamePal();
  light.byte.r = psPalette[colour].r;
  light.byte.g = psPalette[colour].g;
  light.byte.b = psPalette[colour].b;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawLine(x0, y0, x1, y1, light.argb, TRUE);
}

void pie_Box(int x0, int y0, int x1, int y1, uint32 colour)
{
  PIELIGHT light;

  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetColour(colour);
  pie_SetTexturePage(-1);

  if (x0 > rendSurface.clip.right || x1 < rendSurface.clip.left || y0 > rendSurface.clip.bottom || y1 < rendSurface.clip.top)
    return;

  x0 = std::max(x0, rendSurface.clip.left);
  x1 = std::min(x1, rendSurface.clip.right);
  y0 = std::max(y0, rendSurface.clip.top);
  y1 = std::min(y1, rendSurface.clip.bottom);

  iColour* psPalette = pie_GetGamePal();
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

void pie_BoxFillIndex(int x0, int y0, int x1, int y1, uint8_t colour)
{
  PIELIGHT light;

  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetTexturePage(-1);

  if (x0 > rendSurface.clip.right || x1 < rendSurface.clip.left || y0 > rendSurface.clip.bottom || y1 < rendSurface.clip.top)
    return;

  x0 = std::max(x0, rendSurface.clip.left);
  x1 = std::min(x1, rendSurface.clip.right);
  y0 = std::max(y0, rendSurface.clip.top);
  y1 = std::min(y1, rendSurface.clip.bottom);

  /* Get our colour values from the ivis palette */
  iColour* psPalette = pie_GetGamePal();
  light.byte.r = psPalette[colour].r;
  light.byte.g = psPalette[colour].g;
  light.byte.b = psPalette[colour].b;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawRect(x0, y0, x1, y1, light.argb, FALSE);
}

void pie_BoxFill(int x0, int y0, int x1, int y1, uint32 colour)
{
  PIELIGHT light;

  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetTexturePage(-1);

  if (x0 > rendSurface.clip.right || x1 < rendSurface.clip.left || y0 > rendSurface.clip.bottom || y1 < rendSurface.clip.top)
    return;

  x0 = std::max(x0, rendSurface.clip.left);
  x1 = std::min(x1, rendSurface.clip.right);
  y0 = std::max(y0, rendSurface.clip.top);
  y1 = std::min(y1, rendSurface.clip.bottom);

  /* Get our colour values from the ivis palette */
  light.argb = colour;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawRect(x0, y0, x1, y1, light.argb, FALSE);
}

void pie_TransBoxFill(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1)
{
  UDWORD rgb = (pie_FILLRED << 16) | (pie_FILLGREEN << 8) | pie_FILLBLUE;//blue
  UDWORD transparency = pie_FILLTRANS;
  pie_UniTransBoxFill(x0, y0, x1, y1, rgb, transparency);
}

void pie_UniTransBoxFill(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, UDWORD rgb, UDWORD transparency)
{
  if (x0 > rendSurface.clip.right || x1 < rendSurface.clip.left || y0 > rendSurface.clip.bottom || y1 < rendSurface.clip.top)
    return;

  x0 = std::max(x0, rendSurface.clip.left);
  x1 = std::min(x1, rendSurface.clip.right);
  y0 = std::max(y0, rendSurface.clip.top);
  y1 = std::min(y1, rendSurface.clip.bottom);

  if (transparency == 0)
    transparency = 127;
  pie_SetTexturePage(-1);
  pie_SetBlendMode(BlendMode::Alpha);
  UDWORD light = (rgb & 0x00ffffff) + (transparency << 24);
  pie_DrawRect(x0, y0, x1, y1, light, FALSE);
}

void pie_DrawImageFileID(IMAGEFILE* ImageFile, UWORD ID, int x, int y)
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

BOOL bAddSprites = FALSE;
UDWORD addSpriteLevel;

BOOL pie_GetAdditiveSprites(void) { return (bAddSprites); }

void pie_ImageFileID(const IMAGEFILE* ImageFile, UWORD ID, int x, int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  ASSERT(ID < ImageFile->Header.NumImages);
  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  if (pie_GetAdditiveSprites())
  {
    pie_SetBilinear(TRUE);
    pie_SetBlendMode(BlendMode::Alpha);
    pie_SetColour(addSpriteLevel);
    pie_SetColourKeyedBlack(TRUE);
  }
  else
  {
    pie_SetBilinear(FALSE);
    pie_SetBlendMode(BlendMode::Opaque);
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

void pie_ImageFileIDTile(IMAGEFILE* ImageFile, UWORD ID, int x, int y, int x0, int y0, int Width, int Height)
{
  SDWORD hRep, hRemainder;
  PIEIMAGE pieImage;
  PIERECT dest;
  ASSERT(ID < ImageFile->Header.NumImages);

  ASSERT(x0 == 0);
  ASSERT(y0 == 0);

  IMAGEDEF* Image = &ImageFile->ImageDefs[ID];

  pie_SetBilinear(FALSE);
  pie_SetBlendMode(BlendMode::Opaque);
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

  SDWORD vRep = Height / Image->Height;
  SDWORD vRemainder = Height - (vRep * Image->Height);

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

void pie_ImageDef(IMAGEDEF* Image, iBitmap* Bmp, UDWORD Modulus, int x, int y, BOOL bBilinear)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  pie_SetBilinear(bBilinear);	//changed by alex 19 oct 98
  pie_SetBlendMode(BlendMode::Opaque);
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

  pie_SetBilinear(FALSE);
}

void pie_UploadDisplayBuffer(const char* DisplayBuffer)
{
  //only call inside D3D render
  pie_GlobalRenderEnd();
  screen_Upload((UWORD*)DisplayBuffer);
  screen_SetBackDrop((UWORD*)DisplayBuffer, pie_GetVideoBufferWidth(), pie_GetVideoBufferHeight());
  pie_GlobalRenderBegin();
}

void pie_DownLoadRadar(const DWORD* buffer, UDWORD texPageID) { dtm_LoadRadarSurface(reinterpret_cast<const BYTE*>(buffer)); }

void pie_RenderRadar(IMAGEDEF* Image, const DWORD* Bmp, UDWORD Modulus, int x, int y)
{
  PIEIMAGE pieImage;
  PIERECT dest;

  pie_SetBilinear(TRUE);
  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetColour(COLOURINTENSITY);
  pie_SetColourKeyedBlack(TRUE);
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

/*	Converts an 8 bit raw (palettised) source image to
	a 16 bit argb destination image 
	DX9 Note: We now use 32-bit ARGB, but keep 16-bit output for compatibility
*/
void bufferTo16Bit(const uint8_t* origBuffer, UWORD* newBuffer, BOOL b3DFX)
{
  /* DX9 uses 32-bit color, but for backward compatibility we output 16-bit 565 RGB */
  BYTE rp = 11, rc = 5, gp = 5, gc = 6, bp = 0, bc = 5;
  
  /* 565 RGB format for all cases in DX9 */
  (void)b3DFX; /* Unused in DX9 */

  /*
    640*480, 8 bit colour source image 
    640*480, 16 bit colour destination image
  */
  UDWORD size = BACKDROP_WIDTH * BACKDROP_HEIGHT;
  for (UDWORD i = 0; i < size; i++)
  {
    iColour* psPalette = pie_GetGamePal();
    /* Get the next colour */
    uint8_t paletteIndex = *origBuffer++;
    /* Flush out destination word (and alpha bits) */
    UWORD newColour = 0;
    /* Get red bits - 5 */
    UWORD gun = static_cast<UWORD>(psPalette[paletteIndex].r >> (8 - rc));
    gun = gun << rp;
    newColour += gun;
    /* Get green bits - 6 */
    gun = static_cast<UWORD>(psPalette[paletteIndex].g >> (8 - gc));
    gun = gun << gp;
    newColour += gun;
    /* Get blue bits - 5 */
    gun = static_cast<UWORD>(psPalette[paletteIndex].b >> (8 - bc));
    gun = gun << bp;
    newColour += gun;
    /* Copy over */
    *newBuffer++ = newColour;
  }
}

void pie_ResetBackDrop(void) { screen_SetBackDrop(backDropBmp, BACKDROP_WIDTH, BACKDROP_HEIGHT); }

void pie_LoadBackDrop(SCREENTYPE screenType, BOOL b3DFX)
{
  (void)b3DFX;

  srand(static_cast<unsigned>(time(nullptr)));
  UDWORD chooser1 = rand() % 7;

  char backd[128];
  switch (screenType)
  {
    case SCREEN_RANDOMBDROP:
      sprintf(backd, "texpages\\bdrops\\0%u-bdrop.dds", (unsigned)(chooser1));
      break;
    case SCREEN_COVERMOUNT:
      sprintf(backd, "texpages\\bdrops\\demo-bdrop.dds");
      break;
    case SCREEN_MISSIONEND:
      sprintf(backd, "texpages\\bdrops\\missionend.dds");
      break;
    case SCREEN_SLIDE1:
      sprintf(backd, "texpages\\slides\\slide1.dds");
      break;
    case SCREEN_SLIDE2:
      sprintf(backd, "texpages\\slides\\slide2.dds");
      break;
    case SCREEN_SLIDE3:
      sprintf(backd, "texpages\\slides\\slide3.dds");
      break;
    case SCREEN_SLIDE4:
      sprintf(backd, "texpages\\slides\\slide4.dds");
      break;
    case SCREEN_SLIDE5:
      sprintf(backd, "texpages\\slides\\slide4.dds");  // no slide5 asset, reuse slide4
      break;
    case SCREEN_CREDITS:
    default:
      sprintf(backd, "texpages\\bdrops\\credits.dds");
      break;
  }

  uint8_t* pData = nullptr;
  UDWORD dataSize = 0;
  if (!loadFile2(backd, &pData, &dataSize, TRUE))
  {
    DebugTrace("pie_LoadBackDrop: failed to load '{}'", backd);
    return;
  }

  DX9Backend* backend = Renderer::GetDX9Backend();
  if (!backend)
  {
    FREE(pData);
    return;
  }

  IDirect3DTexture9* pTex = nullptr;
  HRESULT hr = DirectX::CreateDDSTextureFromMemory(backend->GetDevice(), pData, dataSize, &pTex);
  FREE(pData);

  if (FAILED(hr) || pTex == nullptr)
  {
    DebugTrace("pie_LoadBackDrop: CreateDDSTextureFromMemory failed for '{}' (0x{:x})", backd, hr);
    return;
  }

  screen_SetBackDropTexture(pTex);
  pTex->Release();  // screen_SetBackDropTexture holds its own ref
}

void pie_D3DSetupRenderForFlip(SDWORD surfaceOffsetX, SDWORD surfaceOffsetY, UWORD* pSrcData, SDWORD srcWidth, SDWORD srcHeight,
                               SDWORD srcStride)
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
  /* DX9: Rendering to surface is handled differently - through textures */
  /* This function is kept for compatibility but does nothing in DX9 */
  if (pgSrcData != nullptr)
  {
    /* TODO: Implement texture-based rendering if needed */
    pgSrcData = nullptr;
  }
}
