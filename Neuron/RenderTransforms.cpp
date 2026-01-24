#include "pch.h"
#include "RenderTransforms.h"
#include "IRenderBackend.h"
#include "rendMode.h"
#include "piedef.h"

//=============================================================================
// Internal Matrix Stack (replaces SDMATRIX aMatrixStack)
//=============================================================================

static XMFLOAT4X4 g_matrixStack[RenderTransforms::MaxStackDepth];
static int32_t g_matrixIndex = 0;

//=============================================================================
// RenderTransforms Implementation
//=============================================================================

void RenderTransforms::Reset()
{
  m_stackDepth = 0;
  g_matrixIndex = 0;
  m_offsetX = 0;
  m_offsetY = 0;

  // Initialize all stack entries to identity
  for (int i = 0; i < MaxStackDepth; i++) XMStoreFloat4x4(&g_matrixStack[i], XMMatrixIdentity());

  XMStoreFloat4x4(&m_viewMatrix, XMMatrixIdentity());
  XMStoreFloat4x4(&m_projMatrix, XMMatrixIdentity());
}

void RenderTransforms::ResetStack()
{
  m_stackDepth = 0;
  g_matrixIndex = 0;
  XMStoreFloat4x4(&g_matrixStack[0], XMMatrixIdentity());
}

void RenderTransforms::PushMatrix()
{
  if (g_matrixIndex < MaxStackDepth - 1)
  {
    g_matrixStack[g_matrixIndex + 1] = g_matrixStack[g_matrixIndex];
    g_matrixIndex++;
    m_stackDepth++;
  }
}

void RenderTransforms::PopMatrix()
{
  if (g_matrixIndex > 0)
  {
    g_matrixIndex--;
    m_stackDepth--;
  }
}

//=============================================================================
// Transform Operations
//=============================================================================

void RenderTransforms::Translate(int32_t x, int32_t y, int32_t z)
{
  // Load current matrix
  XMMATRIX current = XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]);

  // Create translation matrix and multiply
  XMMATRIX translation = XMMatrixTranslation(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));

  // Apply translation (post-multiply for consistency with legacy behavior)
  XMMATRIX result = XMMatrixMultiply(current, translation);
  XMStoreFloat4x4(&g_matrixStack[g_matrixIndex], result);
}

void RenderTransforms::Translate(float x, float y, float z)
{
  XMMATRIX current = XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]);
  XMMATRIX translation = XMMatrixTranslation(x, y, z);
  XMMATRIX result = XMMatrixMultiply(current, translation);
  XMStoreFloat4x4(&g_matrixStack[g_matrixIndex], result);
}

void RenderTransforms::RotateX(int32_t angle)
{
  if (angle == 0) return;

  float radians = LegacyAngleToRadians(angle);
  XMMATRIX current = XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]);
  XMMATRIX rotation = XMMatrixRotationX(radians);
  XMMATRIX result = XMMatrixMultiply(rotation, current);
  XMStoreFloat4x4(&g_matrixStack[g_matrixIndex], result);
}

void RenderTransforms::RotateY(int32_t angle)
{
  if (angle == 0) return;

  float radians = LegacyAngleToRadians(angle);
  XMMATRIX current = XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]);
  XMMATRIX rotation = XMMatrixRotationY(radians);
  XMMATRIX result = XMMatrixMultiply(rotation, current);
  XMStoreFloat4x4(&g_matrixStack[g_matrixIndex], result);
}

void RenderTransforms::RotateZ(int32_t angle)
{
  if (angle == 0) return;

  float radians = LegacyAngleToRadians(angle);
  XMMATRIX current = XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]);
  XMMATRIX rotation = XMMatrixRotationZ(radians);
  XMMATRIX result = XMMatrixMultiply(rotation, current);
  XMStoreFloat4x4(&g_matrixStack[g_matrixIndex], result);
}

void RenderTransforms::SetTranslation(int32_t x, int32_t y, int32_t z)
{
  // Set translation component directly (used by pie_MATTRANS)
  g_matrixStack[g_matrixIndex]._41 = static_cast<float>(x);
  g_matrixStack[g_matrixIndex]._42 = static_cast<float>(y);
  g_matrixStack[g_matrixIndex]._43 = static_cast<float>(z);
}

//=============================================================================
// Projection
//=============================================================================

int32_t RenderTransforms::RotateProject(const iVector *v3d, iPoint *v2d)
{
  // Transform point by current matrix
  XMMATRIX mat = XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]);
  XMVECTOR point = XMVectorSet(static_cast<float>(v3d->x), static_cast<float>(v3d->y), static_cast<float>(v3d->z), 1.0f);

  XMVECTOR transformed = XMVector3Transform(point, mat);

  float x = XMVectorGetX(transformed);
  float y = XMVectorGetY(transformed);
  float z = XMVectorGetZ(transformed);

  // Depth value for sorting (scaled for compatibility with old system)
  int32_t zz = static_cast<int32_t>(z / 4.0f);

  // Perspective projection
  float perspX = static_cast<float>(1 << rendSurface.xpshift);
  float perspY = static_cast<float>(1 << rendSurface.ypshift);

  if (z <= 1.0f || zz < MIN_STRETCHED_Z)
  {
    v2d->x = LONG_WAY;
    v2d->y = LONG_WAY;
  }
  else
  {
    v2d->x = m_offsetX + static_cast<int32_t>(x * perspX / z);
    v2d->y = m_offsetY - static_cast<int32_t>(y * perspY / z);
  }

  return zz;
}

void RenderTransforms::SetGeometricOffset(int32_t x, int32_t y)
{
  m_offsetX = x;
  m_offsetY = y;
  rendSurface.xcentre = x;
  rendSurface.ycentre = y;
}

//=============================================================================
// Modern API - Direct XMMATRIX Access
//=============================================================================

XMFLOAT4X4 RenderTransforms::GetCurrentMatrix() const { return g_matrixStack[g_matrixIndex]; }

XMMATRIX XM_CALLCONV RenderTransforms::GetCurrentMatrixAligned() const { return XMLoadFloat4x4(&g_matrixStack[g_matrixIndex]); }

void RenderTransforms::SetCurrentMatrix(const XMFLOAT4X4 &matrix) { g_matrixStack[g_matrixIndex] = matrix; }

void XM_CALLCONV RenderTransforms::SetCurrentMatrix(FXMMATRIX matrix) { XMStoreFloat4x4(&g_matrixStack[g_matrixIndex], matrix); }

void RenderTransforms::ApplyToBackend(IRenderBackend *backend)
{
  if (!backend) return;

  backend->SetWorldMatrix(g_matrixStack[g_matrixIndex]);
  backend->SetViewMatrix(m_viewMatrix);
  backend->SetProjectionMatrix(m_projMatrix);
}

//=============================================================================
// View/Projection Setup
//=============================================================================

void RenderTransforms::SetViewLookAt(float eyeX, float eyeY, float eyeZ, float targetX, float targetY, float targetZ, float upX, float upY, float upZ)
{
  XMVECTOR eye = XMVectorSet(eyeX, eyeY, eyeZ, 0.0f);
  XMVECTOR target = XMVectorSet(targetX, targetY, targetZ, 0.0f);
  XMVECTOR up = XMVectorSet(upX, upY, upZ, 0.0f);

  XMMATRIX viewMatrix = XMMatrixLookAtLH(eye, target, up);
  XMStoreFloat4x4(&m_viewMatrix, viewMatrix);
}

void RenderTransforms::SetPerspective(float fovY, float aspect, float nearZ, float farZ)
{
  XMMATRIX projMatrix = XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ);
  XMStoreFloat4x4(&m_projMatrix, projMatrix);
}

//=============================================================================
// Legacy Compatibility - These expose the internal state for pieMatrix.cpp
//=============================================================================

// Expose internal matrix for legacy code that needs direct SDMATRIX access
namespace RenderTransformsInternal
{
  XMFLOAT4X4 *GetMatrixStack() { return g_matrixStack; }
  int32_t *GetMatrixIndex() { return &g_matrixIndex; }

  void EnsureInitialized()
  {
    /* No longer needed - sin/cos use std::sin/cos */
  }
}