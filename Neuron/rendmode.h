#pragma once

#include "ivisdef.h"
#include "pieBlitFunc.h"

//patch

#define	iV_Line					pie_Line
#define	iV_Box					pie_Box
#define	iV_BoxFill				pie_BoxFillIndex
#define	iV_TransBoxFill			pie_TransBoxFill
#define	iV_UniTransBoxFill		pie_UniTransBoxFill
#define	iV_DrawImage			pie_ImageFileID
#define	iV_DrawImageRect		pie_ImageFileIDTile
#define	iV_DrawTransImage		pie_ImageFileID
#define	iV_DrawTransImageRect	pie_ImageFileIDTile

#define iV_MODE_4101		0x4101			// DDX 640x480x256
#define REND_D3D_RGB		0x133			// Direct3D 640x480x16bit RGB renderer (mmx)
#define REND_D3D_HAL		0x143			// Direct3D 640x480x16bit hardware
#define REND_D3D_REF		0x153			// Direct3D 640x480x16bit hardware
#define REND_GLIDE_3DFX		0x200			// 3dfx Glide API
#define REND_UNDEFINED		-1				// undefined mode

// polygon flags	b0..b7: col, b24..b31: anim index

//#define PIE_FLAT			0x00000100
#define PIE_TEXTURED		0x00000200
//#define PIE_WIRE			0x00000400
#define PIE_COLOURKEYED		0x00000800
//#define PIE_GOURAUD			0x00001000
#define PIE_NO_CULL			0x00002000
//#define PIE_TEXANIM			0x00004000	// PIE_TEX must be set also
#define PIE_ALPHA			0x00040000

#define REND_SURFACE_SCREEN		1
#define REND_SURFACE_USR		2

#define iV_SCREEN_Y_MAX		pie_GetVideoBufferHeight()

#define iV_SCREEN_WIDTH		(rendSurface.width)

extern iSurface rendSurface;

extern void iV_SurfaceDestroy(iSurface* s);
extern iSurface* iV_SurfaceCreate(uint32 flags, int width, int height, int xp, int yp, uint8* buffer);

extern int iV_GetDisplayWidth(void);
extern int iV_GetDisplayHeight(void);

/* Blit a transparent rectangle to the back buffer */
extern void iVBlitTransRect(UDWORD x0, UDWORD x1, UDWORD y0, UDWORD y1);

/* Optimised DWORD read/write to memory */
extern void iVFBlitTransRect(UDWORD x0, UDWORD y0, UDWORD x1, UDWORD y1);

/* Possible filter colours for the transparency rectangle blit */
#define TRANS_GREY	1

extern void iV_DrawMousePointer(int x, int y);
extern void iV_SetMousePointer(IMAGEFILE* ImageFile, UWORD ImageID);
