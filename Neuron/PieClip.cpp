#include "pch.h"
#include "ivi.h"
#include "pieclip.h"
#include "piedef.h"
#include "rendmode.h"
#include "DX12DrawLayer.h"

static uint32_t videoBufferWidth = 640, videoBufferHeight = 480;

// Arbitrary resolutions are supported. Values are only clamped to a sane
// range so the UI and renderer always have a usable buffer: the 2D UI needs
// at least 640x480, and the upper bound matches iV_SCANTABLE_MAX.
#define MIN_VIDEO_BUFFER_WIDTH   640
#define MIN_VIDEO_BUFFER_HEIGHT  480
#define MAX_VIDEO_BUFFER_WIDTH   7680
#define MAX_VIDEO_BUFFER_HEIGHT  4320

bool pie_SetVideoBufferWidth(uint32_t width)
{
  if (width < MIN_VIDEO_BUFFER_WIDTH)
    width = MIN_VIDEO_BUFFER_WIDTH;
  else if (width > MAX_VIDEO_BUFFER_WIDTH)
    width = MAX_VIDEO_BUFFER_WIDTH;

  videoBufferWidth = width;
  return (true);
}

bool pie_SetVideoBufferHeight(uint32_t height)
{
  if (height < MIN_VIDEO_BUFFER_HEIGHT)
    height = MIN_VIDEO_BUFFER_HEIGHT;
  else if (height > MAX_VIDEO_BUFFER_HEIGHT)
    height = MAX_VIDEO_BUFFER_HEIGHT;

  videoBufferHeight = height;
  return (true);
}

uint32_t pie_GetVideoBufferWidth(void) { return (videoBufferWidth); }

uint32_t pie_GetVideoBufferHeight(void) { return (videoBufferHeight); }

void pie_Set2DClip(int x0, int y0, int x1, int y1)
{
  static bool bFirstCall = true;
  if (bFirstCall)
  {
    DebugTrace("pie_Set2DClip: Initial clip region set to ({},{})-({},{})\n", x0, y0, x1, y1);
    bFirstCall = false;
  }

  rendSurface.clip.left = x0;
  rendSurface.clip.top = y0;
  rendSurface.clip.right = x1;
  rendSurface.clip.bottom = y1;

  // DX12: the GPU rasterizer does the clipping -- feed the clip region to the
  // hardware scissor rectangle.
  DX12DrawLayer::SetScissor(x0, y0, x1, y1);
}
