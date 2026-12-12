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
