#pragma once

#include "ivisdef.h"

#define FILLRED 16
#define FILLGREEN 16
#define FILLBLUE 128
#define FILLTRANS 128

// Sprite image structure.
struct IMAGE
{
  uint32_t BMPNum;	// Source bitmap index.
  uint32_t Offset;	// byte offset within source bitmap.
  uint32_t Width;	// Width of image.
  uint32_t Height;	// Height of image.
  uint32_t Modulus;	// Width of source bitmap.
  int32_t XOffset;	// X offset for drawing.
  int32_t YOffset;	// Y offset for drawing.
};

enum
{
  FR_IGNORE,	// Fill rect is ignored.
  FR_FRAME,	// Fill rect drawn relative to frame.
  FR_LEFT,	// Fill rect drawn relative to left of frame.
  FR_RIGHT,	// Fill rect drawn relative to right of frame.
  FR_TOP,		// Fill rect drawn relative to top of frame.
  FR_BOTTOM,	// Fill rect drawn relative to bottom of frame.
};

enum
{
  FR_SOLID,	// Bitmap drawn solid.
  FR_KEYED,	// Bitmap drawn with colour 0 transparent.
};

struct FRAMERECT
{
  uint16_t Type;					// One of the FR_... values.
  int16_t TLXOffset, TLYOffset;	// Offsets for the rect fill.
  int16_t BRXOffset, BRYOffset;
  uint32_t ColourIndex;			// Fill colour (ARGB).
};

// Frame definition structure.
struct IMAGEFRAME
{
  int16_t OffsetX0, OffsetY0;	// Offset top left of frame.
  int16_t OffsetX1, OffsetY1;	// Offset bottom right of frame.
  int16_t TopLeft;				// Image indecies for the corners ( -1 = don't draw).
  int16_t TopRight;
  int16_t BottomLeft;
  int16_t BottomRight;
  int16_t TopEdge, TopType;		// Image indecies for the edges ( -1 = don't draw). Type ie FR_SOLID or FR_KEYED.
  int16_t RightEdge, RightType;
  int16_t BottomEdge, BottomType;
  int16_t LeftEdge, LeftType;
  FRAMERECT FRect[5];			// Fill rectangles.
};

struct TABDEF
{
  int16_t MajorUp;			// Index of image to use for tab not pressed.
  int16_t MajorDown;		// Index of image to use for tab pressed.
  int16_t MajorHilight;		// Index of image to use for tab hilighted by mouse.
  int16_t MajorSelected;	// Index of image to use for tab selected ( same as pressed ).

  int16_t MinorUp;			// As above but for minot tabs.
  int16_t MinorDown;
  int16_t MinorHilight;
  int16_t MinorSelected;
};

extern IMAGEFILE* IntImages;	// All the 2d graphics for the user interface.

// A few useful defined frames.
extern IMAGEFRAME FrameNormal;
extern IMAGEFRAME FrameDesignComponent;
extern IMAGEFRAME FrameRadar;
extern IMAGEFRAME FrameObject;
extern IMAGEFRAME FrameStats;
extern IMAGEFRAME FrameDesignLeft;
extern IMAGEFRAME FrameDesignRight;
extern IMAGEFRAME FrameDesignCenter;
extern IMAGEFRAME FrameDesignComponent;
extern IMAGEFRAME FrameDesignView;
extern IMAGEFRAME FrameDesignHilight;
extern IMAGEFRAME FrameText;

// A few useful defined tabs.
extern TABDEF StandardTab;
extern TABDEF SystemTab;
extern TABDEF SmallTab;

#include "intfac.h"		// Interface image id's.

bool imageInitBitmaps(void);

void imageDeleteBitmaps(void);

// Draw an image to a surface.
//extern void DrawImageSR(IMAGE *Image,UDWORD x,UDWORD y);

// Draw an image to a display memory.
//extern void DrawImage4101(IMAGE *Image,UDWORD x,UDWORD y);

//extern void DrawImageRect4101(IMAGE *Image,UDWORD x,UDWORD y,UDWORD x0,UDWORD y0,UDWORD Width,UDWORD Height);

//extern void DrawTransImageRect4101(IMAGE *Image,UDWORD x,UDWORD y,UDWORD x0,UDWORD y0,UDWORD Width,UDWORD Height);

// Draw an image to a surface with colour 0 transparent.
//extern void DrawTransImageSR(IMAGE *Image,UDWORD x,UDWORD y);

// Draw an image to a display memory with colour 0 transparent.
//extern void DrawTransImage4101(IMAGE *Image,UDWORD x,UDWORD y);

// Enable / Dissable locks.
void DrawEnableLocks(bool Enable);

// Begin a rendering lock.
void DrawBegin(void);

// End a rendering lock.
void DrawEnd(void);

// Draws a transparent window
void RenderWindowFrame(IMAGEFRAME* Frame, uint32_t x, uint32_t y, uint32_t Width, uint32_t Height);

// Draws a solid window
void RenderOpaqueWindow(IMAGEFRAME* Frame, uint32_t x, uint32_t y, uint32_t Width, uint32_t Height);

// Called by RenderWindowFrame and RenderOpaqueWindow but you can call it yourself if you want.
void RenderWindow(IMAGEFRAME* Frame, uint32_t x, uint32_t y, uint32_t Width, uint32_t Height, bool Opaque);

