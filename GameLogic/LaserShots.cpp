#include "pch.h"

#include "LaserShots.h"

#include "FlightTuning.h"

#include <algorithm>

namespace Game
{

namespace
{

/// How far past a ship's square its shot's path may pass and still be swept against it, in tiles: a margin over what float
/// rounding in the sweep could make of a path that stops short of a face.
constexpr float SWEEP_MARGIN_TILES = 0.01f;

/// False only when the segment from _fromWorld to _toWorld lies wholly clear of _boundsWorld, so that sweeping it cannot find an
/// entry; a cheap test ahead of FirstEntry for the ships a shot is nowhere near.
[[nodiscard]] bool MayReach(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld, const Neuron::WorldRect& _boundsWorld) noexcept
{
  return std::max(_fromWorld.x, _toWorld.x) >= _boundsWorld.minX - SWEEP_MARGIN_TILES &&
         std::min(_fromWorld.x, _toWorld.x) <= _boundsWorld.maxX + SWEEP_MARGIN_TILES &&
         std::max(_fromWorld.y, _toWorld.y) >= _boundsWorld.minY - SWEEP_MARGIN_TILES &&
         std::min(_fromWorld.y, _toWorld.y) <= _boundsWorld.maxY + SWEEP_MARGIN_TILES;
}

} // namespace

void LaserShots::Step(const ShotScene& _scene)
{
  m_ended.clear();
  std::size_t kept = 0;
  for (std::size_t index = 0; index < m_shots.size(); ++index)
  {
    ShotState shot = m_shots[index];
    // The shooter stands where it does now, not where it stood when it fired; if it is gone, as it was.
    if (const auto shooter = std::ranges::find(_scene.ships, shot.shooterId, &ShotTarget::id); shooter != _scene.ships.end())
    {
      shot.shooter = shooter->combatant;
    }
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
  bool struckRock = false;
  // Strictly sooner: a station and a rock entered at the same point, the station is struck.
  if (const std::optional<float> rockEntry = FirstRockEntry(_shot.positionWorld, _toWorld, _scene.rocks);
      rockEntry.has_value() && (!entry.has_value() || *rockEntry < *entry))
  {
    entry = rockEntry;
    struckRock = true;
  }
  EntityId targetId = 0;
  for (const ShotTarget& ship : _scene.ships)
  {
    if (ship.id == _shot.shooterId || !MayReach(_shot.positionWorld, _toWorld, ship.boundsWorld) ||
        !CanDamage(_shot.shooter, ship.combatant, _scene.zone))
    {
      continue;
    }
    const std::optional<float> shipEntry = FirstEntry(_shot.positionWorld, _toWorld, std::span(&ship.boundsWorld, 1));
    // Strictly sooner: a station or a rock and a ship entered at the same point, the station or the rock is struck.
    if (shipEntry.has_value() && (!entry.has_value() || *shipEntry < *entry))
    {
      entry = shipEntry;
      targetId = ship.id;
    }
  }
  if (entry.has_value())
  {
    const Neuron::WorldVector contactWorld = _shot.positionWorld + (_toWorld - _shot.positionWorld) * *entry;
    const ShotEndReason reason = targetId != 0 ? ShotEndReason::Hull : (struckRock ? ShotEndReason::Rock : ShotEndReason::Station);
    m_ended.push_back({0, _shot.id, contactWorld - Neuron::DirectionVector(_shot.heading) * LASER_HIT_STANDOFF_TILES, reason, targetId});
    return false;
  }
  _shot.positionWorld = _toWorld;
  return true;
}

} // namespace Game
