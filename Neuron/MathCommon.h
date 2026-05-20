#pragma once

/*
 * MathCommon.h -- legacy-bridge wrapper around GameMath.h.
 *
 * This header re-exports the canonical math API from GameMath.h and adds the
 * conversions that legacy code still needs:
 *
 *   - 65536-scale "legacy angle" <-> radians conversions, plus Sin/Cos that
 *     take a legacy angle directly.
 *   - iVector <-> XMVECTOR bridges (iVector is from the IMD render path and
 *     will go away once the CMO render path replaces it).
 *
 * New code should include "GameMath.h" directly and work in radians + XM*
 * types. Include this header only from translation units that still need to
 * talk to 65536-angle game state or to iVector-based legacy APIs.
 */

#include "GameMath.h"
#include "pieTypes.h"

#include <cmath>

namespace Neuron::Math
{
  //===========================================================================
  // Legacy angle conversions
  //
  // The legacy game state stores rotations as 32-bit integers where
  // 65536 = 360 degrees = 2*PI radians. Convert at the boundary into radians
  // (the canonical representation) before doing any math with them.
  //===========================================================================

  constexpr float LEGACY_ANGLE_TO_RAD = TWO_PI_F / 65536.0f;
  constexpr float RAD_TO_LEGACY_ANGLE = 65536.0f / TWO_PI_F;

  [[nodiscard]] constexpr float LegacyAngleToRadians(int32_t angle) noexcept
  {
    return static_cast<float>(angle) * LEGACY_ANGLE_TO_RAD;
  }

  [[nodiscard]] constexpr int32_t RadiansToLegacyAngle(float radians) noexcept
  {
    return static_cast<int32_t>(radians * RAD_TO_LEGACY_ANGLE);
  }

  // sin/cos of a legacy 65536-scale angle. Prefer std::sin / std::cos on
  // radians for new code; these exist so legacy call sites can drop the
  // (broken) degrees-based trigSin/trigCos without changing call shape.
  [[nodiscard]] inline float SinF(int32_t angle) noexcept
  {
    return std::sin(LegacyAngleToRadians(angle));
  }

  [[nodiscard]] inline float CosF(int32_t angle) noexcept
  {
    return std::cos(LegacyAngleToRadians(angle));
  }

  //===========================================================================
  // iVector <-> XMVECTOR bridge
  //
  // iVector is the int32-based vector type used by the legacy IMD render
  // path. New code should pass XMVECTOR / XMFLOAT3 directly; these helpers
  // exist so callers crossing the boundary can convert in one spot.
  //===========================================================================

  [[nodiscard]] inline XMVECTOR XM_CALLCONV ToXMVector(const iVector& v) noexcept
  {
    return XMVectorSet(static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z), 0.0f);
  }

  [[nodiscard]] inline iVector XM_CALLCONV ToIVector(FXMVECTOR v) noexcept
  {
    iVector result;
    result.x = static_cast<int32>(XMVectorGetX(v));
    result.y = static_cast<int32>(XMVectorGetY(v));
    result.z = static_cast<int32>(XMVectorGetZ(v));
    return result;
  }
}
