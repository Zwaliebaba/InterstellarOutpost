/*
 * pieMatrix.h - Matrix and transform system
 *
 * Uses DirectXMath for all matrix operations.
 * 
 * Key types:
 *   Matrix     - DirectXMath-compatible 4x4 matrix (wraps XMFLOAT4X4)
 *   psMatrix   - Pointer to current matrix in stack
 * 
 * Angle format: 65536 = 360 degrees
 * SIN/COS: Return float [-1, 1]
 */

#ifndef _pieMatrix_h
#define _pieMatrix_h

#include "pieDef.h"

using namespace DirectX;

/*
 * Matrix - 4x4 transform matrix (DirectXMath compatible)
 * 
 * Access patterns:
 *   m.xm._11, m.xm._12  - XMFLOAT4X4 style
 *   m.m[row][col]       - Array style
 * - Array access: m.m[row][col]
 * - Conversion to/from XMMATRIX
 * 
 * Layout (row-major):
 * | _11 _12 _13 _14 |   Row 0: X axis
 * | _21 _22 _23 _24 |   Row 1: Y axis  
 * | _31 _32 _33 _34 |   Row 2: Z axis
 * | _41 _42 _43 _44 |   Row 3: Translation
 */
union Matrix
{
    XMFLOAT4X4 xm;      // DirectXMath storage
    float m[4][4];      // Array access
    
    Matrix()
    {
        XMStoreFloat4x4(&xm, XMMatrixIdentity());
    }
    
    Matrix(const XMFLOAT4X4& other) : xm(other) {}
    
    Matrix(FXMMATRIX other)
    {
        XMStoreFloat4x4(&xm, other);
    }
    
    XMMATRIX IsXMMatrix() const
    {
        return XMLoadFloat4x4(&xm);
    }
    
    Matrix& operator=(FXMMATRIX other)
    {
        XMStoreFloat4x4(&xm, other);
        return *this;
    }
    
    Matrix& operator=(const XMFLOAT4X4& other)
    {
        xm = other;
        return *this;
    }
    
    void SetIdentity()
    {
        XMStoreFloat4x4(&xm, XMMatrixIdentity());
    }
};

// Legacy typedefs for backward compatibility
using GameMatrix = Matrix;
using FMATRIX = Matrix;

// Current matrix pointer (points into matrix stack)
extern Matrix* psMatrix;



// Current matrix pointer (points into matrix stack)
extern FMATRIX* psMatrix;

//*************************************************************************
// Trigonometry
// Input: Angle (65536 = 360 degrees)
// Output: float [-1, 1]
//*************************************************************************

#define SIN(X) Neuron::Math::SinF(X)
#define COS(X) Neuron::Math::CosF(X)

//*************************************************************************
// Matrix Operation Macros - Use XMFLOAT4X4 naming (_11, _12, etc.)
// 
// Matrix layout:
// | _11 _12 _13 _14 |   Row 0: X axis
// | _21 _22 _23 _24 |   Row 1: Y axis
// | _31 _32 _33 _34 |   Row 2: Z axis
// | _41 _42 _43 _44 |   Row 3: Translation (x=_41, y=_42, z=_43)
//*************************************************************************

// Set translation directly
#define pie_MATTRANS(X,Y,Z) { \
    psMatrix->xm._41 = static_cast<float>(X); \
    psMatrix->xm._42 = static_cast<float>(Y); \
    psMatrix->xm._43 = static_cast<float>(Z); \
}

// Setup for projection (declares local variables)
#define pie_SETUP_ROTATE_PROJECT \
    XMVECTOR _pt, _tr; float _rx, _ry, _rz, _perspX, _perspY

// Rotate and project to screen coordinates using DirectXMath
#define pie_ROTATE_PROJECT(x,y,z,xs,ys) { \
    _pt = XMVectorSet(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), 1.0f); \
    _tr = XMVector3Transform(_pt, psMatrix->IsXMMatrix()); \
    _rx = XMVectorGetX(_tr); _ry = XMVectorGetY(_tr); _rz = XMVectorGetZ(_tr); \
    _perspX = static_cast<float>(1 << rendSurface.xpshift); \
    _perspY = static_cast<float>(1 << rendSurface.ypshift); \
    if (_rz > 1.0f) { \
        (xs) = rendSurface.xcentre + static_cast<int32>(_rx * _perspX / _rz); \
        (ys) = rendSurface.ycentre - static_cast<int32>(_ry * _perspY / _rz); \
    } else { \
        (xs) = LONG_WAY; \
        (ys) = LONG_WAY; \
    } \
}

// Rotate and translate (output as int32) using DirectXMath
#define pie_ROTATE_TRANSLATE(x,y,z,xs,ys,zs) { \
    XMVECTOR _p = XMVectorSet(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), 1.0f); \
    XMVECTOR _t = XMVector3Transform(_p, psMatrix->IsXMMatrix()); \
    xs = static_cast<int32>(XMVectorGetX(_t)); \
    ys = static_cast<int32>(XMVectorGetY(_t)); \
    zs = static_cast<int32>(XMVectorGetZ(_t)); \
}

// Apply translation in object space
#define pie_TRANSLATE(x, y, z) { \
    psMatrix->xm._41 += (x) * psMatrix->xm._11 + (y) * psMatrix->xm._21 + (z) * psMatrix->xm._31; \
    psMatrix->xm._42 += (x) * psMatrix->xm._12 + (y) * psMatrix->xm._22 + (z) * psMatrix->xm._32; \
    psMatrix->xm._43 += (x) * psMatrix->xm._13 + (y) * psMatrix->xm._23 + (z) * psMatrix->xm._33; \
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

//*************************************************************************
// DirectXMath Helpers
//*************************************************************************

// Get current matrix as XMMATRIX
inline XMMATRIX pie_GetCurrentMatrix()
{
    return psMatrix->IsXMMatrix();
}

// Get current matrix as XMFLOAT4X4
inline const XMFLOAT4X4& pie_GetCurrentMatrixF()
{
    return psMatrix->xm;
}

// Set current matrix from XMMATRIX
inline void pie_SetCurrentMatrix(FXMMATRIX m)
{
    *psMatrix = m;
}

// Set current matrix from XMFLOAT4X4
inline void pie_SetCurrentMatrixF(const XMFLOAT4X4& m)
{
    psMatrix->xm = m;
}

#endif
