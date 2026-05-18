#pragma once

#include "ivisdef.h"
#include "pieclip.h"

inline uint32_t DISP_WIDTH() { return pie_GetVideoBufferWidth(); }
#define DISP_HEIGHT		(pie_GetVideoBufferHeight())
#define DISP_HARDBITDEPTH	(32)
#define DISP_BITDEPTH	(8)
#define	BOUNDARY_X			(16)
#define BOUNDARY_Y			(16)

struct SCREEN_DISP_DATA
{
  iIMDShape* imd;
  uint32_t frameNumber;		// last frame it was drawn
  uint32_t screenX, screenY;
  uint32_t screenR;
};
