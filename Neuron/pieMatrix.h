/*
 * pieMatrix.h
 *
 * DEPRECATED - Legacy matrix functions for pumpkin image library.
 * 
 * This file is maintained for backward compatibility only.
 * New code should use RenderTransforms directly:
 * 
 *   #include "RenderTransforms.h"
 *   RenderTransforms::Get().PushMatrix();    // instead of pie_MatBegin()
 *   RenderTransforms::Get().RotateY(angle);  // instead of pie_MatRotY()
 *   RenderTransforms::Get().PopMatrix();     // instead of pie_MatEnd()
 * 
 * The pie_* functions now internally call RenderTransforms.
 */

#ifndef _pieMatrix_h
#define _pieMatrix_h

#include "pieDef.h"

/*
 * DEPRECATED: SDMATRIX structure
 * Use XMFLOAT4X4 from DirectXMath instead.
 * This structure is maintained for code that directly accesses psMatrix.
 */
using SDMATRIX = struct
{
  SDWORD a, b, c, d, e, f, g, h, i, j, k, l;
};

/*
 * DEPRECATED: Global Variables
 * psMatrix is synced with RenderTransforms internal state.
 * Direct access still works but prefer RenderTransforms API.
 */
extern SDMATRIX* psMatrix;

//*************************************************************************
// DEPRECATED MACROS - Use RenderTransforms methods instead
// SIN/COS now use std::sin/std::cos internally via MathCommon.h
//*************************************************************************

#include "MathCommon.h"
#include <cmath>

// Legacy SIN/COS macros - now use std::sin/std::cos with FP12 scaling
// Input: angle where 65536 = 360 degrees
// Output: result * 4096 (FP12 fixed-point)
#define SIN(X) Neuron::Math::SinFP12(X)
#define COS(X) Neuron::Math::CosFP12(X)

#define pie_MATTRANS(X,Y,Z)		{	psMatrix->j = (X)<<FP12_SHIFT;				\
									psMatrix->k = (Y)<<FP12_SHIFT;				\
									psMatrix->l = (Z)<<FP12_SHIFT;	}
//*************************************************************************

#define pie_SETUP_ROTATE_PROJECT																\
	int32 _ivzfx, _ivzfy, _ivx, _ivy, _ivz

#define pie_ROTATE_PROJECT(x,y,z,xs,ys)										\
{																			\
	_ivx = (x) * psMatrix->a + (y) * psMatrix->d + (z) * psMatrix->g +	\
				psMatrix->j;												\
	_ivy = (x) * psMatrix->b + (y) * psMatrix->e + (z) * psMatrix->h +	\
				psMatrix->k;												\
	_ivz = (x) * psMatrix->c + (y) * psMatrix->f + (z) * psMatrix->i +	\
				psMatrix->l;												\
	_ivzfx = _ivz >> rendSurface.xpshift;							\
	_ivzfy = _ivz >> rendSurface.ypshift;							\
	if ((_ivzfx > 0) && (_ivzfy > 0))										\
	{																		\
		(xs) = rendSurface.xcentre + (int32) (_ivx / _ivzfx);		\
		(ys) = rendSurface.ycentre - (int32) (_ivy / _ivzfy);		\
	}																		\
	else																	\
	{																		\
		(xs) = 1<<15;														\
		(ys) = 1<<15;														\
	}																		\
}

//*************************************************************************

#define pie_ROTATE_TRANSLATE(x,y,z,xs,ys,zs)										\
{																			\
	xs = (x) * psMatrix->a + (y) * psMatrix->d + (z) * psMatrix->g +	\
				psMatrix->j;												\
	ys = (x) * psMatrix->b + (y) * psMatrix->e + (z) * psMatrix->h +	\
				psMatrix->k;												\
	zs = (x) * psMatrix->c + (y) * psMatrix->f + (z) * psMatrix->i +	\
				psMatrix->l;												\
	xs >>=FP12_SHIFT;												\
	ys >>=FP12_SHIFT;												\
	zs >>=FP12_SHIFT;												\
}

//*************************************************************************

#define pie_TRANSLATE(x, y, z)																\
{																									\
	psMatrix->j += ((x) * psMatrix->a + (y) * psMatrix->d + 					\
						(z) * psMatrix->g);													\
	psMatrix->k += ((x) * psMatrix->b + (y) * psMatrix->e + 					\
						(z) * psMatrix->h);													\
	psMatrix->l += ((x) * psMatrix->c + (y) * psMatrix->f + 					\
						(z) * psMatrix->i);													\
}

//*************************************************************************

#define pie_CLOCKWISE(x0,y0,x1,y1,x2,y2) ((((y1)-(y0)) * ((x2)-(x1))) <=	\
															(((x1)-(x0)) * ((y2)-(y1))))

//*************************************************************************
// DEPRECATED FUNCTIONS - Now wrap RenderTransforms
// Use RenderTransforms::Get() methods directly in new code.
//*************************************************************************

extern void pie_MatInit(void);    // Use: RenderTransforms::Get().Reset()
extern void pie_MatBegin(void);   // Use: RenderTransforms::Get().PushMatrix()
extern void pie_MatEnd(void);     // Use: RenderTransforms::Get().PopMatrix()
extern void pie_MatRotX(int x);   // Use: RenderTransforms::Get().RotateX(x)
extern void pie_MatRotY(int y);   // Use: RenderTransforms::Get().RotateY(y)
extern void pie_MatRotZ(int z);   // Use: RenderTransforms::Get().RotateZ(z)
extern int32 pie_RotProj(iVector* v3d, iPoint* v2d);  // Use: RenderTransforms::Get().RotateProject()

//*************************************************************************

extern void pie_VectorNormalise(iVector* v);
extern void pie_SurfaceNormal(iVector* p1, iVector* p2, iVector* p3, iVector* v);
extern void pie_SetGeometricOffset(int x, int y);
extern BOOL pie_PieClockwise(PIEVERTEX* s);

//*************************************************************************
// DirectXMath Interop - Use GameMath.h for XMMATRIX/XMVECTOR types
// These helpers allow gradual migration from fixed-point to floating-point.
//*************************************************************************

// Legacy angle conversion: 65536 = 360 degrees = 2*PI radians
#define PIE_ANGLE_TO_RADIANS(angle) ((static_cast<float>(angle) / 65536.0f) * 6.28318530718f)
#define PIE_RADIANS_TO_ANGLE(rad)   (static_cast<int32>((rad / 6.28318530718f) * 65536.0f))

#endif
