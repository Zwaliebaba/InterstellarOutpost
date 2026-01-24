/*
 * RenderTransforms.cpp
 *
 * Implementation of modern transform stack.
 * Uses DirectXMath for all matrix operations.
 * Wraps legacy pieMatrix functions during transition.
 */
#include "pch.h"

// Include legacy matrix system FIRST (before RenderTransforms.h)
#include "piedef.h"
#include "pieMatrix.h"
#include "rendMode.h"

#include "RenderTransforms.h"
#include "IRenderBackend.h"

//=============================================================================
// Matrix Stack Operations
//=============================================================================

void RenderTransforms::Reset()
{
    m_stackDepth = 0;
    m_offsetX = 0;
    m_offsetY = 0;
    XMStoreFloat4x4(&m_viewMatrix, XMMatrixIdentity());
    XMStoreFloat4x4(&m_projMatrix, XMMatrixIdentity());

    // Reset legacy system - use pie_MatInit which is the public initializer
    pie_MatInit();
}

void RenderTransforms::ResetStack()
{
    m_stackDepth = 0;
    // Push then pop to reset to base state
    // pie_MatReset is static, so we use MatInit
    pie_MatInit();
}

void RenderTransforms::PushMatrix()
{
    if (m_stackDepth < MaxStackDepth - 1)
    {
        m_stackDepth++;
        pie_MatBegin();
    }
}

void RenderTransforms::PopMatrix()
{
    if (m_stackDepth > 0)
    {
        m_stackDepth--;
        pie_MatEnd();
    }
}

//=============================================================================
// Transform Operations
//=============================================================================

void RenderTransforms::Translate(int32_t x, int32_t y, int32_t z)
{
    // Use legacy macro which modifies psMatrix directly
    pie_TRANSLATE(x, y, z);
}

void RenderTransforms::Translate(float x, float y, float z)
{
    // Convert float to integer for legacy system
    Translate(static_cast<int32_t>(x), static_cast<int32_t>(y), static_cast<int32_t>(z));
}

void RenderTransforms::RotateX(int32_t angle)
{
    pie_MatRotX(angle);
}

void RenderTransforms::RotateY(int32_t angle)
{
    pie_MatRotY(angle);
}

void RenderTransforms::RotateZ(int32_t angle)
{
    pie_MatRotZ(angle);
}

void RenderTransforms::SetTranslation(int32_t x, int32_t y, int32_t z)
{
    pie_MATTRANS(x, y, z);
}

//=============================================================================
// Projection
//=============================================================================

int32_t RenderTransforms::RotateProject(const iVector* v3d, iPoint* v2d)
{
    return pie_RotProj(const_cast<iVector*>(v3d), v2d);
}

void RenderTransforms::SetGeometricOffset(int32_t x, int32_t y)
{
    m_offsetX = x;
    m_offsetY = y;
    pie_SetGeometricOffset(x, y);
}

//=============================================================================
// Modern API - DirectXMath Implementation
//=============================================================================

XMFLOAT4X4 RenderTransforms::GetCurrentMatrix() const
{
    // Convert legacy SDMATRIX to XMFLOAT4X4
    // Legacy format: 3x3 rotation (a-i) + translation (j,k,l) in fixed-point
    XMFLOAT4X4 mat;
    XMStoreFloat4x4(&mat, XMMatrixIdentity());

    if (psMatrix)
    {
        const float scale = 1.0f / static_cast<float>(FP12_MULT_VAL);

        // Row 0
        mat._11 = psMatrix->a * scale;
        mat._12 = psMatrix->b * scale;
        mat._13 = psMatrix->c * scale;
        mat._14 = 0.0f;

        // Row 1
        mat._21 = psMatrix->d * scale;
        mat._22 = psMatrix->e * scale;
        mat._23 = psMatrix->f * scale;
        mat._24 = 0.0f;

        // Row 2
        mat._31 = psMatrix->g * scale;
        mat._32 = psMatrix->h * scale;
        mat._33 = psMatrix->i * scale;
        mat._34 = 0.0f;

        // Row 3 (translation)
        mat._41 = psMatrix->j * scale;
        mat._42 = psMatrix->k * scale;
        mat._43 = psMatrix->l * scale;
        mat._44 = 1.0f;
    }

    return mat;
}

XMMATRIX XM_CALLCONV RenderTransforms::GetCurrentMatrixAligned() const
{
    return XMLoadFloat4x4(&GetCurrentMatrix());
}

void RenderTransforms::SetCurrentMatrix(const XMFLOAT4X4& matrix)
{
    // Convert XMFLOAT4X4 to legacy SDMATRIX
    if (psMatrix)
    {
        const float scale = static_cast<float>(FP12_MULT_VAL);

        psMatrix->a = static_cast<int32_t>(matrix._11 * scale);
        psMatrix->b = static_cast<int32_t>(matrix._12 * scale);
        psMatrix->c = static_cast<int32_t>(matrix._13 * scale);

        psMatrix->d = static_cast<int32_t>(matrix._21 * scale);
        psMatrix->e = static_cast<int32_t>(matrix._22 * scale);
        psMatrix->f = static_cast<int32_t>(matrix._23 * scale);

        psMatrix->g = static_cast<int32_t>(matrix._31 * scale);
        psMatrix->h = static_cast<int32_t>(matrix._32 * scale);
        psMatrix->i = static_cast<int32_t>(matrix._33 * scale);

        psMatrix->j = static_cast<int32_t>(matrix._41 * scale);
        psMatrix->k = static_cast<int32_t>(matrix._42 * scale);
        psMatrix->l = static_cast<int32_t>(matrix._43 * scale);
    }
}

void XM_CALLCONV RenderTransforms::SetCurrentMatrix(FXMMATRIX matrix)
{
    XMFLOAT4X4 mat;
    XMStoreFloat4x4(&mat, matrix);
    SetCurrentMatrix(mat);
}

void RenderTransforms::ApplyToBackend(IRenderBackend* backend)
{
    if (!backend)
        return;

    // Apply world matrix
    XMFLOAT4X4 worldMatrix = GetCurrentMatrix();
    backend->SetWorldMatrix(worldMatrix);

    // Apply view and projection
    backend->SetViewMatrix(m_viewMatrix);
    backend->SetProjectionMatrix(m_projMatrix);
}

//=============================================================================
// View/Projection Setup - Using DirectXMath
//=============================================================================

void RenderTransforms::SetViewLookAt(float eyeX, float eyeY, float eyeZ,
                                     float targetX, float targetY, float targetZ,
                                     float upX, float upY, float upZ)
{
    // Use DirectXMath XMMatrixLookAtLH for proper left-handed view matrix
    XMVECTOR eye = XMVectorSet(eyeX, eyeY, eyeZ, 0.0f);
    XMVECTOR target = XMVectorSet(targetX, targetY, targetZ, 0.0f);
    XMVECTOR up = XMVectorSet(upX, upY, upZ, 0.0f);

    XMMATRIX viewMatrix = XMMatrixLookAtLH(eye, target, up);
    XMStoreFloat4x4(&m_viewMatrix, viewMatrix);
}

void RenderTransforms::SetPerspective(float fovY, float aspect, float nearZ, float farZ)
{
    // Use DirectXMath XMMatrixPerspectiveFovLH for proper left-handed projection
    XMMATRIX projMatrix = XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ);
    XMStoreFloat4x4(&m_projMatrix, projMatrix);
}
