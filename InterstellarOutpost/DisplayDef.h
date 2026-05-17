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
  //UDWORD		dummy;
  iIMDShape* imd;
  //	BOOL		drawnThisFrame;		// for sorting - have we drawn the imd already?
  uint32_t frameNumber;		// last frame it was drawn
  //	UDWORD		animFrame;			// anim Frame
  //	SDWORD		bucketDepth;
  //	BOOL		onScreen;
  //	UDWORD		numTiles;
  uint32_t screenX, screenY;
  uint32_t screenR;
};
