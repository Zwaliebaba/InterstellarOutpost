#ifndef _bspfunc_h_
#define _bspfunc_h_

#include "bspImd.h"
#include "ivisdef.h"

extern void GetRealCameraPos(const OBJPOS* Camera, SDWORD Distance, iVector* CameraLoc);

extern PSBSPTREENODE InitNode(PSBSPTREENODE psBSPNode);

extern void GetPlane(iIMDShape* s, UDWORD PolygonID, PSPLANE psPlane);

#endif
