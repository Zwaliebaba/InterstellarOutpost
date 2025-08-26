#pragma once

namespace Neuron::Math
{
  __forceinline uint8_t Log2(uint64_t value)
  {
    if (value == 0)
      return 0;

#if (defined(_M_X64) || defined(_M_ARM64))
    unsigned long mssb; // most significant set bit
    unsigned long lssb; // least significant set bit
    _BitScanReverse64(&mssb, value); _BitScanForward64(&lssb, value); return static_cast<uint8_t>(mssb + (
      mssb == lssb ? 0 : 1));

#elif defined(_M_IX86) // 32-bit MSVC target
    unsigned long mssb;
    unsigned long lssb;

    const uint32_t hi = static_cast<uint32_t>(value >> 32);
    const uint32_t lo = static_cast<uint32_t>(value);

    // Find MSB
    if (hi)
    {
      _BitScanReverse(&mssb, hi);
      mssb += 32; // adjust into 0..63 range
    }
    else
      _BitScanReverse(&mssb, lo);

    // Find LSB
    if (lo)
      _BitScanForward(&lssb, lo);
    else
    {
      _BitScanForward(&lssb, hi);
      lssb += 32;
    }

    return static_cast<uint8_t>(mssb + (mssb == lssb ? 0 : 1));
#endif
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
  constexpr bool IsAligned(T value, size_t alignment)
  {
    return 0 == (reinterpret_cast<size_t>(value) & (alignment - 1));
  }

  template <typename T>
  constexpr T DivideByMultiple(T value, size_t alignment)
  {
    return static_cast<T>((value + alignment - 1) / alignment);
  }

  template <typename T>
  constexpr bool IsPowerOfTwo(T value) { return 0 == (value & (value - 1)); }

  template <typename T>
  constexpr bool IsDivisible(T value, T divisor) { return (value / divisor) * divisor == value; }

  template <typename T>
  __forceinline T AlignPowerOfTwo(T value) { return value == 0 ? 0 : 1 << Log2(value); }
}
