#pragma once

// data required to load a new cursor description
struct CURSOR_LOAD
{
  int32_t cursorWidth, cursorHeight;	// cursor size
  int32_t numFrames;					// number of frames (1 for no animation)
  int32_t frameTime;					// time to display one frame for (in ms)
  int32_t imgWidth, imgHeight;			// image data size
  uint8_t* pImageData;				// image data
  PALETTEENTRY* psPalette;					// palette data
};

