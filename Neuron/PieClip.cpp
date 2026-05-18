#include "pch.h"
#include "pieclip.h"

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

