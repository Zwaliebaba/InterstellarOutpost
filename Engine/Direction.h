// The 16 directions of the art (Design.md: 1 = SW, then clockwise) and what they mean in world space.
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Engine
{

inline constexpr int DIRECTION_COUNT = 16;

/// Numbered as the art's tags and slices, so Direction::D3 is the art's `_D3`. The odd numbers are the eight compass points,
/// and each even number lies halfway between its neighbours.
enum class Direction : std::uint8_t
{
  D1 = 1, // SW
  D2,     // WSW
  D3,     // W
  D4,     // WNW
  D5,     // NW
  D6,     // NNW
  D7,     // N
  D8,     // NNE
  D9,     // NE
  D10,    // ENE
  D11,    // E
  D12,    // ESE
  D13,    // SE
  D14,    // SSE
  D15,    // S
  D16     // SSW
};

/// 1 to 16.
[[nodiscard]] constexpr int DirectionNumber(Direction _direction) noexcept
{
  return static_cast<int>(_direction);
}

/// 0 to 15, for indexing arrays.
[[nodiscard]] constexpr int DirectionIndex(Direction _direction) noexcept
{
  return static_cast<int>(_direction) - 1;
}

[[nodiscard]] constexpr Direction DirectionFromIndex(int _index) noexcept
{
  return static_cast<Direction>(((_index % DIRECTION_COUNT) + DIRECTION_COUNT) % DIRECTION_COUNT + 1);
}

/// The unit vector of a direction in world space. The 16 are evenly spaced, 22.5 degrees apart.
[[nodiscard]] WorldVector DirectionVector(Direction _direction) noexcept;

/// The direction a screen-space step points, each axis -1, 0 or +1 with +Y down: always one of the eight odd directions.
/// Nothing for (0, 0).
[[nodiscard]] std::optional<Direction> DirectionFromScreen(int _screenX, int _screenY) noexcept;

/// One step from _facing toward _target, the short way round; an exact reversal turns clockwise.
[[nodiscard]] Direction TurnToward(Direction _facing, Direction _target) noexcept;

/// The art's name for a direction: `<base>_D<n>`, or `<base>_D<n>_<phase>` when a phase is given.
[[nodiscard]] std::string DirectionName(std::string_view _base, Direction _direction, std::string_view _phase = {});

} // namespace Engine
