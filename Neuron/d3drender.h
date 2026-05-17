#pragma once

#include "pieState.h"
#include "pieDef.h"

struct D3DINFO
{
  bool bZBufferOn;
  bool bAlphaKey;
};

bool InitD3D(D3DINFO* psD3Dinfo);
void ShutDownD3D(void);
void D3D_PIEPolygon(int32_t numVerts, PIEVERTEX* pVrts);
void D3DDrawPoly(int nVerts, D3D9TLVERTEX* psVert);

void D3DSetTranslucencyMode(TRANSLUCENCY_MODE transMode);

void D3DReInit(void);
void D3DTestCooperativeLevel(bool bGotFocus);

