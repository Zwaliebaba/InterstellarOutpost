#pragma once

#include "ivisdef.h"

#define DISP_WIDTH		(pie_GetVideoBufferWidth())
#define DISP_HEIGHT		(pie_GetVideoBufferHeight())

#define DISP_HARDBITDEPTH	(32)
#define DISP_BITDEPTH	(8)

#define	BOUNDARY_X			(16)
#define BOUNDARY_Y			(16)

typedef struct SCREEN_DISP_DATA
{
  iIMDShape* imd;
  UDWORD frameNumber;		// last frame it was drawn
  UDWORD screenX, screenY;
  UDWORD screenR;
} SCREEN_DISP_DATA;
