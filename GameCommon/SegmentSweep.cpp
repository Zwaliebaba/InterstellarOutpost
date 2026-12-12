#include "pch.h"

#include "SegmentSweep.h"

namespace Game
{

std::optional<float> FirstEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld,
                                std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept
{
  const Neuron::WorldVector delta = _toWorld - _fromWorld;
  std::optional<float> first;
  for (const Neuron::WorldRect& obstacle : _obstaclesWorld)
  {
    // The slab test: the fractions of the way along at which the segment is inside the rectangle on each axis, intersected.
    float enter = 0.0f;
    float exit = 1.0f;
    bool misses = false;
    const auto clip = [&enter, &exit, &misses](float _from, float _delta, float _min, float _max)
    {
      if (_delta == 0.0f)
      {
        misses = misses || _from <= _min || _from >= _max;
        return;
      }
      float enterAxis = (_min - _from) / _delta;
      float exitAxis = (_max - _from) / _delta;
      if (enterAxis > exitAxis)
      {
        std::swap(enterAxis, exitAxis);
      }
      enter = std::max(enter, enterAxis);
      exit = std::min(exit, exitAxis);
    };
    clip(_fromWorld.x, delta.x, obstacle.minX, obstacle.maxX);
    clip(_fromWorld.y, delta.y, obstacle.minY, obstacle.maxY);
    // Strictly less: a segment that only touches a face or a corner has not entered.
    if (misses || enter >= exit)
    {
      continue;
    }
    if (!first.has_value() || enter < *first)
    {
      first = enter;
    }
  }
  return first;
}

} // namespace Game
