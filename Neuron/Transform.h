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
#include "MathCommon.h"
#include "pieTypes.h"
#include "piedef.h"

namespace Transform
{
    using DirectX::XMMATRIX;
    using DirectX::XMFLOAT4X4;
    using DirectX::FXMMATRIX;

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

    // Transform a model-space point and project to 2D screen coordinates.
    // outX/outY receive the screen X/Y; LONG_WAY is written if the point is
    // at or behind the near plane. Equivalent to the legacy
    // pie_ROTATE_PROJECT macro.
    void RotateProject(int32_t x, int32_t y, int32_t z, int32_t& outX, int32_t& outY);

    // Transform a model-space point without projection. outX/outY/outZ receive
    // the post-transform position truncated to int. Equivalent to the legacy
    // pie_ROTATE_TRANSLATE macro.
    void RotateTranslate(int32_t x, int32_t y, int32_t z, int32_t& outX, int32_t& outY, int32_t& outZ);
    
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
    
    // Legacy angle (65536 = 360 deg) to radians. Forwards to the canonical
    // implementation in MathCommon.h; kept here for source compatibility.
    inline float AngleToRadians(int32_t angle)
    {
        return Neuron::Math::LegacyAngleToRadians(angle);
    }

    inline int32_t RadiansToAngle(float radians)
    {
        return Neuron::Math::RadiansToLegacyAngle(radians);
    }

    inline float DegreesToRadians(float degrees)
    {
        return Neuron::Math::DegToRad(degrees);
    }

    inline float RadiansToDegrees(float radians)
    {
        return Neuron::Math::RadToDeg(radians);
    }
}

// Global matrix pointer (points to current matrix in stack)
extern DirectX::XMFLOAT4X4* g_pCurrentMatrix;
