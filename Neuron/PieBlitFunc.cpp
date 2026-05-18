#include "pch.h"
#include "Screen.h"
#include "dx6TexMan.h"
#include "DDSTextureLoader.h"
#include "DX12DrawLayer.h"
#include "Frame.h"
#include "Renderer.h"
#include "DX9Backend.h"
#include "pieBlitFunc.h"
#include "pieMode.h"
#include "pieState.h"
#include "pieclip.h"
#include "piedef.h"
#include "piefunc.h"
#include "rendmode.h"

uint16_t backDropBmp[BACKDROP_WIDTH * BACKDROP_HEIGHT * 2];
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
POINT rectVerts[4];

void pie_Line(int x0, int y0, int x1, int y1, uint32 colour)
{
  PIELIGHT light;

  pie_SetBlendMode(BlendMode::Opaque);
  pie_SetColour(colour);
  pie_SetTexturePage(-1);

  light.argb = colour;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawLine(x0, y0, x1, y1, light.argb, true);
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

  light.argb = colour;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawLine(x0, y0, x1, y0, light.argb, false);
  pie_DrawLine(x1, y0, x1, y1, light.argb, false);
  pie_DrawLine(x1, y1, x0, y1, light.argb, false);
  pie_DrawLine(x0, y1, x0, y0, light.argb, false);
}

void pie_BoxFillIndex(int x0, int y0, int x1, int y1, uint32 colour)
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

  light.argb = colour;
  light.byte.a = MAX_UB_LIGHT;
  pie_DrawRect(x0, y0, x1, y1, light.argb, false);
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
  pie_DrawRect(x0, y0, x1, y1, light.argb, false);
}

void pie_TransBoxFill(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
  uint32_t rgb = (pie_FILLRED << 16) | (pie_FILLGREEN << 8) | pie_FILLBLUE;//blue
  uint32_t transparency = pie_FILLTRANS;
  pie_UniTransBoxFill(x0, y0, x1, y1, rgb, transparency);
}

void pie_UniTransBoxFill(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t rgb, uint32_t transparency)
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
  uint32_t light = (rgb & 0x00ffffff) + (transparency << 24);
  pie_DrawRect(x0, y0, x1, y1, light, false);
}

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
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    // Upload the 128x128 radar buffer into the DX12 radar texture (page 31).
    DX12DrawLayer::UpdateRadarTexture(static_cast<int>(texPageID),
                                      reinterpret_cast<const uint8_t*>(buffer), 128, 128);
    return;
  }
  dtm_LoadRadarSurface(reinterpret_cast<const BYTE*>(buffer));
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

void pie_ResetBackDrop(void) { screen_SetBackDrop(backDropBmp, BACKDROP_WIDTH, BACKDROP_HEIGHT); }

void pie_LoadBackDrop(SCREENTYPE screenType, bool b3DFX)
{
  (void)b3DFX;

  srand(static_cast<unsigned>(time(nullptr)));
  uint32_t chooser1 = rand() % 7;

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
  uint32_t dataSize = 0;
  if (!loadFile2(backd, &pData, &dataSize, true))
  {
    DebugTrace("pie_LoadBackDrop: failed to load '{}'", backd);
    return;
  }

  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    const int textureIndex = DX12DrawLayer::LoadTextureFromMemory(pData, dataSize);
    free(pData);
    if (textureIndex < 0)
    {
      DebugTrace("pie_LoadBackDrop: DX12 DDS load failed for '{}'", backd);
      return;
    }
    screen_SetBackDropTextureDX12(textureIndex);
    return;
  }

  DX9Backend* backend = Renderer::GetDX9Backend();
  if (!backend)
  {
    free(pData);
    return;
  }

  IDirect3DTexture9* pTex = nullptr;
  HRESULT hr = DirectX::CreateDDSTextureFromMemory(backend->GetDevice(), pData, dataSize, &pTex);
  free(pData);

  if (FAILED(hr) || pTex == nullptr)
  {
    DebugTrace("pie_LoadBackDrop: CreateDDSTextureFromMemory failed for '{}' (0x{:x})", backd, hr);
    return;
  }

  screen_SetBackDropTexture(pTex);
  pTex->Release();  // screen_SetBackDropTexture holds its own ref
}

void pie_D3DSetupRenderForFlip(int32_t surfaceOffsetX, int32_t surfaceOffsetY, uint16_t* pSrcData, int32_t srcWidth, int32_t srcHeight,
                               int32_t srcStride)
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
