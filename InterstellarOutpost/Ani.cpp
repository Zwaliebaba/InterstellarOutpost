#include "pch.h"
#include "ani.h"

void* anim_GetShapeFunc(const char* pStr) { return resGetData("IMD", pStr); }
