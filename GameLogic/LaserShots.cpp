#include "pch.h"

#include "LaserShots.h"

#include "FlightTuning.h"

namespace Game
{

namespace
{

[[nodiscard]] bool Contains(const Neuron::WorldRect& _rect, Neuron::WorldVector _pointWorld) noexcept
{
  return _pointWorld.x >= _rect.minX && _pointWorld.x <= _rect.maxX && _pointWorld.y >= _rect.minY && _pointWorld.y <= _rect.maxY;
}

} // namespace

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

void LaserShots::Step(std::span<const Neuron::WorldRect> _obstaclesWorld, const Neuron::WorldRect& _fieldWorld)
{
  m_hitsWorld.clear();
  std::size_t kept = 0;
  for (std::size_t index = 0; index < m_shots.size(); ++index)
  {
    ShotState shot = m_shots[index];
    const Neuron::WorldVector toWorld =
      shot.positionWorld + Neuron::DirectionVector(shot.heading) * (LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS);
    if (!Travel(shot, toWorld, _obstaclesWorld, _fieldWorld) || --m_ticksLeft[index] <= 0)
    {
      continue;
    }
    m_shots[kept] = shot;
    m_ticksLeft[kept] = m_ticksLeft[index];
    ++kept;
  }
  m_shots.resize(kept);
  m_ticksLeft.resize(kept);
}

void LaserShots::Fire(Neuron::WorldVector _shipWorld, Neuron::Direction _heading, std::span<const Neuron::WorldRect> _obstaclesWorld,
                      const Neuron::WorldRect& _fieldWorld)
{
  ShotState shot{m_nextId++, _shipWorld, _heading};
  if (Travel(shot, _shipWorld + Neuron::DirectionVector(_heading) * LASER_MUZZLE_TILES, _obstaclesWorld, _fieldWorld))
  {
    m_shots.push_back(shot);
    m_ticksLeft.push_back(LASER_LIFETIME_TICKS);
  }
}

bool LaserShots::Travel(ShotState& _shot, Neuron::WorldVector _toWorld, std::span<const Neuron::WorldRect> _obstaclesWorld,
                        const Neuron::WorldRect& _fieldWorld)
{
  const std::optional<float> entry = FirstEntry(_shot.positionWorld, _toWorld, _obstaclesWorld);
  if (entry.has_value())
  {
    const Neuron::WorldVector contactWorld = _shot.positionWorld + (_toWorld - _shot.positionWorld) * *entry;
    m_hitsWorld.push_back(contactWorld - Neuron::DirectionVector(_shot.heading) * LASER_HIT_STANDOFF_TILES);
    return false;
  }
  _shot.positionWorld = _toWorld;
  return Contains(_fieldWorld, _toWorld);
}

} // namespace Game
