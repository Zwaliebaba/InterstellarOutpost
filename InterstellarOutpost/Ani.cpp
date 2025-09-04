#include "pch.h"
#include "ani.h"

void* anim_GetShapeFunc(const STRING* pStr) { return resGetData("IMD", pStr); }
