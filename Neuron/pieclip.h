#pragma once

#include "piedef.h"

#define CLIP_BORDER	0

void pie_Set2DClip(int x0, int y0, int x1, int y1);
int pie_PolyClipTex2D(int npoints, iVertex* points, iVertex* clip);

int pie_ClipTextured(int npoints, PIEVERTEX* points, PIEVERTEX* clip, bool bSpecular);
int pie_ClipTexturedTriangleFast(PIEVERTEX* v1, PIEVERTEX* v2, PIEVERTEX* v3, PIEVERTEX* clipped, bool bSpecular);
int pie_ClipFlat2dLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
bool pie_SetVideoBufferWidth(uint32_t width);
bool pie_SetVideoBufferHeight(uint32_t height);
uint32_t pie_GetVideoBufferWidth(void);
uint32_t pie_GetVideoBufferHeight(void);
