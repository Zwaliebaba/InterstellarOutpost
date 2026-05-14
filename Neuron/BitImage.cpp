#include "pch.h"
#include "BitImage.h"
#include "ImgPageDef.h"
#include "ivispatch.h"
#include "pcx.h"
#include "rendmode.h"
#include "tex.h"

static BOOL LoadTextureFile(char* FileName, iSprite* TPage, int* TPageID);

UWORD iV_GetImageWidth(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

UWORD iV_GetImageHeight(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

// Get image width with no coordinate conversion.
//
UWORD iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

// Get image height with no coordinate conversion.
//
UWORD iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

SWORD iV_GetImageYOffset(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].YOffset;
}

IMAGEFILE* iV_LoadImageFile(uint8_t* FileData, UDWORD FileSize)
{
  int i;

  uint8_t* Ptr = FileData;

  auto Header = (IMAGEHEADER*)Ptr;
  Ptr += sizeof(IMAGEHEADER);

  auto ImageFile = static_cast<IMAGEFILE*>(MALLOC(sizeof(IMAGEFILE)));
  ImageFile->TexturePages = static_cast<iSprite*>(MALLOC(sizeof(iSprite)*Header->NumTPages));
  ImageFile->ImageDefs = static_cast<IMAGEDEF*>(MALLOC(sizeof(IMAGEDEF)*Header->NumImages));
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
  FREE(ImageFile->TexturePages);
  FREE(ImageFile->ImageDefs);
  FREE((void*)ImageFile);
}

static BOOL LoadTextureFile(char* FileName, iSprite* pSprite, int* texPageID)
{
  DebugTrace ("ltf: {}\n",FileName);

  /* Check whether this texture page has already been registered. */
  SDWORD i = 0;
  while (i < _TEX_INDEX)
  {
    if (_stricmp(FileName, _TEX_PAGE[i].name) == 0)
    {
      /* Already loaded — copy sprite dims from existing page and return. */
      if (pSprite && _TEX_PAGE[i].tex.bmp != nullptr)
      {
        pSprite->bmp    = _TEX_PAGE[i].tex.bmp;
        pSprite->width  = _TEX_PAGE[i].tex.width;
        pSprite->height = _TEX_PAGE[i].tex.height;
      }
      DebugTrace("ltf: '{}' already in slot {}\n", FileName, i);
      *texPageID = i;
      return TRUE;
    }
    i++;
  }

  if (!resPresent("IMGPAGE", FileName))
  {
    // No resource registered — fall back to raw PCX file load.
    DebugTrace("ltf: '{}' not in resources, loading raw PCX\n", FileName);
    if (!iV_PCXLoad(FileName, pSprite, nullptr))
    {
      Fatal ("Unable to load texture file : {}",FileName);
      return FALSE;
    }
    *texPageID = pie_AddBMPtoTexPages(pSprite, FileName, 1, TRUE, TRUE);
    DebugTrace("ltf: '{}' loaded as PCX fallback -> slot {}\n", FileName, *texPageID);
    return TRUE;
  }

  // Resource is present — check what kind it is.
  auto pPage = static_cast<const IMGPAGE_DATA*>(resGetData("IMGPAGE", FileName));
  if (pPage == nullptr)
  {
    Fatal("LoadTextureFile: IMGPAGE resource data is NULL for {}", FileName);
    return FALSE;
  }

  if (pPage->source == IMGPAGE_SOURCE_DDS)
  {
    // DDS — register native texture directly; pSprite gets zero-filled dims.
    if (pSprite)
    {
      pSprite->bmp    = nullptr;
      pSprite->width  = static_cast<UWORD>(pPage->width);
      pSprite->height = static_cast<UWORD>(pPage->height);
    }
    *texPageID = pie_AddNativeTextureToTexPages(pPage->pTexture,
                                                pPage->width, pPage->height,
                                                FileName, iV_TEX_TYPE_DDS, FALSE);
    DebugTrace("ltf: '{}' loaded as DDS IMGPAGE -> slot {} ({}x{})\n", FileName, *texPageID, pPage->width, pPage->height);
  }
  else
  {
    // PCX — legacy path.
    if (pSprite && pPage->pSprite)
      *pSprite = *pPage->pSprite;
    *texPageID = pie_AddBMPtoTexPages(pSprite, FileName, 1, TRUE, TRUE);
    DebugTrace("ltf: '{}' loaded as PCX IMGPAGE -> slot {}\n", FileName, *texPageID);
  }

  return TRUE;
}
