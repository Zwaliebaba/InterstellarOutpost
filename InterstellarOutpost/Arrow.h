#pragma once

#include "pieTypes.h"

BOOL arrowAdd(SDWORD iBaseX, SDWORD iBaseY, SDWORD iBaseZ, SDWORD iHeadX, SDWORD iHeadY, SDWORD iHeadZ, uint8_t iColour);
void arrowDrawAll(void);
extern void draw3dLine(iVector* src, iVector* dest, uint8_t col);
