#include "pch.h"
#include "Renderer.h"
#include "DX12DrawLayer.h"
#include "pieBlitFunc.h"
#include "pieClip.h"
#include "piedef.h"
#include "pieFunc.h"
#include "pieState.h"
#include "rendMode.h"

static uint8_t aByteScale[256][256];

void pie_CornerBox(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, uint8_t a, uint8_t b, uint8_t c, uint8_t d) {}

void pie_DrawViewingWindow(iVector* v, uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2, uint32_t colour)
{
  // The viewing window is the camera-view trapezoid drawn over the radar.
  // Clip it to the radar rectangle with the GPU scissor and draw the outline;
  // the rasterizer discards anything outside -- no CPU clipping needed.
  pie_Set2DClip(x1, y1, x2 - 1, y2 - 1);

  const int32_t xs[4] = {v[1].x, v[0].x, v[2].x, v[3].x};
  const int32_t ys[4] = {v[1].y, v[0].y, v[2].y, v[3].y};
  for (int32_t i = 0; i < 4; i++)
    Renderer::DrawLine(xs[i], ys[i], xs[(i + 1) & 3], ys[(i + 1) & 3], colour);

  pie_Set2DClip(CLIP_BORDER, CLIP_BORDER, rendSurface.width - CLIP_BORDER, rendSurface.height - CLIP_BORDER);
}

void pie_TransColouredTriangle(PIEVERTEX* vrt, uint32_t rgb, uint32_t trans)
{
  // Untextured additive triangle in screen space; the colour rides in the
  // vertex specular. Force the alpha opaque so the SrcAlpha,One blend keeps
  // the colour.
  DX12DrawLayer::DrawTriangle(
    static_cast<float>(vrt[0].sx), static_cast<float>(vrt[0].sy), vrt[0].specular.argb | 0xFF000000u,
    static_cast<float>(vrt[1].sx), static_cast<float>(vrt[1].sy), vrt[1].specular.argb | 0xFF000000u,
    static_cast<float>(vrt[2].sx), static_cast<float>(vrt[2].sy), vrt[2].specular.argb | 0xFF000000u,
    DX12DrawLayer::BlendMode::Additive);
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
