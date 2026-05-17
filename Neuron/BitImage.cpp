#include "pch.h"
#include "BitImage.h"
#include "ImgPageDef.h"
#include "ivispatch.h"
#include "rendmode.h"
#include "tex.h"
#include "DX12DrawLayer.h"

static bool LoadTextureFile(char* FileName, iSprite* TPage, int* TPageID);

uint16_t iV_GetImageWidth(const IMAGEFILE* ImageFile, uint16_t ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

uint16_t iV_GetImageHeight(const IMAGEFILE* ImageFile, uint16_t ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

// Get image width with no coordinate conversion.
//
uint16_t iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, uint16_t ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

// Get image height with no coordinate conversion.
//
uint16_t iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, uint16_t ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

int16_t iV_GetImageYOffset(const IMAGEFILE* ImageFile, uint16_t ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].YOffset;
}

IMAGEFILE* iV_LoadImageFile(uint8_t* FileData, uint32_t FileSize)
{
  int i;

  uint8_t* Ptr = FileData;

  auto Header = (IMAGEHEADER*)Ptr;
  Ptr += sizeof(IMAGEHEADER);

  auto ImageFile = static_cast<IMAGEFILE*>(malloc(sizeof(IMAGEFILE)));
  ImageFile->TexturePages = static_cast<iSprite*>(malloc(sizeof(iSprite)*Header->NumTPages));
  ImageFile->ImageDefs = static_cast<IMAGEDEF*>(malloc(sizeof(IMAGEDEF)*Header->NumImages));
  ImageFile->Header = *Header;

  // Load the texture pages.
  for (i = 0; i < Header->NumTPages; i++)
    LoadTextureFile((char*)Header->TPageFiles[i], &ImageFile->TexturePages[i], (int*)&ImageFile->TPageIDs[i]);

  auto ImageDef = (IMAGEDEF*)Ptr;
  for (i = 0; i < Header->NumImages; i++)
  {
    ImageFile->ImageDefs[i] = *ImageDef;
    if ((ImageDef->Width <= 0) || (ImageDef->Height <= 0))
    {
      Fatal("Illegal image size");
    }
    ImageDef++;
  }

  return ImageFile;
}

void iV_FreeImageFile(const IMAGEFILE* ImageFile)
{
  free(ImageFile->TexturePages);
  free(ImageFile->ImageDefs);
  free((void*)ImageFile);
}

static bool LoadTextureFile(char* FileName, iSprite* pSprite, int* texPageID)
{
  DebugTrace ("ltf: {}\n",FileName);

  /* Check whether this texture page has already been registered. */
  int32_t i = 0;
  while (i < _TEX_INDEX)
  {
    if (_stricmp(FileName, _TEX_PAGE[i].name) == 0)
    {
      /* Already loaded — copy sprite dims from existing page and return. */
      if (pSprite && _TEX_PAGE[i].pNativeTexture != nullptr)
      {
        pSprite->bmp    = nullptr;
        pSprite->width  = _TEX_PAGE[i].width;
        pSprite->height = _TEX_PAGE[i].height;
      }
      DebugTrace("ltf: '{}' already in slot {}\n", FileName, i);
      *texPageID = i;
      return true;
    }
    i++;
  }

  if (!resPresent("IMGPAGE", FileName))
  {
    Fatal("LoadTextureFile: IMGPAGE resource not found for '{}'", FileName);
    return false;
  }

  // Resource is present — register the DDS native texture.
  auto pPage = static_cast<const IMGPAGE_DATA*>(resGetData("IMGPAGE", FileName));
  if (pPage == nullptr)
  {
    Fatal("LoadTextureFile: IMGPAGE resource data is NULL for {}", FileName);
    return false;
  }

  if (pSprite)
  {
    pSprite->bmp    = nullptr;
    pSprite->width  = static_cast<uint16_t>(pPage->width);
    pSprite->height = static_cast<uint16_t>(pPage->height);
  }
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    *texPageID = pie_AddNativeTextureToTexPages(nullptr, pPage->width, pPage->height, FileName, iV_TEX_TYPE_DDS, false);
    if (*texPageID >= 0)
      DX12DrawLayer::SetTexturePage(*texPageID, pPage->dx12TextureIndex);
  }
  else
  {
    *texPageID = pie_AddNativeTextureToTexPages(pPage->pTexture, pPage->width, pPage->height, FileName, iV_TEX_TYPE_DDS,
                                                false);
  }
  DebugTrace("ltf: '{}' loaded as DDS IMGPAGE -> slot {} ({}x{})\n", FileName, *texPageID, pPage->width, pPage->height);

  return true;
}
