#pragma once

#include "pieTypes.h"

bool arrowAdd(SDWORD iBaseX, SDWORD iBaseY, SDWORD iBaseZ, SDWORD iHeadX, SDWORD iHeadY, SDWORD iHeadZ, UDWORD iColour);
void arrowDrawAll(void);
void draw3dLine(iVector* src, iVector* dest, UDWORD col);
