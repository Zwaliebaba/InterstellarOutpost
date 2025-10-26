#include "pch.h"
#include "rendfunc.h"
#include "rendmode.h"

static UWORD MouseImageID;

void iV_SetMousePointer(IMAGEFILE* ImageFile, UWORD ImageID)
{
  ASSERT_TEXT(ImageID < ImageFile->Header.NumImages,"iV_SetMousePointer : Invalid image id");

  MouseImageID = ImageID;
}

