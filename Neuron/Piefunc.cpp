#include "pch.h"
#include "Renderer.h"
#include "DX12DrawLayer.h"
#include "d3drender.h"
#include "pieBlitFunc.h"
#include "pieClip.h"
#include "piedef.h"
#include "pieFunc.h"
#include "pieState.h"
#include "rendMode.h"

static PIEVERTEX pieVrts[pie_MAX_POLY_VERTS];
static PIEVERTEX clippedVrts[pie_MAX_POLY_VERTS];
static uint8_t aByteScale[256][256];

void pie_CornerBox(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, uint8_t a, uint8_t b, uint8_t c, uint8_t d) {}

#define D3D_VIEW_WINDOW
void pie_DrawViewingWindow(iVector* v, uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2, uint32_t colour)
{
  {
    pie_SetTexturePage(-1);
    pie_SetBlendMode(BlendMode::Alpha);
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
    int32_t clip = pie_ClipTextured(4, &pieVrts[0], &clippedVrts[0], false);
    pie_Set2DClip(CLIP_BORDER,CLIP_BORDER, rendSurface.width - CLIP_BORDER, rendSurface.height - CLIP_BORDER);

#ifndef NO_RENDER

    if (clip >= 3)
    {
      if (pie_Translucent())
        D3D_PIEPolygon(clip, &clippedVrts[0]);
      else
      {
        for (int32_t i = 0; i < (clip - 1); i++)
          Renderer::DrawLine(clippedVrts[i].sx, clippedVrts[i].sy, clippedVrts[i + 1].sx, clippedVrts[i + 1].sy, colour);
        Renderer::DrawLine(clippedVrts[clip - 1].sx, clippedVrts[clip - 1].sy, clippedVrts[0].sx, clippedVrts[0].sy, colour);
      }
    }
#endif
  }
}

void pie_TransColouredTriangle(PIEVERTEX* vrt, uint32_t rgb, uint32_t trans)
{
  if (Renderer::GetRenderMode() == Renderer::RenderMode::DX12)
  {
    // Untextured additive triangle in screen space; the colour rides in the
    // vertex specular (the DX9 path adds it via fixed-function specular).
    // Force the alpha opaque so the SrcAlpha,One blend keeps the colour.
    DX12DrawLayer::DrawTriangle(
      static_cast<float>(vrt[0].sx), static_cast<float>(vrt[0].sy), vrt[0].specular.argb | 0xFF000000u,
      static_cast<float>(vrt[1].sx), static_cast<float>(vrt[1].sy), vrt[1].specular.argb | 0xFF000000u,
      static_cast<float>(vrt[2].sx), static_cast<float>(vrt[2].sy), vrt[2].specular.argb | 0xFF000000u,
      DX12DrawLayer::BlendMode::Additive);
    return;
  }

  // Give us a D3D version jezza!
  uint32_t clip = pie_ClipTexturedTriangleFast(&vrt[0], &vrt[1], &vrt[2], &clippedVrts[0], true);

  if (clip >= 3)
  {
    pie_SetTexturePage(-1);
    pie_SetBlendMode(BlendMode::Additive);
    D3D_PIEPolygon(clip, &clippedVrts[0]);
  }
}

#define FOG_RATE 4

void pie_InitMaths(void)
{
  for (uint32_t a = 0; a <= UINT8_MAX; a++)
    for (uint32_t b = 0; b <= UINT8_MAX; b++)
    {
      uint32_t bigC = a * b;
      bigC /= UINT8_MAX;
      ASSERT_TEXT(bigC <= UINT8_MAX,"light_InitMaths; rounding error");
      uint8_t c = static_cast<uint8_t>(bigC);
      aByteScale[a][b] = c;
    }
}

uint8_t pie_ByteScale(uint8_t a, uint8_t b) { return aByteScale[a][b]; }
