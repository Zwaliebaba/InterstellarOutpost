/*
 * pieMatrix.h
 *
 * Matrix functions for the rendering system.
 * Now uses floating-point math with DirectXMath.
 */

#ifndef _pieMatrix_h
#define _pieMatrix_h

#include "pieDef.h"
#include "MathCommon.h"
#include <cmath>

/*
 * Floating-point 3x4 matrix structure (rotation + translation)
 * Layout compatible with DirectXMath for easy conversion.
 * 
 * | a  b  c  0 |   Row 0: X axis
 * | d  e  f  0 |   Row 1: Y axis  
 * | g  h  i  0 |   Row 2: Z axis
 * | j  k  l  1 |   Row 3: Translation
 */
struct FMATRIX
{
    float a, b, c;    // Row 0 (X axis)
    float d, e, f;    // Row 1 (Y axis)
    float g, h, i;    // Row 2 (Z axis)
    float j, k, l;    // Row 3 (Translation)
};

// Global matrix pointer
extern FMATRIX* psMatrix;

//*************************************************************************
// Trigonometry - using std::sin/std::cos
// Input: Legacy angle (65536 = 360 degrees)
// Output: Floating-point result [-1, 1]
//*************************************************************************

#define SIN(X) Neuron::Math::SinF(X)
#define COS(X) Neuron::Math::CosF(X)

//*************************************************************************
// Matrix operation macros - now use floating-point
//*************************************************************************

// Set translation directly
#define pie_MATTRANS(X,Y,Z) { \
    psMatrix->j = static_cast<float>(X); \
    psMatrix->k = static_cast<float>(Y); \
    psMatrix->l = static_cast<float>(Z); \
}

// Setup for projection (declares local variables)
#define pie_SETUP_ROTATE_PROJECT \
    float _ivx, _ivy, _ivz, _perspX, _perspY

// Rotate and project to screen coordinates
#define pie_ROTATE_PROJECT(x,y,z,xs,ys) { \
    _ivx = (x) * psMatrix->a + (y) * psMatrix->d + (z) * psMatrix->g + psMatrix->j; \
    _ivy = (x) * psMatrix->b + (y) * psMatrix->e + (z) * psMatrix->h + psMatrix->k; \
    _ivz = (x) * psMatrix->c + (y) * psMatrix->f + (z) * psMatrix->i + psMatrix->l; \
    _perspX = static_cast<float>(1 << rendSurface.xpshift); \
    _perspY = static_cast<float>(1 << rendSurface.ypshift); \
    if (_ivz > 1.0f) { \
        (xs) = rendSurface.xcentre + static_cast<int32>(_ivx * _perspX / _ivz); \
        (ys) = rendSurface.ycentre - static_cast<int32>(_ivy * _perspY / _ivz); \
    } else { \
        (xs) = LONG_WAY; \
        (ys) = LONG_WAY; \
    } \
}

// Rotate and translate (output as int32)
#define pie_ROTATE_TRANSLATE(x,y,z,xs,ys,zs) { \
    xs = static_cast<int32>((x) * psMatrix->a + (y) * psMatrix->d + (z) * psMatrix->g + psMatrix->j); \
    ys = static_cast<int32>((x) * psMatrix->b + (y) * psMatrix->e + (z) * psMatrix->h + psMatrix->k); \
    zs = static_cast<int32>((x) * psMatrix->c + (y) * psMatrix->f + (z) * psMatrix->i + psMatrix->l); \
}

// Apply translation in object space
#define pie_TRANSLATE(x, y, z) { \
    psMatrix->j += (x) * psMatrix->a + (y) * psMatrix->d + (z) * psMatrix->g; \
    psMatrix->k += (x) * psMatrix->b + (y) * psMatrix->e + (z) * psMatrix->h; \
    psMatrix->l += (x) * psMatrix->c + (y) * psMatrix->f + (z) * psMatrix->i; \
}

// Check if polygon is clockwise (backface culling)
#define pie_CLOCKWISE(x0,y0,x1,y1,x2,y2) \
    ((((y1)-(y0)) * ((x2)-(x1))) <= (((x1)-(x0)) * ((y2)-(y1))))

//*************************************************************************
// Matrix Functions
//*************************************************************************

extern void pie_MatInit(void);
extern void pie_MatReset(void);
extern void pie_MatBegin(void);
extern void pie_MatEnd(void);
extern void pie_MatRotX(int x);
extern void pie_MatRotY(int y);
extern void pie_MatRotZ(int z);
extern int32 pie_RotProj(iVector* v3d, iPoint* v2d);

//*************************************************************************
// Vector Functions
//*************************************************************************

extern void pie_VectorNormalise(iVector* v);
extern void pie_SurfaceNormal(iVector* p1, iVector* p2, iVector* p3, iVector* v);
extern void pie_SetGeometricOffset(int x, int y);
extern BOOL pie_PieClockwise(PIEVERTEX* s);

//*************************************************************************
// Angle Conversion Helpers
//*************************************************************************

// Legacy angle (65536 = 360°) to radians
#define PIE_ANGLE_TO_RADIANS(angle) Neuron::Math::LegacyAngleToRadians(angle)
#define PIE_RADIANS_TO_ANGLE(rad)   Neuron::Math::RadiansToLegacyAngle(rad)

#endif
