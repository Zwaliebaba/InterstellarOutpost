#pragma once

#include "ivisdef.h"

struct CLUTLIST
{
  uint16_t NumCluts;
  uint16_t* ClutIDs;
};

using CLUTCALLBACK = void(*)(uint16_t* clut);

uint16_t iV_GetImageWidth(const IMAGEFILE* ImageFile, uint16_t ID);
uint16_t iV_GetImageHeight(const IMAGEFILE* ImageFile, uint16_t ID);
uint16_t iV_GetImageWidthNoCC(const IMAGEFILE* ImageFile, uint16_t ID);
uint16_t iV_GetImageHeightNoCC(const IMAGEFILE* ImageFile, uint16_t ID);

int16_t iV_GetImageYOffset(const IMAGEFILE* ImageFile, uint16_t ID);

IMAGEFILE* iV_LoadImageFile(uint8_t* FileData, uint32_t FileSize);
void iV_FreeImageFile(const IMAGEFILE* ImageFile);

// Load a clut file into VRAM.
