#include "pch.h"
#include "rendfunc.h"
#include "rendmode.h"

static uint16_t MouseImageID;

void iV_SetMousePointer(IMAGEFILE* ImageFile, uint16_t ImageID)
{
  ASSERT_TEXT(ImageID < ImageFile->Header.NumImages,"iV_SetMousePointer : Invalid image id");

  MouseImageID = ImageID;
}

