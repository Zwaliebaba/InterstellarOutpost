// The 64 directions of the art (Design.md: 1 = SW, then clockwise) and what they mean in world space.
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace Neuron
{

inline constexpr int DIRECTION_COUNT = 64;

/// Numbered as the art's tags and slices, so Direction::D9 is the art's `_D9`. Every fourth, from D1, is one of the 16
/// compass winds (D1 SW, D9 W, D17 NW, D25 N, D33 NE, D41 E, D49 SE, D57 S); the three between each pair are 5.625 degrees apart.
enum class Direction : std::uint8_t
{
  D1 = 1, // SW
  D2,
  D3,
  D4,
  D5, // WSW
  D6,
  D7,
  D8,
  D9, // W
  D10,
  D11,
  D12,
  D13, // WNW
  D14,
  D15,
  D16,
  D17, // NW
  D18,
  D19,
  D20,
  D21, // NNW
  D22,
  D23,
  D24,
  D25, // N
  D26,
  D27,
  D28,
  D29, // NNE
  D30,
  D31,
  D32,
  D33, // NE
  D34,
  D35,
  D36,
  D37, // ENE
  D38,
  D39,
  D40,
  D41, // E
  D42,
  D43,
  D44,
  D45, // ESE
  D46,
  D47,
  D48,
  D49, // SE
  D50,
  D51,
  D52,
  D53, // SSE
  D54,
  D55,
  D56,
  D57, // S
  D58,
  D59,
  D60,
  D61, // SSW
  D62,
  D63,
  D64
};

/// 1 to 64.
[[nodiscard]] constexpr int DirectionNumber(Direction _direction) noexcept
{
  return static_cast<int>(_direction);
}

/// 0 to 63, for indexing arrays.
[[nodiscard]] constexpr int DirectionIndex(Direction _direction) noexcept
{
  return static_cast<int>(_direction) - 1;
}

[[nodiscard]] constexpr Direction DirectionFromIndex(int _index) noexcept
{
  return static_cast<Direction>(((_index % DIRECTION_COUNT) + DIRECTION_COUNT) % DIRECTION_COUNT + 1);
}

/// The unit vector of a direction in world space. The 64 are evenly spaced, 5.625 degrees apart.
[[nodiscard]] WorldVector DirectionVector(Direction _direction) noexcept;

/// The art's name for a direction: `<base>_D<n>`, or `<base>_D<n>_<phase>` when a phase is given.
[[nodiscard]] std::string DirectionName(std::string_view _base, Direction _direction, std::string_view _phase = {});

} // namespace Neuron
