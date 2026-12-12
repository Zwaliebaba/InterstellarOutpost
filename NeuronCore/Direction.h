// The 8 directions of the art (Design.md: 1 = SW, then clockwise) and what they mean in world space.
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Neuron
{

inline constexpr int DIRECTION_COUNT = 8;

/// Numbered as in Art/Spaceships/8directiongraph, so Direction::D3 is the art's `_D3`.
enum class Direction : std::uint8_t
{
  D1 = 1, // SW
  D2,     // W
  D3,     // NW
  D4,     // N
  D5,     // NE
  D6,     // E
  D7,     // SE
  D8      // S
};

/// 1 to 8.
[[nodiscard]] constexpr int DirectionNumber(Direction _direction) noexcept
{
  return static_cast<int>(_direction);
}

/// 0 to 7, for indexing arrays.
[[nodiscard]] constexpr int DirectionIndex(Direction _direction) noexcept
{
  return static_cast<int>(_direction) - 1;
}

[[nodiscard]] constexpr Direction DirectionFromIndex(int _index) noexcept
{
  return static_cast<Direction>(((_index % DIRECTION_COUNT) + DIRECTION_COUNT) % DIRECTION_COUNT + 1);
}

/// The unit vector of a direction in world space. The 8 are evenly spaced, 45 degrees apart.
[[nodiscard]] WorldVector DirectionVector(Direction _direction) noexcept;

/// The direction a screen-space step points, each axis -1, 0 or +1 with +Y down. Nothing for (0, 0).
[[nodiscard]] std::optional<Direction> DirectionFromScreen(int _screenX, int _screenY) noexcept;

/// One step from _facing toward _target, the short way round; an exact reversal turns clockwise.
[[nodiscard]] Direction TurnToward(Direction _facing, Direction _target) noexcept;

/// The art's name for a direction: `<base>_D<n>`, or `<base>_D<n>_<phase>` when a phase is given.
[[nodiscard]] std::string DirectionName(std::string_view _base, Direction _direction, std::string_view _phase = {});

} // namespace Neuron
