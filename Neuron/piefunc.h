#pragma once

void pie_InitMaths(void);
uint8_t pie_ByteScale(uint8_t a, uint8_t b);

void pie_TransColouredTriangle(PIEVERTEX* vrt, uint32_t rgb, uint32_t trans);
void pie_DrawViewingWindow(iVector* v, uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2, uint32_t colour);
