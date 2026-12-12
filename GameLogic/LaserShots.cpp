#include "pch.h"

#include "LaserShots.h"

#include "FlightTuning.h"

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

void LaserShots::Step(const ShotScene& _scene)
{
  m_ended.clear();
  std::size_t kept = 0;
  for (std::size_t index = 0; index < m_shots.size(); ++index)
  {
    ShotState shot = m_shots[index];
    const Neuron::WorldVector toWorld =
      shot.positionWorld + Neuron::DirectionVector(shot.heading) * (LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS);
    if (!Travel(shot, toWorld, _scene))
    {
      continue;
    }
    if (--m_ticksLeft[index] <= 0)
    {
      m_ended.push_back({0, shot.id, shot.positionWorld, ShotEndReason::Expired, 0});
      continue;
    }
    m_shots[kept] = shot;
    m_ticksLeft[kept] = m_ticksLeft[index];
    ++kept;
  }
  m_shots.resize(kept);
  m_ticksLeft.resize(kept);
}

std::uint32_t LaserShots::Fire(Neuron::WorldVector _shipWorld, Neuron::Direction _heading, const ShotScene& _scene, EntityId _shooterId,
                               Combatant _shooter)
{
  ShotState shot{m_nextId++, _shipWorld, _heading, _shooterId, _shooter};
  if (Travel(shot, _shipWorld + Neuron::DirectionVector(_heading) * LASER_MUZZLE_TILES, _scene))
  {
    m_shots.push_back(shot);
    m_ticksLeft.push_back(LASER_LIFETIME_TICKS);
  }
  return shot.id;
}

bool LaserShots::Travel(ShotState& _shot, Neuron::WorldVector _toWorld, const ShotScene& _scene)
{
  std::optional<float> entry = FirstEntry(_shot.positionWorld, _toWorld, _scene.stationsWorld);
  EntityId targetId = 0;
  for (const ShotTarget& ship : _scene.ships)
  {
    if (ship.id == _shot.shooterId || !CanDamage(_shot.shooter, ship.combatant, _scene.zone))
    {
      continue;
    }
    const std::optional<float> shipEntry = FirstEntry(_shot.positionWorld, _toWorld, std::span(&ship.boundsWorld, 1));
    // Strictly sooner: a station and a ship entered at the same point, the station is struck.
    if (shipEntry.has_value() && (!entry.has_value() || *shipEntry < *entry))
    {
      entry = shipEntry;
      targetId = ship.id;
    }
  }
  if (entry.has_value())
  {
    const Neuron::WorldVector contactWorld = _shot.positionWorld + (_toWorld - _shot.positionWorld) * *entry;
    m_ended.push_back({0, _shot.id, contactWorld - Neuron::DirectionVector(_shot.heading) * LASER_HIT_STANDOFF_TILES,
                       targetId != 0 ? ShotEndReason::Hull : ShotEndReason::Station, targetId});
    return false;
  }
  _shot.positionWorld = _toWorld;
  return true;
}

} // namespace Game
