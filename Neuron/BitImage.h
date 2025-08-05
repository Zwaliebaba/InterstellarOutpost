#ifndef __INCLUDED_BITIMAGE__
#define __INCLUDED_BITIMAGE__

#include "ivisdef.h"

typedef struct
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

// Load a tim format texture page to VRAM.
BOOL iV_LoadTexturePage_PSX(void* Data, RECT* StoredArea, int* TextureMode, CLUTCALLBACK ClutCallback);
BOOL iV_ReLoadTexturePage_PSX(void* Data, RECT* StoredArea, CLUTCALLBACK ClutCallback);

// Load a clut file into VRAM.
BOOL iV_LoadClut_PSX(UBYTE* Data, CLUTLIST** ClutList, BOOL HalfBright);
// Free up a clut list alloceted by iV_LoadClut_PSX.
void iV_FreeClut_PSX(CLUTLIST* ClutList);

#endif
