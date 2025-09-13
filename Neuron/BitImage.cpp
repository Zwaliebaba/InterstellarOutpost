#include "pch.h"
#include "BitImage.h"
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

SWORD iV_GetImageXOffset(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].XOffset;
}

SWORD iV_GetImageYOffset(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].YOffset;
}

UWORD iV_GetImageCenterX(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].XOffset + ImageFile->ImageDefs[ID].Width / 2;
}

UWORD iV_GetImageCenterY(const IMAGEFILE* ImageFile, UWORD ID)
{
  ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].YOffset + ImageFile->ImageDefs[ID].Height / 2;
}

IMAGEFILE* iV_LoadImageFile(UBYTE* FileData, UDWORD FileSize)
{
  int i;

  UBYTE* Ptr = FileData;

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
      DBERROR(("Illegal image size"));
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
  DebugTrace ("ltf: %s\n",FileName);

  if (!resPresent("IMGPAGE", FileName))
  {
    if (!iV_PCXLoad(FileName, pSprite, nullptr))
    {
      Fatal ("Unable to load texture file : {}",FileName);
    }
  }
  else
    *pSprite = *static_cast<iSprite*>(resGetData("IMGPAGE", FileName));

  /* Back to beginning */
  SDWORD i = 0;
  /* Have we already loaded this one then? */
  while (i < _TEX_INDEX)
  {
    if (_stricmp(FileName, _TEX_PAGE[i].name) == 0)
    {
      /* Send back 3dfx texpage number if we're on 3dfx - they're NOT the same */
      if (rendSurface.usr == REND_GLIDE_3DFX)
      {
        *texPageID = (_TEX_PAGE[i].textPage3dfx);
        return TRUE;
      }
      /* Otherwise send back the software one */
      *texPageID = i;
      return TRUE;
    }
    i++;
  }
  *texPageID = pie_AddBMPtoTexPages(pSprite, FileName, 1, TRUE, TRUE);
  return TRUE;
}
