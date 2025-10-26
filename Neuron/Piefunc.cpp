#include "pch.h"
#include "d3d.h"
#include "d3drender.h"
#include "GTime.h"
#include "pieClip.h"
#include "piedef.h"
#include "pieFunc.h"
#include "pieMatrix.h"
#include "pieState.h"
#include "rendMode.h"

static PIEPIXEL scrPoints[pie_MAX_POLYS];
static PIEVERTEX pieVrts[pie_MAX_POLY_VERTS];
static PIEVERTEX clippedVrts[pie_MAX_POLY_VERTS];
static D3DTLVERTEX d3dVrts[pie_MAX_POLY_VERTS];
static uint8_t aByteScale[256][256];

void pie_CornerBox(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, UDWORD colour, uint8_t a, uint8_t b, uint8_t c, uint8_t d) {}

#define D3D_VIEW_WINDOW
#ifndef D3D_VIEW_WINDOW
void	pie_DrawViewingWindow( iVector *v, UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2,UDWORD colour)
{
	if(pie_GetRenderEngine() == ENGINE_GLIDE)
	{
		gl_DrawViewingWindow(v,x1,y1,x2,y2,colour);
	}
}
#else
void pie_DrawViewingWindow(iVector* v, UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2, UDWORD colour)
{
  {
    pie_SetTexturePage(-1);
    pie_SetRendMode(REND_ALPHA_FLAT);
    //PIE verts
    pieVrts[0].sx = v[1].x;
    pieVrts[0].sy = v[1].y;
    //cull triangles with off screen points
    pieVrts[0].sz = INTERFACE_DEPTH;

    pieVrts[0].tu = 0.0;
    pieVrts[0].tv = 0.0;
    pieVrts[0].light.argb = colour;//0x7fffffff;
    pieVrts[0].specular.argb = 0;

    memcpy(&pieVrts[1], &pieVrts[0], sizeof(PIEVERTEX));
    memcpy(&pieVrts[2], &pieVrts[0], sizeof(PIEVERTEX));
    memcpy(&pieVrts[3], &pieVrts[0], sizeof(PIEVERTEX));
    memcpy(&pieVrts[4], &pieVrts[0], sizeof(PIEVERTEX));

    pieVrts[1].sx = v[0].x;
    pieVrts[1].sy = v[0].y;

    pieVrts[2].sx = v[2].x;
    pieVrts[2].sy = v[2].y;

    pieVrts[3].sx = v[3].x;
    pieVrts[3].sy = v[3].y;

    pie_Set2DClip(x1, y1, x2 - 1, y2 - 1);
    SDWORD clip = pie_ClipTextured(4, &pieVrts[0], &clippedVrts[0], FALSE);
    pie_Set2DClip(CLIP_BORDER,CLIP_BORDER, rendSurface.width - CLIP_BORDER, rendSurface.height - CLIP_BORDER);

#ifndef NO_RENDER

    if (clip >= 3)
    {
      if (pie_Translucent())
        D3D_PIEPolygon(clip, &clippedVrts[0]);
      else
      {
        for (SDWORD i = 0; i < (clip - 1); i++)
          pie_Line(clippedVrts[i].sx, clippedVrts[i].sy, clippedVrts[i + 1].sx, clippedVrts[i + 1].sy, colour);
        pie_Line(clippedVrts[clip - 1].sx, clippedVrts[clip - 1].sy, clippedVrts[0].sx, clippedVrts[0].sy, colour);
      }
    }
#endif
  }
}
#endif

void pie_TransColouredTriangle(PIEVERTEX* vrt, UDWORD rgb, UDWORD trans)
{
  if (pie_GetRenderEngine() == ENGINE_D3D)
  {
    // Give us a D3D version jezza!
    UDWORD clip = pie_ClipTexturedTriangleFast(&vrt[0], &vrt[1], &vrt[2], &clippedVrts[0], TRUE);

    if (clip >= 3)
    {
      pie_SetTexturePage(-1);
      pie_SetRendMode(REND_ALPHA_ITERATED);
      D3D_PIEPolygon(clip, &clippedVrts[0]);
    }
  }
}

#define FOG_RATE 4

void pie_InitMaths(void)
{
  for (UDWORD a = 0; a <= UBYTE_MAX; a++)
    for (UDWORD b = 0; b <= UBYTE_MAX; b++)
    {
      UDWORD bigC = a * b;
      bigC /= UBYTE_MAX;
      ASSERT_TEXT(bigC <= UBYTE_MAX,"light_InitMaths; rounding error");
      uint8_t c = static_cast<uint8_t>(bigC);
      aByteScale[a][b] = c;
    }
}

uint8_t pie_ByteScale(uint8_t a, uint8_t b) { return aByteScale[a][b]; }

//render raw data in system memory to direct draw surface
//use outside of D3D sceen only
void pie_RenderImageToSurface(LPDIRECTDRAWSURFACE4 lpDDS4, SDWORD surfaceOffsetX, SDWORD surfaceOffsetY, UWORD* pSrcData, SDWORD srcWidth,
                              SDWORD srcHeight, SDWORD srcStride)
{
  DDSURFACEDESC2 DD_sd;

  // We lock the surface before blitting video to it.
  DD_sd.dwSize = sizeof(DD_sd);
  if (lpDDS4->GetSurfaceDesc(&DD_sd) != DD_OK)
  {
    DBERROR(("pie_RenderImageToSurface GetSurfaceDesc failed:\n"));
    return;
  }

  HRESULT hRes = lpDDS4->Lock(nullptr, &DD_sd,DDLOCK_WAIT, nullptr);
  if (hRes != DD_OK)
    DBERROR(("pie_RenderImageToSurface buffer lock failed:({})", hRes));

  auto pSurface = static_cast<WORD*>(DD_sd.lpSurface);
  UWORD* pSrc = pSrcData;

  //word strides
  SDWORD surfaceStride = DD_sd.lPitch / 2;
  srcStride /= 2;

  pSurface += (surfaceOffsetX + surfaceOffsetY * surfaceStride);

  int surfaceSkip = surfaceStride - srcWidth;
  int srcSkip = srcStride - srcWidth;

  for (int i = 0; i < srcHeight; i++)
  {
    for (int j = 0; j < srcWidth; j++)
      *pSurface++ = *pSrc++;
    pSurface += surfaceSkip;
    pSrc += srcSkip;
  }
  // We can unlock the surface now as we have finished with it, 
  lpDDS4->Unlock(nullptr);
}
