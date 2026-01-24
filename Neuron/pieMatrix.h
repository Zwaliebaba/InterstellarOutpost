/*
 * pieMatrix.h - Legacy compatibility header
 *
 * This header forwards to Transform.h which provides the actual implementation.
 * Kept for backward compatibility during migration.
 * 
 * New code should include Transform.h directly.
 */

#ifndef _pieMatrix_h
#define _pieMatrix_h

#include "Transform.h"

// Legacy types that may still be referenced
using GameMatrix = XMFLOAT4X4;
using FMATRIX = XMFLOAT4X4;
using Matrix = XMFLOAT4X4;

// pie_PieClockwise declaration
extern BOOL pie_PieClockwise(PIEVERTEX* s);

// DirectXMath helpers
inline XMMATRIX pie_GetCurrentMatrix()
{
    return Transform::GetMatrix();
}

inline const XMFLOAT4X4& pie_GetCurrentMatrixF()
{
    return Transform::GetMatrixF();
}

inline void pie_SetCurrentMatrix(FXMMATRIX m)
{
    Transform::SetMatrix(m);
}

inline void pie_SetCurrentMatrixF(const XMFLOAT4X4& m)
{
    Transform::SetMatrix(m);
}

// Angle conversion
#define PIE_ANGLE_TO_RADIANS(angle) Transform::AngleToRadians(angle)
#define PIE_RADIANS_TO_ANGLE(rad)   Transform::RadiansToAngle(rad)

#endif
