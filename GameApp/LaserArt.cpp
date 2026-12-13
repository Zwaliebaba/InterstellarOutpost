#include "pch.h"

#include "LaserArt.h"

namespace Game
{

int LaserFlyNumber(Neuron::Direction _heading) noexcept
{
  const Neuron::PixelVector heading = Neuron::Project(Neuron::DirectionVector(_heading));
  int bestNumber = 1;
  float bestCosine = -2.0f;
  for (int number = 1; number <= LASER_FLY_DIRECTIONS; ++number)
  {
    const Neuron::PixelVector candidate =
      Neuron::Project(Neuron::DirectionVector(Neuron::DirectionFromIndex(Neuron::DIRECTION_COUNT / LASER_FLY_DIRECTIONS * (number - 1))));
    const float cosine =
      (heading.x * candidate.x + heading.y * candidate.y) / (std::hypot(heading.x, heading.y) * std::hypot(candidate.x, candidate.y));
    if (cosine > bestCosine)
    {
      bestCosine = cosine;
      bestNumber = number;
    }
  }
  return bestNumber;
}

} // namespace Game
