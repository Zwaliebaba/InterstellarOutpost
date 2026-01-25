#pragma once

#include <d3d9.h>
#include "pieState.h"
#include "texd3d.h"
#include "pieDef.h"

struct D3DINFO
{
  BOOL bZBufferOn;
  BOOL bAlphaKey;
};

extern BOOL InitD3D(D3DINFO* psD3Dinfo);
extern void ShutDownD3D(void);
extern void BeginSceneD3D(void);
extern void EndSceneD3D(void);
extern void D3D_PIEPolygon(SDWORD numVerts, PIEVERTEX* pVrts);
extern void D3DDrawPoly(int nVerts, D3D9TLVERTEX* psVert);

extern void D3DSetTranslucencyMode(TRANSLUCENCY_MODE transMode);
extern void D3DEnableFog(BOOL bEnable);
extern void D3DSetFogColour(D3DCOLOR dwColor);

extern void D3DSetColourKeying(BOOL bKeyingOn);

extern void D3DSetDepthWrite(BOOL bWriteEnable);
extern void D3DSetDepthCompare(D3DCMPFUNC depthCompare);

extern BOOL D3DGetAlphaKey(void);

extern void D3DSetTexelOffsetState(BOOL bOffsetOn);

extern void D3DReInit(void);
extern void D3DTestCooperativeLevel(BOOL bGotFocus);

extern IDirect3DDevice9* d3d_GetDevice(void);
extern IDirect3D9* d3d_GetD3D(void);

