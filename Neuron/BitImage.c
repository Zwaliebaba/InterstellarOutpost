#include "pch.h"
#include "BitImage.h"
#include "FrameResource.h"
#include "ivispatch.h"
#include "pcx.h"
#include "rendmode.h"
#include "tex.h"

static BOOL LoadTextureFile(const char* _fileName, iSprite* _pSprite, int* _texPageId);

UWORD iV_GetImageWidth(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

UWORD iV_GetImageHeight(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

// Get image width with no coordinate conversion.
//
UWORD iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

// Get image height with no coordinate conversion.
//
UWORD iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

SWORD iV_GetImageXOffset(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].XOffset;
}

SWORD iV_GetImageYOffset(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].YOffset;
}

UWORD iV_GetImageCenterX(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].XOffset + ImageFile->ImageDefs[ID].Width / 2;
}

UWORD iV_GetImageCenterY(const IMAGEFILE* ImageFile, const UWORD ID)
{
  DEBUG_ASSERT(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].YOffset + ImageFile->ImageDefs[ID].Height / 2;
}

IMAGEFILE* iV_LoadImageFile(UBYTE* FileData, UDWORD FileSize)
{
  int i;

  UBYTE* Ptr = FileData;

  IMAGEHEADER* Header = (IMAGEHEADER*)Ptr;
  Ptr += sizeof(IMAGEHEADER);

  IMAGEFILE* ImageFile = malloc(sizeof(IMAGEFILE));
  if (ImageFile == NULL)
    Fatal("Out of memory");

  ImageFile->TexturePages = malloc(sizeof(iSprite) * Header->NumTPages);
  if (ImageFile->TexturePages == NULL)
    Fatal("Out of memory");

  ImageFile->ImageDefs = malloc(sizeof(IMAGEDEF) * Header->NumImages);
  if (ImageFile->ImageDefs == NULL)
    Fatal("Out of memory");

  ImageFile->Header = *Header;

  // Load the texture pages.
  for (i = 0; i < Header->NumTPages; i++)
    LoadTextureFile(Header->TPageFiles[i], &ImageFile->TexturePages[i], (int*)&ImageFile->TPageIDs[i]);

  IMAGEDEF* ImageDef = (IMAGEDEF*)Ptr;
  for (i = 0; i < Header->NumImages; i++)
  {
    ImageFile->ImageDefs[i] = *ImageDef;
    if ((ImageDef->Width <= 0) || (ImageDef->Height <= 0))
      Fatal("Illegal image size");
    ImageDef++;
  }

  return ImageFile;
}

void iV_FreeImageFile(IMAGEFILE* ImageFile)
{
  free(ImageFile->TexturePages);
  free(ImageFile->ImageDefs);
  free(ImageFile);
}

static BOOL LoadTextureFile(const char* _fileName, iSprite* _pSprite, int* _texPageId)
{
  DebugTrace("ltf) %s\n", _fileName);

  if (!resPresent("IMGPAGE", _fileName))
  {
    if (!iV_PCXLoad(_fileName, _pSprite,NULL))
      Fatal("Unable to load texture file : %s", _fileName);
  }
  else
    *_pSprite = *(iSprite*)resGetData("IMGPAGE", _fileName);

  /* Back to beginning */
  SDWORD i = 0;
  /* Have we already loaded this one then? */
  while (i < _TEX_INDEX)
  {
    if (_stricmp(_fileName, _TEX_PAGE[i].name) == 0)
    {
      /* Send back 3dfx texpage number if we're on 3dfx - they're NOT the same */
      if (rendSurface.usr == REND_GLIDE_3DFX)
      {
        *_texPageId = (_TEX_PAGE[i].textPage3dfx);
        return TRUE;
      }
      /* Otherwise send back the software one */
      *_texPageId = i;
      return TRUE;
    }
    i++;
  }
  *_texPageId = pie_AddBMPtoTexPages(_pSprite, _fileName, 1, TRUE, TRUE);
  return TRUE;
}
