#include "pch.h"

#include "Direction.h"

namespace Neuron
{

namespace
{

constexpr float DIAGONAL = 0.70710678f;

} // namespace

WorldVector DirectionVector(Direction _direction) noexcept
{
  switch (_direction)
  {
  case Direction::D1:
    return {0.0f, 1.0f};
  case Direction::D2:
    return {-DIAGONAL, DIAGONAL};
  case Direction::D3:
    return {-1.0f, 0.0f};
  case Direction::D4:
    return {-DIAGONAL, -DIAGONAL};
  case Direction::D5:
    return {0.0f, -1.0f};
  case Direction::D6:
    return {DIAGONAL, -DIAGONAL};
  case Direction::D7:
    return {1.0f, 0.0f};
  case Direction::D8:
    return {DIAGONAL, DIAGONAL};
  }
  return {};
}

std::optional<Direction> DirectionFromScreen(int _screenX, int _screenY) noexcept
{
  const int stepX = (_screenX > 0) - (_screenX < 0);
  const int stepY = (_screenY > 0) - (_screenY < 0);
  if (stepY < 0)
  {
    return stepX < 0 ? Direction::D3 : (stepX > 0 ? Direction::D5 : Direction::D4);
  }
  if (stepY > 0)
  {
    return stepX < 0 ? Direction::D1 : (stepX > 0 ? Direction::D7 : Direction::D8);
  }
  if (stepX < 0)
  {
    return Direction::D2;
  }
  if (stepX > 0)
  {
    return Direction::D6;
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
  name += static_cast<char>('0' + DirectionNumber(_direction));
  if (!_phase.empty())
  {
    name += '_';
    name += _phase;
  }
  return name;
}

} // namespace Neuron
