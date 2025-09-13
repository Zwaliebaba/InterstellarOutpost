#include "pch.h"
#include "rendfunc.h"
#include "rendmode.h"

/* Set default transparency filter to green pass */
UDWORD transFilter = TRANS_GREY;
static int g_mode = REND_UNDEFINED;
static IMAGEFILE* MouseImageFile;
static UWORD MouseImageID;

void iV_SetMousePointer(IMAGEFILE* ImageFile, UWORD ImageID)
{
  ASSERT_TEXT(ImageID < ImageFile->Header.NumImages,"iV_SetMousePointer : Invalid image id");

  MouseImageFile = ImageFile;
  MouseImageID = ImageID;
}

UDWORD iV_GetMouseFrame(void) { return MouseImageID; }
