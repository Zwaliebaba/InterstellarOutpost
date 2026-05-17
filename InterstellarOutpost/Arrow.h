#pragma once

#include "pieTypes.h"

bool arrowAdd(int32_t iBaseX, int32_t iBaseY, int32_t iBaseZ, int32_t iHeadX, int32_t iHeadY, int32_t iHeadZ, uint32_t iColour);
void arrowDrawAll(void);
void draw3dLine(iVector* src, iVector* dest, uint32_t col);
