#pragma once

void pie_InitMaths(void);
uint8_t pie_ByteScale(uint8_t a, uint8_t b);
void pie_CornerBox(SDWORD x0, SDWORD y0, SDWORD x1, SDWORD y1, UDWORD colour, uint8_t a, uint8_t b, uint8_t c, uint8_t d);

void pie_TransColouredTriangle(PIEVERTEX* vrt, UDWORD rgb, UDWORD trans);
void pie_DrawViewingWindow(iVector* v, UDWORD x1, UDWORD y1, UDWORD x2, UDWORD y2, UDWORD colour);
