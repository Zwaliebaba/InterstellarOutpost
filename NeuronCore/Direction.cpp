#include "pch.h"

#include "Direction.h"

namespace Neuron
{

namespace
{

/// D1 is world +Y and each step turns 5.625 degrees clockwise on screen: D9 = (-1, +1)/sqrt(2), D17 = -X, D49 = +X.
/// Entry i is (-sin a, cos a) for a = 5.625 i degrees, to eight decimals, so the 16 compass winds keep the values they had
/// when they were the only directions.
constexpr std::array<WorldVector, DIRECTION_COUNT> VECTORS = {{
  {0.0f, 1.0f},
  {-0.09801714f, 0.99518473f},
  {-0.19509032f, 0.98078528f},
  {-0.29028468f, 0.95694034f},
  {-0.38268343f, 0.92387953f},
  {-0.47139674f, 0.88192126f},
  {-0.55557023f, 0.83146961f},
  {-0.63439328f, 0.77301045f},
  {-0.70710678f, 0.70710678f},
  {-0.77301045f, 0.63439328f},
  {-0.83146961f, 0.55557023f},
  {-0.88192126f, 0.47139674f},
  {-0.92387953f, 0.38268343f},
  {-0.95694034f, 0.29028468f},
  {-0.98078528f, 0.19509032f},
  {-0.99518473f, 0.09801714f},
  {-1.0f, 0.0f},
  {-0.99518473f, -0.09801714f},
  {-0.98078528f, -0.19509032f},
  {-0.95694034f, -0.29028468f},
  {-0.92387953f, -0.38268343f},
  {-0.88192126f, -0.47139674f},
  {-0.83146961f, -0.55557023f},
  {-0.77301045f, -0.63439328f},
  {-0.70710678f, -0.70710678f},
  {-0.63439328f, -0.77301045f},
  {-0.55557023f, -0.83146961f},
  {-0.47139674f, -0.88192126f},
  {-0.38268343f, -0.92387953f},
  {-0.29028468f, -0.95694034f},
  {-0.19509032f, -0.98078528f},
  {-0.09801714f, -0.99518473f},
  {0.0f, -1.0f},
  {0.09801714f, -0.99518473f},
  {0.19509032f, -0.98078528f},
  {0.29028468f, -0.95694034f},
  {0.38268343f, -0.92387953f},
  {0.47139674f, -0.88192126f},
  {0.55557023f, -0.83146961f},
  {0.63439328f, -0.77301045f},
  {0.70710678f, -0.70710678f},
  {0.77301045f, -0.63439328f},
  {0.83146961f, -0.55557023f},
  {0.88192126f, -0.47139674f},
  {0.92387953f, -0.38268343f},
  {0.95694034f, -0.29028468f},
  {0.98078528f, -0.19509032f},
  {0.99518473f, -0.09801714f},
  {1.0f, 0.0f},
  {0.99518473f, 0.09801714f},
  {0.98078528f, 0.19509032f},
  {0.95694034f, 0.29028468f},
  {0.92387953f, 0.38268343f},
  {0.88192126f, 0.47139674f},
  {0.83146961f, 0.55557023f},
  {0.77301045f, 0.63439328f},
  {0.70710678f, 0.70710678f},
  {0.63439328f, 0.77301045f},
  {0.55557023f, 0.83146961f},
  {0.47139674f, 0.88192126f},
  {0.38268343f, 0.92387953f},
  {0.29028468f, 0.95694034f},
  {0.19509032f, 0.98078528f},
  {0.09801714f, 0.99518473f},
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
