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
#include <cstdint>

//=============================================================================
// FRACT / fixed-point shim macros
//
// These date back to the PSX fixed-point arithmetic system; on the PC the
// types collapse to `float` and the operations are plain * and /. Kept here
// as a marker -- any TU referencing FRACT, MAKEINT, FRACTmul, etc. is still
// working in the legacy idiom and would benefit from being rewritten as
// straight float arithmetic.
//=============================================================================

using FRACT = float;
using FRACT_D = float;

#ifdef _DEBUG
int32_t PercentFunc(const char* File, uint32_t Line, int32_t a, int32_t b);
int32_t PerNumFunc(const char* File, uint32_t Line, int32_t range, int32_t a, int32_t b);

#define PERCENT(a,b)        PercentFunc(__FILE__,__LINE__,a,b)
#define PERNUM(range,a,b)   PerNumFunc(__FILE__,__LINE__,range,a,b)
#else
#define PERCENT(a,b)        (((a)*100)/(b))
#define PERNUM(range,a,b)   (((a)*range)/(b))
#endif

#define ROUND(x)            ((x)>=0 ? static_cast<int32_t>((x) + 0.5f) : static_cast<int32_t>((x) - 0.5f))

#define MAKEFRACT(x)        static_cast<float>(x)
#define MAKEINT(x)          static_cast<int32_t>(x)
#define MAKEFRACT_D(x)      static_cast<float>(x)
#define MAKEINT_D(x)        static_cast<int32_t>(x)

#define FRACTmul(x,y)       ((x)*(y))
#define FRACTdiv(x,y)       ((x)/(y))
#define FRACTmul_1(x,y)     ((x)*(y))
#define FRACTdiv_1(x,y)     ((x)/(y))
#define FRACTmul_D(x,y)     ((x)*(y))
#define FRACTdiv_D(x,y)     ((x)/(y))

#define FRACTCONST(a,b)     (static_cast<float>(a) / static_cast<float>(b))
#define FRACTabs(a)         std::fabs(a)

#define fSQRT(x)            std::sqrt(static_cast<float>(x))
#define fSQRT_D(x)          std::sqrt(static_cast<float>(x))
#define iSQRT(x)            std::sqrt(static_cast<float>(x))
#define fastRoot(x,y)       std::sqrt((x)*(x) + (y)*(y))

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

  // Full-circle constant for the legacy degrees-based object angle system
  // (DROID::direction, STRUCTURE::direction, ...). Equal to 360. Kept here
  // as a marker: code that references TRIG_DEGREES is still working in
  // degrees and needs migrating to radians.
  inline constexpr int32_t TRIG_DEGREES = 360;

  // sin/cos of an angle in degrees (0-360). The object angle system
  // (DROID::direction, STRUCTURE::direction, projectile pitch, ...) stores
  // values in degrees, so callers in that path use these. Replaces the
  // standalone trigSin/trigCos wrappers.
  [[nodiscard]] inline float SinDeg(float degrees) noexcept
  {
    return std::sin(DegToRad(degrees));
  }

  [[nodiscard]] inline float CosDeg(float degrees) noexcept
  {
    return std::cos(DegToRad(degrees));
  }

  // Inverse cos/sin returning degrees (0-360). Input is clamped to [-1, 1].
  // Replaces the standalone trigInvCos / trigInvSin wrappers.
  [[nodiscard]] inline float AcosDeg(float value) noexcept
  {
    if (value < -1.0f) value = -1.0f;
    else if (value > 1.0f) value = 1.0f;
    return RadToDeg(std::acos(value));
  }

  [[nodiscard]] inline float AsinDeg(float value) noexcept
  {
    if (value < -1.0f) value = -1.0f;
    else if (value > 1.0f) value = 1.0f;
    return RadToDeg(std::asin(value));
  }

  //===========================================================================
  // iVector <-> XMVECTOR bridge
  //
  // iVector is the int32-based vector type used by the legacy IMD render
  // path. New code should pass XMVECTOR / XMFLOAT3 directly; these helpers
  // exist so callers crossing the boundary can convert in one spot.
  //===========================================================================

  [[nodiscard]] inline DirectX::XMVECTOR XM_CALLCONV ToXMVector(const iVector& v) noexcept
  {
    return DirectX::XMVectorSet(static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z), 0.0f);
  }

  [[nodiscard]] inline iVector XM_CALLCONV ToIVector(DirectX::FXMVECTOR v) noexcept
  {
    iVector result;
    result.x = static_cast<int32>(DirectX::XMVectorGetX(v));
    result.y = static_cast<int32>(DirectX::XMVectorGetY(v));
    result.z = static_cast<int32>(DirectX::XMVectorGetZ(v));
    return result;
  }
}
