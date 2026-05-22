#include "pch.h"
#include "ivisdef.h"
#include "MathCommon.h"
#include "bspimd.h"

// Calculate the real camera position based on the coordinates of the camera and the camera
// distance - the result is stores in CameraLoc ,,  up is +ve Y
void GetRealCameraPos(OBJPOS* Camera, int32_t Distance, iVector* CameraLoc)
{
  //  as pitch is negative ... we need to subtract the value from y to go up the axis
  CameraLoc->y = Camera->y - static_cast<int>(Math::SinF(Camera->pitch) * Distance);

  int Yinc = static_cast<int>(Math::CosF(Camera->pitch) * Distance);

  CameraLoc->x = Camera->x + static_cast<int>(Math::SinF(-Camera->yaw) * (-Yinc));
  CameraLoc->z = Camera->z + static_cast<int>(Math::CosF(-Camera->yaw) * Yinc);
}
