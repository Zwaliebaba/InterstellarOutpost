#pragma once

#include "ivisdef.h"
#include "MathCommon.h"

using WORLDCOORD = uint32_t;
using ANGLE = int16_t;

struct OBJPOS
{
  WORLDCOORD x, y, z;
  ANGLE pitch, yaw, roll;
};

void GetRealCameraPos(OBJPOS* Camera, int32_t Distance, iVector* CameraLoc);
