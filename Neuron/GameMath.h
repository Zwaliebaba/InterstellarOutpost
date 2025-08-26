#pragma once

#include <DirectXCollision.h>
#include <DirectXMath.h>
#include "MathCommon.h"

using namespace DirectX;

namespace Neuron::Math
{
  inline XMVECTOR XM_CALLCONV Set(float _x, float _y, float _z) { return XMVectorSet(_x, _y, _z, 0.0f); }
  inline XMVECTOR XM_CALLCONV Normalize(const XMVECTOR _v) { return XMVector3Normalize(_v); }
  inline XMVECTOR XM_CALLCONV Cross(const XMVECTOR _v1, const XMVECTOR _v2) { return XMVector3Cross(_v1, _v2); }

  inline float XM_CALLCONV Length(const XMVECTOR _v) { return XMVectorGetX(XMVector2Length(_v)); }
  inline float XM_CALLCONV LengthSquare(const XMVECTOR _v) { return XMVectorGetX(XMVector2LengthSq(_v)); }

  inline bool XM_CALLCONV operator==(const XMVECTOR _v1, const XMVECTORF32 _v2)
  {
    return XMVector4EqualInt(XMVectorEqual(_v1, _v2), XMVectorTrueInt());
  }

  inline XMMATRIX XM_CALLCONV Invert(const XMMATRIX _m) noexcept { return XMMatrixInverse(nullptr, _m); }

  namespace Vector3
  {
    static constexpr XMVECTORF32 ZERO = {};
  }}

using namespace Neuron::Math;
