#pragma once

#include "piedef.h"

#define CLIP_BORDER	0

void pie_Set2DClip(int x0, int y0, int x1, int y1);
int pie_PolyClipTex2D(int npoints, iVertex* points, iVertex* clip);

int pie_ClipTextured(int npoints, PIEVERTEX* points, PIEVERTEX* clip, BOOL bSpecular);
int pie_ClipTexturedTriangleFast(PIEVERTEX* v1, PIEVERTEX* v2, PIEVERTEX* v3, PIEVERTEX* clipped, BOOL bSpecular);
int pie_ClipFlat2dLine(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1);
BOOL pie_SetVideoBufferWidth(UDWORD width);
BOOL pie_SetVideoBufferHeight(UDWORD height);
UDWORD pie_GetVideoBufferWidth(void);
UDWORD pie_GetVideoBufferHeight(void);
