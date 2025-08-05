#include "pch.h"
#include "ani.h"
#include "FrameResource.h"

void* anim_GetShapeFunc(STRING* pStr) { return resGetData("IMD", pStr); }
