/*
 * RenderTransforms.cpp
 *
 * Implementation of modern transform stack.
 * Wraps legacy pieMatrix functions during transition.
 */
#include "pch.h"

// Include legacy matrix system FIRST (before RenderTransforms.h)
#include "piedef.h"
#include "pieMatrix.h"
#include "rendMode.h"

#include "RenderTransforms.h"

//=============================================================================
// Matrix Stack Operations
//=============================================================================

void RenderTransforms::Reset()
{
    m_stackDepth = 0;
    m_offsetX = 0;
    m_offsetY = 0;
    m_viewMatrix = Matrix4x4::Identity();
    m_projMatrix = Matrix4x4::Identity();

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
// Modern API
//=============================================================================

Matrix4x4 RenderTransforms::GetCurrentMatrix() const
{
    // Convert legacy SDMATRIX to Matrix4x4
    // Legacy format: 3x3 rotation (a-i) + translation (j,k,l) in fixed-point
    Matrix4x4 mat = Matrix4x4::Identity();

    if (psMatrix)
    {
        const float scale = 1.0f / static_cast<float>(FP12_MULT_VAL);

        // Row 0
        mat.m[0][0] = psMatrix->a * scale;
        mat.m[0][1] = psMatrix->b * scale;
        mat.m[0][2] = psMatrix->c * scale;
        mat.m[0][3] = 0.0f;

        // Row 1
        mat.m[1][0] = psMatrix->d * scale;
        mat.m[1][1] = psMatrix->e * scale;
        mat.m[1][2] = psMatrix->f * scale;
        mat.m[1][3] = 0.0f;

        // Row 2
        mat.m[2][0] = psMatrix->g * scale;
        mat.m[2][1] = psMatrix->h * scale;
        mat.m[2][2] = psMatrix->i * scale;
        mat.m[2][3] = 0.0f;

        // Row 3 (translation)
        mat.m[3][0] = psMatrix->j * scale;
        mat.m[3][1] = psMatrix->k * scale;
        mat.m[3][2] = psMatrix->l * scale;
        mat.m[3][3] = 1.0f;
    }

    return mat;
}

void RenderTransforms::SetCurrentMatrix(const Matrix4x4& matrix)
{
    // Convert Matrix4x4 to legacy SDMATRIX
    if (psMatrix)
    {
        const float scale = static_cast<float>(FP12_MULT_VAL);

        psMatrix->a = static_cast<int32_t>(matrix.m[0][0] * scale);
        psMatrix->b = static_cast<int32_t>(matrix.m[0][1] * scale);
        psMatrix->c = static_cast<int32_t>(matrix.m[0][2] * scale);

        psMatrix->d = static_cast<int32_t>(matrix.m[1][0] * scale);
        psMatrix->e = static_cast<int32_t>(matrix.m[1][1] * scale);
        psMatrix->f = static_cast<int32_t>(matrix.m[1][2] * scale);

        psMatrix->g = static_cast<int32_t>(matrix.m[2][0] * scale);
        psMatrix->h = static_cast<int32_t>(matrix.m[2][1] * scale);
        psMatrix->i = static_cast<int32_t>(matrix.m[2][2] * scale);

        psMatrix->j = static_cast<int32_t>(matrix.m[3][0] * scale);
        psMatrix->k = static_cast<int32_t>(matrix.m[3][1] * scale);
        psMatrix->l = static_cast<int32_t>(matrix.m[3][2] * scale);
    }
}

void RenderTransforms::ApplyToBackend(IRenderBackend* backend)
{
    if (!backend)
        return;

    // Apply world matrix
    Matrix4x4 worldMatrix = GetCurrentMatrix();
    backend->SetWorldMatrix(worldMatrix);

    // Apply view and projection
    backend->SetViewMatrix(m_viewMatrix);
    backend->SetProjectionMatrix(m_projMatrix);
}

//=============================================================================
// View/Projection Setup
//=============================================================================

void RenderTransforms::SetViewLookAt(float eyeX, float eyeY, float eyeZ,
                                     float targetX, float targetY, float targetZ,
                                     float upX, float upY, float upZ)
{
    // Calculate view matrix manually (D3DXMatrixLookAtLH equivalent)
    // This is a simplified implementation

    // Forward vector (normalized)
    float fwdX = targetX - eyeX;
    float fwdY = targetY - eyeY;
    float fwdZ = targetZ - eyeZ;
    float fwdLen = sqrtf(fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ);
    if (fwdLen > 0.0001f)
    {
        fwdX /= fwdLen;
        fwdY /= fwdLen;
        fwdZ /= fwdLen;
    }

    // Right vector = up cross forward (normalized)
    float rightX = upY * fwdZ - upZ * fwdY;
    float rightY = upZ * fwdX - upX * fwdZ;
    float rightZ = upX * fwdY - upY * fwdX;
    float rightLen = sqrtf(rightX * rightX + rightY * rightY + rightZ * rightZ);
    if (rightLen > 0.0001f)
    {
        rightX /= rightLen;
        rightY /= rightLen;
        rightZ /= rightLen;
    }

    // Recalculate up = forward cross right
    float newUpX = fwdY * rightZ - fwdZ * rightY;
    float newUpY = fwdZ * rightX - fwdX * rightZ;
    float newUpZ = fwdX * rightY - fwdY * rightX;

    // Build view matrix (row-major, left-handed)
    m_viewMatrix.m[0][0] = rightX;
    m_viewMatrix.m[0][1] = newUpX;
    m_viewMatrix.m[0][2] = fwdX;
    m_viewMatrix.m[0][3] = 0.0f;

    m_viewMatrix.m[1][0] = rightY;
    m_viewMatrix.m[1][1] = newUpY;
    m_viewMatrix.m[1][2] = fwdY;
    m_viewMatrix.m[1][3] = 0.0f;

    m_viewMatrix.m[2][0] = rightZ;
    m_viewMatrix.m[2][1] = newUpZ;
    m_viewMatrix.m[2][2] = fwdZ;
    m_viewMatrix.m[2][3] = 0.0f;

    m_viewMatrix.m[3][0] = -(rightX * eyeX + rightY * eyeY + rightZ * eyeZ);
    m_viewMatrix.m[3][1] = -(newUpX * eyeX + newUpY * eyeY + newUpZ * eyeZ);
    m_viewMatrix.m[3][2] = -(fwdX * eyeX + fwdY * eyeY + fwdZ * eyeZ);
    m_viewMatrix.m[3][3] = 1.0f;
}

void RenderTransforms::SetPerspective(float fovY, float aspect, float nearZ, float farZ)
{
    // Build perspective projection matrix (D3DXMatrixPerspectiveFovLH equivalent)
    float yScale = 1.0f / tanf(fovY * 0.5f);
    float xScale = yScale / aspect;

    m_projMatrix = Matrix4x4::Identity();
    m_projMatrix.m[0][0] = xScale;
    m_projMatrix.m[1][1] = yScale;
    m_projMatrix.m[2][2] = farZ / (farZ - nearZ);
    m_projMatrix.m[2][3] = 1.0f;
    m_projMatrix.m[3][2] = -nearZ * farZ / (farZ - nearZ);
    m_projMatrix.m[3][3] = 0.0f;
}
