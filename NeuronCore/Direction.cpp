#include "pch.h"

#include "Direction.h"

namespace Neuron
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

} // namespace Neuron
