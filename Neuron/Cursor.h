#pragma once

// data required to load a new cursor description
struct CURSOR_LOAD
{
  SDWORD cursorWidth, cursorHeight;	// cursor size
  SDWORD numFrames;					// number of frames (1 for no animation)
  SDWORD frameTime;					// time to display one frame for (in ms)
  SDWORD imgWidth, imgHeight;			// image data size
  uint8_t* pImageData;				// image data
  PALETTEENTRY* psPalette;					// palette data
};

