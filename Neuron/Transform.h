/*
 * Transform.h - 3D Transform System
 *
 * Pure DirectXMath-based transform stack for rendering.
 * Replaces the legacy pieMatrix system.
 *
 * Usage:
 *   Transform::Push();
 *   Transform::RotateY(angle);
 *   Transform::Translate(x, y, z);
 *   auto matrix = Transform::GetMatrix();
 *   Transform::Pop();
 */
#pragma once

#include <DirectXMath.h>
#include <cstdint>
#include <cmath>
#include "pieTypes.h"
#include "piedef.h"

using namespace DirectX;

namespace Transform
{
    constexpr int MaxStackDepth = 8;

    //=========================================================================
    // Initialization
    //=========================================================================
    
    void Initialize();
    void Shutdown();
    
    //=========================================================================
    // Stack Operations
    //=========================================================================
    
    // Push current matrix onto stack (save state)
    void Push();
    
    // Pop matrix from stack (restore state)
    void Pop();
    
    // Reset stack to identity
    void Reset();
    
    //=========================================================================
    // Transform Operations
    // Legacy angles: 65536 = 360 degrees
    // Radian overloads available for direct std:: function compatibility
    //=========================================================================
    
    // Rotate around X axis (pitch) - legacy angle format
    void RotateX(int32_t angle);
    
    // Rotate around Y axis (yaw) - legacy angle format
    void RotateY(int32_t angle);
    
    // Rotate around Z axis (roll) - legacy angle format
    void RotateZ(int32_t angle);
    
    // Rotate using radians directly (for std:: function compatibility)
    void RotateXRadians(float radians);
    void RotateYRadians(float radians);
    void RotateZRadians(float radians);
    
    // Translate in object space
    void Translate(int32_t x, int32_t y, int32_t z);
    void Translate(float x, float y, float z);
    
    // Set translation directly (world space)
    void SetTranslation(int32_t x, int32_t y, int32_t z);
    void SetTranslation(float x, float y, float z);
    
    // Scale the rotation part of the matrix
    void Scale(float factor);
    
    //=========================================================================
    // Projection
    //=========================================================================
    
    // Set screen center for projection
    void SetScreenCenter(int32_t x, int32_t y);
    
    // Transform 3D point to 2D screen coordinates
    // Returns Z depth for sorting
    int32_t Project(const iVector* v3d, iPoint* v2d);
    
    // Transform and project inline (for macros)
    void TransformPoint(float x, float y, float z, float& outX, float& outY, float& outZ);
    
    //=========================================================================
    // Matrix Access
    //=========================================================================
    
    // Get current matrix as XMMATRIX
    XMMATRIX GetMatrix();
    
    // Get current matrix as XMFLOAT4X4
    const XMFLOAT4X4& GetMatrixF();
    
    // Get pointer to current matrix storage (for direct access)
    XMFLOAT4X4* GetMatrixPtr();
    
    // Set current matrix
    void SetMatrix(FXMMATRIX matrix);
    void SetMatrix(const XMFLOAT4X4& matrix);
    
    //=========================================================================
    // Vector Operations
    //=========================================================================
    
    // Normalize a vector (output scaled by 1000 for integer precision)
    void NormalizeVector(iVector* v);
    
    // Calculate surface normal from 3 points
    void SurfaceNormal(const iVector* p1, const iVector* p2, const iVector* p3, iVector* normal);
    
    //=========================================================================
    // Angle Conversion
    //=========================================================================
    
    // Legacy angle (65536 = 360°) to radians
    inline float AngleToRadians(int32_t angle)
    {
        return (static_cast<float>(angle) / 65536.0f) * XM_2PI;
    }
    
    // Radians to legacy angle
    inline int32_t RadiansToAngle(float radians)
    {
        return static_cast<int32_t>((radians / XM_2PI) * 65536.0f);
    }
    
    // Degrees (0-360) to radians
    inline float DegreesToRadians(float degrees)
    {
        return degrees * (XM_PI / 180.0f);
    }
    
    // Radians to degrees (0-360)
    inline float RadiansToDegrees(float radians)
    {
        return radians * (180.0f / XM_PI);
    }
}

//=============================================================================
// Legacy Compatibility Macros
// These will be removed once all code is migrated
//=============================================================================

// Matrix type alias
using Matrix = XMFLOAT4X4;

// Global matrix pointer (points to current matrix in stack)
extern XMFLOAT4X4* g_pCurrentMatrix;

// Shorthand for current matrix access
#define psMatrix g_pCurrentMatrix

//=============================================================================
// Trig Macros
//=============================================================================

// Legacy angle format (65536 = 360 degrees) - converts to radians internally
#define SIN(X) std::sin(Transform::AngleToRadians(X))
#define COS(X) std::cos(Transform::AngleToRadians(X))

// Degree-based trig (0-360 degrees) - use instead of SIN(DEG(x))
#define SINd(d) std::sin(Transform::DegreesToRadians(static_cast<float>(d)))
#define COSd(d) std::cos(Transform::DegreesToRadians(static_cast<float>(d)))
#define TANd(d) std::tan(Transform::DegreesToRadians(static_cast<float>(d)))

// Radian-based trig (preferred for new code)
#define SINr(r) std::sin(r)
#define COSr(r) std::cos(r)
#define TANr(r) std::tan(r)


//=============================================================================
// Legacy function mappings
//=============================================================================
#define pie_MatInit()           Transform::Initialize()
#define pie_MatReset()          Transform::Reset()
#define pie_MatBegin()          Transform::Push()
#define pie_MatEnd()            Transform::Pop()

// Rotation - legacy angle format (65536 = 360 degrees)
#define pie_MatRotX(a)          Transform::RotateX(a)
#define pie_MatRotY(a)          Transform::RotateY(a)
#define pie_MatRotZ(a)          Transform::RotateZ(a)

// Rotation - radian format (for direct std:: function compatibility)
#define pie_MatRotXr(r)         Transform::RotateXRadians(r)
#define pie_MatRotYr(r)         Transform::RotateYRadians(r)
#define pie_MatRotZr(r)         Transform::RotateZRadians(r)

// Rotation - degree format (0-360) - use instead of pie_MatRotX(DEG(x))
#define pie_MatRotXd(d)         Transform::RotateXRadians(Transform::DegreesToRadians(static_cast<float>(d)))
#define pie_MatRotYd(d)         Transform::RotateYRadians(Transform::DegreesToRadians(static_cast<float>(d)))
#define pie_MatRotZd(d)         Transform::RotateZRadians(Transform::DegreesToRadians(static_cast<float>(d)))

#define pie_SetGeometricOffset(x, y) Transform::SetScreenCenter(x, y)
#define pie_RotProj(v3d, v2d)   Transform::Project(v3d, v2d)
#define pie_VectorNormalise(v)  Transform::NormalizeVector(v)
#define pie_SurfaceNormal(p1, p2, p3, n) Transform::SurfaceNormal(p1, p2, p3, n)

// Matrix operation macros
#define pie_MATTRANS(X, Y, Z) Transform::SetTranslation(X, Y, Z)

#define pie_TRANSLATE(x, y, z) { \
    g_pCurrentMatrix->_41 += (x) * g_pCurrentMatrix->_11 + (y) * g_pCurrentMatrix->_21 + (z) * g_pCurrentMatrix->_31; \
    g_pCurrentMatrix->_42 += (x) * g_pCurrentMatrix->_12 + (y) * g_pCurrentMatrix->_22 + (z) * g_pCurrentMatrix->_32; \
    g_pCurrentMatrix->_43 += (x) * g_pCurrentMatrix->_13 + (y) * g_pCurrentMatrix->_23 + (z) * g_pCurrentMatrix->_33; \
}

// Projection setup and execution
#define pie_SETUP_ROTATE_PROJECT \
    XMVECTOR _pt, _tr; float _rx, _ry, _rz

#define pie_ROTATE_PROJECT(x, y, z, xs, ys) { \
    Transform::TransformPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), _rx, _ry, _rz); \
    if (_rz > 1.0f) { \
        float _perspX = static_cast<float>(1 << rendSurface.xpshift); \
        float _perspY = static_cast<float>(1 << rendSurface.ypshift); \
        (xs) = rendSurface.xcentre + static_cast<int32>(_rx * _perspX / _rz); \
        (ys) = rendSurface.ycentre - static_cast<int32>(_ry * _perspY / _rz); \
    } else { \
        (xs) = LONG_WAY; \
        (ys) = LONG_WAY; \
    } \
}

#define pie_ROTATE_TRANSLATE(x, y, z, xs, ys, zs) { \
    float _ox, _oy, _oz; \
    Transform::TransformPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), _ox, _oy, _oz); \
    xs = static_cast<int32>(_ox); \
    ys = static_cast<int32>(_oy); \
    zs = static_cast<int32>(_oz); \
}

// Backface culling
#define pie_CLOCKWISE(x0, y0, x1, y1, x2, y2) \
    ((((y1)-(y0)) * ((x2)-(x1))) <= (((x1)-(x0)) * ((y2)-(y1))))
