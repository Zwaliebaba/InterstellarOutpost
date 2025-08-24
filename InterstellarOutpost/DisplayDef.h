#pragma once

#include "ivisdef.h"
#include "pieclip.h"

inline UDWORD DISP_WIDTH() { return pie_GetVideoBufferWidth(); }
#define DISP_HEIGHT		(pie_GetVideoBufferHeight())
#define DISP_HARDBITDEPTH	(32)
#define DISP_BITDEPTH	(8)
#define	BOUNDARY_X			(16)
#define BOUNDARY_Y			(16)

using SCREEN_DISP_DATA = struct _screen_disp_data
{
  //UDWORD		dummy;
  iIMDShape* imd;
  //	BOOL		drawnThisFrame;		// for sorting - have we drawn the imd already?
  UDWORD frameNumber;		// last frame it was drawn
  //	UDWORD		animFrame;			// anim Frame
  //	SDWORD		bucketDepth;
  //	BOOL		onScreen;
  //	UDWORD		numTiles;
  UDWORD screenX, screenY;
  UDWORD screenR;
};
