#include "pch.h"

#include "LaserShots.h"

#include "FlightTuning.h"

#include <algorithm>
#include <limits>

namespace Game
{

namespace
{

/// How far past the bounds of a ship's hull box its shot's path may pass and still be swept against it, in tiles: a margin over
/// what float rounding in the sweep could make of a path that stops short of a face.
constexpr float SWEEP_MARGIN_TILES = 0.01f;

/// Bounds no path reaches, for a ship the history has no pose for.
constexpr Neuron::WorldRect NO_BOUNDS_WORLD{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                                            std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};

/// False only when the segment from _fromWorld to _toWorld lies wholly clear of _boundsWorld, so that sweeping it cannot find an
/// entry; a cheap test ahead of FirstHullEntry for the ships a shot is nowhere near.
[[nodiscard]] bool MayReach(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld, const Neuron::WorldRect& _boundsWorld) noexcept
{
  return std::max(_fromWorld.x, _toWorld.x) >= _boundsWorld.minX - SWEEP_MARGIN_TILES &&
         std::min(_fromWorld.x, _toWorld.x) <= _boundsWorld.maxX + SWEEP_MARGIN_TILES &&
         std::max(_fromWorld.y, _toWorld.y) >= _boundsWorld.minY - SWEEP_MARGIN_TILES &&
         std::min(_fromWorld.y, _toWorld.y) <= _boundsWorld.maxY + SWEEP_MARGIN_TILES;
}

/// Where the scene's ship _index stands for a shot rewound _rewindTicks, at _frameTick in the history; nothing when the history
/// has no pose for it.
[[nodiscard]] std::optional<HullPose> PoseFor(const ShotScene& _scene, std::size_t _index, int _rewindTicks, std::uint32_t _frameTick)
{
  const ShotTarget& ship = _scene.ships[_index];
  return _rewindTicks > 0 ? _scene.poses->PoseAt(ship.id, _frameTick) : std::optional(ship.pose);
}

} // namespace

void LaserShots::Step(const ShotScene& _scene)
{
  m_ended.clear();
  m_endedShooters.clear();
  m_ownBounds.Forget();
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
      m_endedShooters.push_back(shot.shooter.playerId);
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
                               Combatant _shooter, int _rewindTicks)
{
  m_ownBounds.Forget();
  ShotState shot{m_nextId++, _shipWorld, _heading, _shooterId, _shooter, std::clamp(_rewindTicks, 0, REWIND_MAX_TICKS)};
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
  // A rewound shot meets the ships where they stood at the end of the tick before this one, less its rewind: with none, the
  // frame before this tick, which is where they stand now (PoseHistory::Record), so it takes them from the scene.
  const int rewindTicks = _scene.poses != nullptr ? std::clamp(_shot.rewindTicks, 0, REWIND_MAX_TICKS) : 0;
  const std::uint32_t frameTick =
    _scene.tick > static_cast<std::uint32_t>(rewindTicks) ? _scene.tick - 1 - static_cast<std::uint32_t>(rewindTicks) : 0;
  ShotBounds& shotBounds = _scene.bounds != nullptr ? *_scene.bounds : m_ownBounds;
  const std::span<ShotBounds::Entry> bounds = shotBounds.For(_scene.ships, _scene.tick, rewindTicks);
  const std::uint32_t generation = shotBounds.Generation();
  EntityId targetId = 0;
  for (std::size_t index = 0; index < _scene.ships.size(); ++index)
  {
    const ShotTarget& ship = _scene.ships[index];
    // A ship in a safe zone is never struck (CanDamage), so its bounds are not worked out; the rest of the zone rule waits for
    // the few ships the shot passes near.
    if (ship.id == _shot.shooterId || ship.combatant.inSafeZone)
    {
      continue;
    }
    ShotBounds::Entry& shipBounds = bounds[index];
    if (shipBounds.generation != generation)
    {
      const std::optional<HullPose> pose = PoseFor(_scene, index, rewindTicks, frameTick);
      shipBounds = {pose.has_value() ? HullBoundsWorld(*pose, ship.hull) : NO_BOUNDS_WORLD, generation};
    }
    if (!MayReach(_shot.positionWorld, _toWorld, shipBounds.boundsWorld) || !CanDamage(_shot.shooter, ship.combatant, _scene.zone))
    {
      continue;
    }
    // Near enough to sweep: the pose again, which only the few ships a shot passes near need.
    const std::optional<HullPose> pose = PoseFor(_scene, index, rewindTicks, frameTick);
    if (!pose.has_value())
    {
      continue;
    }
    const std::optional<float> shipEntry = FirstHullEntry(_shot.positionWorld, _toWorld, *pose, ship.hull);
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
    m_endedShooters.push_back(_shot.shooter.playerId);
    return false;
  }
  _shot.positionWorld = _toWorld;
  return true;
}

std::span<ShotBounds::Entry> ShotBounds::For(std::span<const ShotTarget> _ships, std::uint32_t _tick, int _rewindTicks)
{
  if (_ships.data() != m_ships || _ships.size() != m_shipCount || _tick != m_tick)
  {
    Forget();
    m_ships = _ships.data();
    m_shipCount = _ships.size();
    m_tick = _tick;
  }
  std::vector<Entry>& entries = m_entries[static_cast<std::size_t>(std::clamp(_rewindTicks, 0, REWIND_MAX_TICKS))];
  if (entries.size() < _ships.size())
  {
    entries.resize(_ships.size());
  }
  return std::span(entries).first(_ships.size());
}

void ShotBounds::Forget() noexcept
{
  // Every entry worked out so far carries an older generation. Should the count come round to 0, which a new entry carries,
  // start them all again.
  if (++m_generation == 0)
  {
    for (std::vector<Entry>& entries : m_entries)
    {
      entries.clear();
    }
    m_generation = 1;
  }
}

} // namespace Game
