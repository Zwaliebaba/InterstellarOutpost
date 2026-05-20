#pragma once

/*
 * GameMath.h -- canonical math API for new code.
 *
 * Includes DirectXMath and DirectXCollision and provides the engine's
 * scalar/bit utilities. New code (CMO render path, anything DirectXMath-
 * native) should include this header and use radians + XM* types.
 *
 * Legacy 65536-angle conversions, FRACT shims and iVector bridges live in
 * MathCommon.h, which includes this header.
 */

#include <DirectXCollision.h>
#include <DirectXMath.h>
#include <intrin.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

using namespace DirectX;

namespace Neuron::Math
{
  //===========================================================================
  // Scalar constants
  //===========================================================================

  constexpr float PI_F = 3.14159265358979323846f;
  constexpr float TWO_PI_F = 6.28318530717958647692f;
  constexpr float HALF_PI_F = 1.57079632679489661923f;
  constexpr float EPSILON_F = 1e-6f;

  constexpr float DEG_TO_RAD = PI_F / 180.0f;
  constexpr float RAD_TO_DEG = 180.0f / PI_F;

  [[nodiscard]] constexpr float DegToRad(float degrees) noexcept { return degrees * DEG_TO_RAD; }
  [[nodiscard]] constexpr float RadToDeg(float radians) noexcept { return radians * RAD_TO_DEG; }

  //===========================================================================
  // Bit / alignment helpers
  //===========================================================================

  __forceinline uint8_t Log2(uint64_t value)
  {
    if (value == 0)
      return 0;

    unsigned long mssb = 0; // most significant set bit
    unsigned long lssb = 0; // least significant set bit

#if defined(_M_X64) || defined(_M_ARM64)
    if (_BitScanReverse64(&mssb, value) == 0 || _BitScanForward64(&lssb, value) == 0)
      return 0;
#else
    const unsigned long hi = static_cast<unsigned long>(value >> 32);
    const unsigned long lo = static_cast<unsigned long>(value & 0xFFFFFFFFull);

    if (hi != 0)
    {
      if (_BitScanReverse(&mssb, hi) == 0)
        return 0;
      mssb += 32;
    }
    else if (_BitScanReverse(&mssb, lo) == 0)
      return 0;

    if (lo != 0)
    {
      if (_BitScanForward(&lssb, lo) == 0)
        return 0;
    }
    else
    {
      if (_BitScanForward(&lssb, hi) == 0)
        return 0;
      lssb += 32;
    }
#endif

    // If perfect power of two (only one set bit), return index of bit. Otherwise round up
    // fractional log by adding 1 to most significant set bit's index.
    return static_cast<uint8_t>(mssb + (mssb == lssb ? 0 : 1));
  }

  template <typename T>
  constexpr T AlignUpWithMask(T value, size_t mask)
  {
    if constexpr (std::is_convertible_v<T, size_t>)
      return static_cast<T>(static_cast<size_t>(value) + mask & ~mask);
    else
      return reinterpret_cast<T>(reinterpret_cast<size_t>(value) + mask & ~mask);
  }

  template <typename T>
  constexpr T AlignDownWithMask(T value, size_t mask)
  {
    if constexpr (std::is_convertible_v<T, size_t>)
      return static_cast<T>(static_cast<size_t>(value) & ~mask);
    else
      return reinterpret_cast<T>(reinterpret_cast<size_t>(value) & ~mask);
  }

  template <typename T>
  constexpr T AlignUp(T value, size_t alignment) { return AlignUpWithMask(value, alignment - 1); }

  template <typename T>
  constexpr T AlignDown(T value, size_t alignment) { return AlignDownWithMask(value, alignment - 1); }

  template <typename T>
  constexpr bool IsAligned(T value, size_t alignment) { return 0 == (reinterpret_cast<size_t>(value) & (alignment - 1)); }

  template <typename T>
  constexpr T DivideByMultiple(T value, size_t alignment) { return static_cast<T>((value + alignment - 1) / alignment); }

  template <typename T>
  constexpr bool IsPowerOfTwo(T value) { return 0 == (value & (value - 1)); }

  template <typename T>
  constexpr bool IsDivisible(T value, T divisor) { return (value / divisor) * divisor == value; }

  //===========================================================================
  // DirectXMath vector helpers
  //
  // The thin wrappers below pre-date the project standardising on calling
  // XMVector* directly. They are kept for now but new code should prefer the
  // DirectXMath functions; these will be removed in a later cleanup pass.
  //===========================================================================

  [[nodiscard]] inline XMVECTOR XM_CALLCONV Set(float _x, float _y, float _z) { return XMVectorSet(_x, _y, _z, 0.0f); }
  [[nodiscard]] inline XMVECTOR XM_CALLCONV Normalize(const XMVECTOR _v) { return XMVector3Normalize(_v); }
  [[nodiscard]] inline XMVECTOR XM_CALLCONV Cross(const XMVECTOR _v1, const XMVECTOR _v2) { return XMVector3Cross(_v1, _v2); }
  [[nodiscard]] inline XMVECTOR XM_CALLCONV Dot(const XMVECTOR _v1, const XMVECTOR _v2) { return XMVector3Dot(_v1, _v2); }
  [[nodiscard]] inline float XM_CALLCONV Dotf(const XMVECTOR _v1, const XMVECTOR _v2) { return XMVectorGetX(XMVector3Dot(_v1, _v2)); }

  [[nodiscard]] inline float XM_CALLCONV Length(const XMVECTOR _v) { return XMVectorGetX(XMVector3Length(_v)); }
  [[nodiscard]] inline float XM_CALLCONV LengthSquare(const XMVECTOR _v) { return XMVectorGetX(XMVector3LengthSq(_v)); }

  [[nodiscard]] inline XMVECTOR XM_CALLCONV SetLength(const XMVECTOR _v1, float _length)
  {
    return XMVectorScale(XMVector3Normalize(_v1), _length);
  }

  [[nodiscard]] inline float XM_CALLCONV GetX(const XMVECTOR _v) { return XMVectorGetX(_v); }
  [[nodiscard]] inline float XM_CALLCONV GetY(const XMVECTOR _v) { return XMVectorGetY(_v); }
  [[nodiscard]] inline float XM_CALLCONV GetZ(const XMVECTOR _v) { return XMVectorGetZ(_v); }

  [[nodiscard]] inline XMVECTOR XM_CALLCONV RotateAround(const XMVECTOR _v1, const XMVECTOR _v2)
  {
    float angle = Length(_v2);
    if (angle < EPSILON_F)
      return _v1;

    return XMVector3Transform(_v1, XMMatrixRotationAxis(_v2, angle));
  }

  [[nodiscard]] inline XMVECTOR XM_CALLCONV RotateAroundX(const XMVECTOR _v, float _angle)
  {
    return XMVector3Transform(_v, XMMatrixRotationX(_angle));
  }

  [[nodiscard]] inline XMVECTOR XM_CALLCONV RotateAroundY(const XMVECTOR _v, float _angle)
  {
    return XMVector3Transform(_v, XMMatrixRotationY(_angle));
  }

  [[nodiscard]] inline XMVECTOR XM_CALLCONV RotateAroundZ(const XMVECTOR _v, float _angle)
  {
    return XMVector3Transform(_v, XMMatrixRotationZ(_angle));
  }

  [[nodiscard]] inline XMMATRIX XM_CALLCONV CreateRotationMatrix(XMVECTOR _axis, float _angle)
  {
    return XMMatrixRotationAxis(_axis, _angle);
  }

  inline bool XM_CALLCONV operator==(const XMVECTOR _v1, const XMVECTORF32 _v2)
  {
    return XMVector4EqualInt(XMVectorEqual(_v1, _v2), XMVectorTrueInt());
  }

  [[nodiscard]] inline XMMATRIX XM_CALLCONV Invert(const XMMATRIX _m) noexcept { return XMMatrixInverse(nullptr, _m); }

  namespace Vector3
  {
    static constexpr XMVECTORF32 ZERO = {};
    static constexpr XMVECTORF32 ONE = {{{1.0f, 1.0f, 1.0f, 0.0f}}};

    static constexpr XMVECTORF32 UNITX = {{{1.0f, 0.0f, 0.0f, 0.0f}}};
    static constexpr XMVECTORF32 UNITY = {{{0.0f, 1.0f, 0.0f, 0.0f}}};
    static constexpr XMVECTORF32 UNITZ = {{{0.0f, 0.0f, 1.0f, 0.0f}}};

    static constexpr XMVECTORF32 UP = {{{0.0f, 1.0f, 0.0f, 0.0f}}};
    static constexpr XMVECTORF32 DOWN = {{{0.0f, -1.0f, 0.0f, 0.0f}}};
    static constexpr XMVECTORF32 RIGHT = {{{1.0f, 0.0f, 0.0f, 0.0f}}};
    static constexpr XMVECTORF32 LEFT = {{{-1.0f, 0.0f, 0.0f, 0.0f}}};
    static constexpr XMVECTORF32 FORWARD = {{{0.0f, 0.0f, 1.0f, 0.0f}}};
    static constexpr XMVECTORF32 BACKWARD = {{{0.0f, 0.0f, -1.0f, 0.0f}}};

    static constexpr XMVECTORF32 TOLERANCE = {{{0.2f, 0.2f, 0.2f, 0.0f}}};
  }}

using namespace Neuron::Math;
