#pragma once

#include <intrin.h>

namespace Neuron::Math
{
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

  //=========================================================================
  // Angle Conversion Utilities
  // Legacy system uses integer angles: 65536 = 360 degrees = 2*PI radians
  // These helpers convert between legacy angles and radians.
  //=========================================================================

  // Constants
  constexpr float PI_F = 3.14159265358979323846f;
  constexpr float TWO_PI_F = 6.28318530717958647692f;
  constexpr float LEGACY_ANGLE_TO_RAD = TWO_PI_F / 65536.0f;
  constexpr float RAD_TO_LEGACY_ANGLE = 65536.0f / TWO_PI_F;

  // Fixed-point scale (FP12 = multiply by 4096)
  constexpr float FP12_SCALE_F = 4096.0f;

  /**
   * Convert legacy angle (0-65536 = 0-360°) to radians.
   */
  [[nodiscard]] constexpr float LegacyAngleToRadians(int32_t angle) noexcept
  {
    return static_cast<float>(angle) * LEGACY_ANGLE_TO_RAD;
  }

  /**
   * Convert radians to legacy angle (0-65536 = 0-360°).
   */
  [[nodiscard]] constexpr int32_t RadiansToLegacyAngle(float radians) noexcept
  {
    return static_cast<int32_t>(radians * RAD_TO_LEGACY_ANGLE);
  }

  /**
   * Sine of legacy angle, returns floating-point result.
   * @param angle Legacy angle (65536 = 360 degrees)
   * @return sin(angle) in range [-1, 1]
   */
  [[nodiscard]] inline float SinF(int32_t angle) noexcept
  {
    return std::sin(LegacyAngleToRadians(angle));
  }

  /**
   * Cosine of legacy angle, returns floating-point result.
   * @param angle Legacy angle (65536 = 360 degrees)
   * @return cos(angle) in range [-1, 1]
   */
  [[nodiscard]] inline float CosF(int32_t angle) noexcept
  {
    return std::cos(LegacyAngleToRadians(angle));
  }

  /**
   * Sine of legacy angle, returns FP12 fixed-point result.
   * Compatible with legacy code expecting integer results.
   * @param angle Legacy angle (65536 = 360 degrees)
   * @return sin(angle) * 4096
   */
  [[nodiscard]] inline int32_t SinFP12(int32_t angle) noexcept
  {
    return static_cast<int32_t>(std::sin(LegacyAngleToRadians(angle)) * FP12_SCALE_F);
  }

  /**
   * Cosine of legacy angle, returns FP12 fixed-point result.
   * Compatible with legacy code expecting integer results.
   * @param angle Legacy angle (65536 = 360 degrees)
   * @return cos(angle) * 4096
   */
  [[nodiscard]] inline int32_t CosFP12(int32_t angle) noexcept
  {
    return static_cast<int32_t>(std::cos(LegacyAngleToRadians(angle)) * FP12_SCALE_F);
  }
}
