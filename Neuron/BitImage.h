#ifndef __INCLUDED_BITIMAGE__
#define __INCLUDED_BITIMAGE__

#include "ivisdef.h"

typedef struct CLUTLIST
{
  UWORD NumCluts;
  UWORD* ClutIDs;
} CLUTLIST;

typedef void (*CLUTCALLBACK)(UWORD* clut);

UWORD iV_GetImageWidth(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageHeight(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, UWORD ID);
SWORD iV_GetImageXOffset(const IMAGEFILE* ImageFile, UWORD ID);
SWORD iV_GetImageYOffset(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageCenterX(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageCenterY(const IMAGEFILE* ImageFile, UWORD ID);

IMAGEFILE* iV_LoadImageFile(UBYTE* FileData, UDWORD FileSize);
void iV_FreeImageFile(IMAGEFILE* ImageFile);

#endif
