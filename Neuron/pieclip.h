#pragma once

#include "piedef.h"

#define CLIP_BORDER	0

void pie_Set2DClip(int x0, int y0, int x1, int y1);
bool pie_SetVideoBufferWidth(uint32_t width);
bool pie_SetVideoBufferHeight(uint32_t height);
uint32_t pie_GetVideoBufferWidth(void);
uint32_t pie_GetVideoBufferHeight(void);

