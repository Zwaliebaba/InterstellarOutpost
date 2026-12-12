#include "pch.h"

#include "Direction.h"

namespace Engine
{

namespace
{

constexpr float COS_22_5 = 0.92387953f;
constexpr float SIN_22_5 = 0.38268343f;
constexpr float DIAGONAL = 0.70710678f;

/// D1 is world +Y and each step turns 22.5 degrees clockwise on screen: D3 = (-1, +1)/sqrt(2), D5 = -X, D13 = +X.
constexpr std::array<WorldVector, DIRECTION_COUNT> VECTORS = {{
  {0.0f, 1.0f},
  {-SIN_22_5, COS_22_5},
  {-DIAGONAL, DIAGONAL},
  {-COS_22_5, SIN_22_5},
  {-1.0f, 0.0f},
  {-COS_22_5, -SIN_22_5},
  {-DIAGONAL, -DIAGONAL},
  {-SIN_22_5, -COS_22_5},
  {0.0f, -1.0f},
  {SIN_22_5, -COS_22_5},
  {DIAGONAL, -DIAGONAL},
  {COS_22_5, -SIN_22_5},
  {1.0f, 0.0f},
  {COS_22_5, SIN_22_5},
  {DIAGONAL, DIAGONAL},
  {SIN_22_5, COS_22_5},
}};

} // namespace

WorldVector DirectionVector(Direction _direction) noexcept
{
  const int index = DirectionIndex(_direction);
  if (index < 0 || index >= DIRECTION_COUNT)
  {
    return {};
  }
  return VECTORS[static_cast<std::size_t>(index)];
}

std::optional<Direction> DirectionFromScreen(int _screenX, int _screenY) noexcept
{
  const int stepX = (_screenX > 0) - (_screenX < 0);
  const int stepY = (_screenY > 0) - (_screenY < 0);
  if (stepY < 0)
  {
    return stepX < 0 ? Direction::D5 : (stepX > 0 ? Direction::D9 : Direction::D7);
  }
  if (stepY > 0)
  {
    return stepX < 0 ? Direction::D1 : (stepX > 0 ? Direction::D13 : Direction::D15);
  }
  if (stepX < 0)
  {
    return Direction::D3;
  }
  if (stepX > 0)
  {
    return Direction::D11;
  }
  return std::nullopt;
}

Direction TurnToward(Direction _facing, Direction _target) noexcept
{
  const int clockwiseSteps = (DirectionIndex(_target) - DirectionIndex(_facing) + DIRECTION_COUNT) % DIRECTION_COUNT;
  if (clockwiseSteps == 0)
  {
    return _facing;
  }
  const int step = clockwiseSteps <= DIRECTION_COUNT / 2 ? 1 : -1;
  return DirectionFromIndex(DirectionIndex(_facing) + step);
}

std::string DirectionName(std::string_view _base, Direction _direction, std::string_view _phase)
{
  std::string name(_base);
  name += "_D";
  name += std::to_string(DirectionNumber(_direction));
  if (!_phase.empty())
  {
    name += '_';
    name += _phase;
  }
  return name;
}

} // namespace Engine
