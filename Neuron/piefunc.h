#pragma once

#include "d3d.h"

extern void pie_InitMaths(void);
extern uint8_t pie_ByteScale(uint8_t a, uint8_t b);
extern void pie_CornerBox(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, UDWORD colour, uint8_t a, uint8_t b, uint8_t c, uint8_t d);

extern void pie_TransColouredTriangle(PIEVERTEX* vrt, UDWORD rgb, UDWORD trans);
extern void pie_RenderImageToSurface(LPDIRECTDRAWSURFACE4 lpDDS4, SDWORD surfaceOffsetX, SDWORD surfaceOffsetY, UWORD* pSrcData, SDWORD srcWidth,
                                     SDWORD srcHeight, SDWORD srcStride);
extern void pie_DrawViewingWindow(iVector* v, UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2, UDWORD colour);
