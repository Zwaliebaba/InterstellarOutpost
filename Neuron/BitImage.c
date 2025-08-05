#include "pch.h"
#include "ivispatch.h"
#include "pcx.h"
#include "rendmode.h"
#include "tex.h"

#ifdef _WIN32

#ifdef INC_GLIDE
	#include "tex.h"
	#include "3dfxText.h"
	#include "3dfxfunc.h"
#endif

#else

#include "vpsx.h"
#include "psxvram.h"

#endif

#include "BitImage.h"
#include "FrameResource.h"


#ifdef _WIN32
static BOOL LoadTextureFile(char* FileName, iSprite* TPage, int* TPageID);

#else

static BOOL LoadTextureFile(char *FileName,UWORD *TPageID);
static UWORD LoadClutFile(UBYTE *FileName,UWORD *ClutIDs);

#endif

UWORD iV_GetImageWidth(IMAGEFILE* ImageFile, UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
#ifdef _WIN32
  return ImageFile->ImageDefs[ID].Width;
#else
	return PSXToWidth(ImageFile->ImageDefs[ID].Width);	// /2;
#endif
}

UWORD iV_GetImageHeight(IMAGEFILE* ImageFile, UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
#ifdef _WIN32
  return ImageFile->ImageDefs[ID].Height;
#else
	return PSXToHeight(ImageFile->ImageDefs[ID].Height);	// /2;
#endif
}

// Get image width with no coordinate conversion.
//
UWORD iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, const UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Width;
}

// Get image height with no coordinate conversion.
//
UWORD iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, const UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
  return ImageFile->ImageDefs[ID].Height;
}

SWORD iV_GetImageXOffset(IMAGEFILE* ImageFile, UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
#ifdef _WIN32
  return ImageFile->ImageDefs[ID].XOffset;
#else
	return PSXToX(ImageFile->ImageDefs[ID].XOffset);	// /2;
#endif
}

SWORD iV_GetImageYOffset(IMAGEFILE* ImageFile, UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
#ifdef _WIN32
  return ImageFile->ImageDefs[ID].YOffset;
#else
	return PSXToY(ImageFile->ImageDefs[ID].YOffset);	// /2;
#endif
}

UWORD iV_GetImageCenterX(IMAGEFILE* ImageFile, UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
#ifdef _WIN32
  return ImageFile->ImageDefs[ID].XOffset + ImageFile->ImageDefs[ID].Width / 2;
#else
	return PSXToX(ImageFile->ImageDefs[ID].XOffset + ImageFile->ImageDefs[ID].Width/2);	// /2;
#endif
}

UWORD iV_GetImageCenterY(IMAGEFILE* ImageFile, UWORD ID)
{
  assert(ID < ImageFile->Header.NumImages);
#ifdef _WIN32
  return ImageFile->ImageDefs[ID].YOffset + ImageFile->ImageDefs[ID].Height / 2;
#else
	return PSXToY(ImageFile->ImageDefs[ID].YOffset + ImageFile->ImageDefs[ID].Height/2);	// /2;
#endif
}

IMAGEFILE* iV_LoadImageFile(UBYTE* FileData, UDWORD FileSize)
{
  int i;

  UBYTE* Ptr = FileData;

  IMAGEHEADER* Header = (IMAGEHEADER*)Ptr;
  Ptr += sizeof(IMAGEHEADER);

  IMAGEFILE* ImageFile = MALLOC(sizeof(IMAGEFILE));
  if (ImageFile == NULL)
  {
    Fatal("Out of memory");
    return NULL;
  }

  ImageFile->TexturePages = MALLOC(sizeof(iSprite) * Header->NumTPages);
  if (ImageFile->TexturePages == NULL)
  {
    Fatal("Out of memory");
    return NULL;
  }

  ImageFile->ImageDefs = MALLOC(sizeof(IMAGEDEF) * Header->NumImages);
  if (ImageFile->ImageDefs == NULL)
  {
    Fatal("Out of memory");
    return NULL;
  }

  ImageFile->Header = *Header;

  // Load the texture pages.
  for (i = 0; i < Header->NumTPages; i++)
    LoadTextureFile(Header->TPageFiles[i], &ImageFile->TexturePages[i], (int*)&ImageFile->TPageIDs[i]);

  IMAGEDEF* ImageDef = (IMAGEDEF*)Ptr;
  for (i = 0; i < Header->NumImages; i++)
  {
    ImageFile->ImageDefs[i] = *ImageDef;
    if ((ImageDef->Width <= 0) || (ImageDef->Height <= 0))
    {
      Fatal("Illegal image size");
      return NULL;
    }
    ImageDef++;
  }

  return ImageFile;
}

void iV_FreeImageFile(IMAGEFILE* ImageFile)
{
  FREE(ImageFile->TexturePages);
  FREE(ImageFile->ImageDefs);
  FREE(ImageFile);
}

static BOOL LoadTextureFile(char* FileName, iSprite* pSprite, int* texPageID)
{
  //	iPalette pal;

  DebugTrace("ltf) %s\n", FileName);

  if (!resPresent("IMGPAGE", FileName))
  {
    if (!iV_PCXLoad(FileName, pSprite,NULL))
    {
      Fatal("Unable to load texture file : %s", FileName);
      return FALSE;
    }
  }
  else
    *pSprite = *(iSprite*)resGetData("IMGPAGE", FileName);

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
#ifdef PIETOOL
	*texPageID=NULL;
#else
  *texPageID = pie_AddBMPtoTexPages(pSprite, FileName, 1, TRUE, TRUE);
#endif
  return TRUE;
}
