#pragma once

// data required to load a new cursor description
struct CURSOR_LOAD
{
  SDWORD cursorWidth, cursorHeight;	// cursor size
  SDWORD numFrames;					// number of frames (1 for no animation)
  SDWORD frameTime;					// time to display one frame for (in ms)
  SDWORD imgWidth, imgHeight;			// image data size
  UBYTE* pImageData;				// image data
  PALETTEENTRY* psPalette;					// palette data
};

// Initialize the cursor system, specifying the maximum size of cursor bitmap
extern BOOL cursorInitialize(SDWORD width, SDWORD height);

// Shutdown the cursor system
extern void cursorShutDown(void);

// Load the cursor image data
extern BOOL cursorLoad(CURSOR_LOAD* psLoadData);

// Start displaying the cursor
extern BOOL cursorDisplay(void);

// Stop displaying the cursor
extern BOOL cursorHide(void);

