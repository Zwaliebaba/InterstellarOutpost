/*
 * Camera.cpp - standard view/projection camera.
 */
#include "pch.h"
#include "Camera.h"

using namespace DirectX;

Camera::Camera()
  : m_eye(0.0f, 0.0f, 0.0f)
  , m_lookAt(0.0f, 0.0f, 1.0f)
  , m_up(0.0f, 1.0f, 0.0f)
  , m_nearZ(1.0f)
  , m_farZ(128000.0f)
{
  XMStoreFloat4x4(&m_view, XMMatrixIdentity());
  XMStoreFloat4x4(&m_projection, XMMatrixIdentity());
}

void Camera::SetViewParams(const XMFLOAT3& eye, const XMFLOAT3& lookAt, const XMFLOAT3& up)
{
  m_eye = eye;
  m_lookAt = lookAt;
  m_up = up;
  XMStoreFloat4x4(&m_view,
                  XMMatrixLookAtLH(XMLoadFloat3(&eye), XMLoadFloat3(&lookAt), XMLoadFloat3(&up)));
}

void Camera::SetViewMatrix(FXMMATRIX view)
{
  XMStoreFloat4x4(&m_view, view);
}

void Camera::SetProjParams(float fovY, float aspect, float nearZ, float farZ)
{
  m_nearZ = nearZ;
  m_farZ = farZ;
  XMStoreFloat4x4(&m_projection, XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ));
}

void Camera::SetProjectionMatrix(FXMMATRIX projection)
{
  XMStoreFloat4x4(&m_projection, projection);
}

Camera& GetWorldCamera()
{
  static Camera s_worldCamera;
  return s_worldCamera;
}
