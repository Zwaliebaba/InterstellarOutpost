#pragma once

#include "ivisdef.h"
#include "Renderer.h"

//-----------------------------------------------------------------------------
// Legacy macro mappings (iV_* -> pie_*)
// TODO: Phase out in favor of direct Renderer:: calls
//-----------------------------------------------------------------------------

#define	iV_Line					Renderer::DrawLine
#define	iV_Box					Renderer::DrawBox
#define	iV_BoxFill				Renderer::DrawFilledBoxIndex
#define	iV_TransBoxFill			Renderer::DrawTransBox
#define	iV_UniTransBoxFill		Renderer::DrawTransBoxColored
#define	iV_DrawImage			Renderer::DrawImage
#define	iV_DrawImageRect		Renderer::DrawImageTile
#define	iV_DrawTransImage		Renderer::DrawImage
#define	iV_DrawTransImageRect	Renderer::DrawImageTile

//-----------------------------------------------------------------------------
// Render modes
// Note: Only REND_D3D_HAL is actively used. Others kept for compatibility.
//-----------------------------------------------------------------------------

#define REND_D3D_RGB		0x133			// Direct3D software (legacy, rarely used)
#define REND_D3D_HAL		0x143			// Direct3D hardware accelerated (primary mode)
#define REND_D3D_REF		0x153			// Direct3D reference rasterizer (fallback)
#define REND_GLIDE_3DFX		0x200			// 3dfx Glide API (OBSOLETE - code paths dead)
#define REND_UNDEFINED		-1				// Undefined mode

// OBSOLETE - This mode is no longer supported:
// #define iV_MODE_4101     0x4101         // DDX 640x480x256 (removed)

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

void iV_SurfaceDestroy(iSurface* s);
iSurface* iV_SurfaceCreate(uint32 flags, int width, int height, int xp, int yp, uint8* buffer);

/* Possible filter colours for the transparency rectangle blit */
#define TRANS_GREY	1

void iV_DrawMousePointer(int x, int y);
void iV_SetMousePointer(IMAGEFILE* ImageFile, uint16_t ImageID);
