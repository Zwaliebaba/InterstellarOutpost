#pragma once

/*
 * Camera.h - standard view/projection camera.
 *
 * A self-contained DirectXMath camera: a left-handed view matrix (eye /
 * look-at / up) and a left-handed perspective projection. It is the
 * view/projection source for native-DX12 mesh rendering.
 *
 * The legacy PIE/terrain path keeps its own Transform-stack modelview and
 * off-centre focal-length projection; each frame the world render path
 * publishes that view and projection into GetWorldCamera() so native-DX12
 * geometry can share the same scene.
 */

#include <DirectXMath.h>

class Camera
{
public:
  Camera();

  // View -- left-handed look-at. Stores eye/lookAt/up and rebuilds the view.
  void SetViewParams(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& lookAt,
                     const DirectX::XMFLOAT3& up);
  // View -- supply the matrix directly (eye/lookAt/up are left unchanged).
  void SetViewMatrix(DirectX::FXMMATRIX view);

  // Projection -- left-handed perspective. Stores the planes and rebuilds.
  void SetProjParams(float fovY, float aspect, float nearZ, float farZ);
  // Projection -- supply the matrix directly (near/far are left unchanged).
  void SetProjectionMatrix(DirectX::FXMMATRIX projection);

  DirectX::XMMATRIX View() const { return DirectX::XMLoadFloat4x4(&m_view); }
  DirectX::XMMATRIX Projection() const { return DirectX::XMLoadFloat4x4(&m_projection); }
  DirectX::XMMATRIX ViewProjection() const { return DirectX::XMMatrixMultiply(View(), Projection()); }

  const DirectX::XMFLOAT4X4& ViewF() const { return m_view; }
  const DirectX::XMFLOAT4X4& ProjectionF() const { return m_projection; }

  const DirectX::XMFLOAT3& Eye() const { return m_eye; }
  const DirectX::XMFLOAT3& LookAt() const { return m_lookAt; }
  const DirectX::XMFLOAT3& Up() const { return m_up; }
  float NearClip() const { return m_nearZ; }
  float FarClip() const { return m_farZ; }

private:
  DirectX::XMFLOAT4X4 m_view;
  DirectX::XMFLOAT4X4 m_projection;
  DirectX::XMFLOAT3   m_eye;
  DirectX::XMFLOAT3   m_lookAt;
  DirectX::XMFLOAT3   m_up;
  float               m_nearZ;
  float               m_farZ;
};

/*
 * The engine's world camera. The PIE/terrain render path (drawTiles)
 * publishes its per-frame view and projection here; native-DX12 geometry
 * reads it to render in the same scene.
 */
Camera& GetWorldCamera();
