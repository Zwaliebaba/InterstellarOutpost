#pragma once

#include "ivisdef.h"

struct CLUTLIST
{
  UWORD NumCluts;
  UWORD* ClutIDs;
};

using CLUTCALLBACK = void(*)(UWORD* clut);

UWORD iV_GetImageWidth(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageHeight(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, UWORD ID);
UWORD iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, UWORD ID);

SWORD iV_GetImageYOffset(const IMAGEFILE* ImageFile, UWORD ID);

IMAGEFILE* iV_LoadImageFile(uint8_t* FileData, UDWORD FileSize);
void iV_FreeImageFile(const IMAGEFILE* ImageFile);

// Load a clut file into VRAM.
