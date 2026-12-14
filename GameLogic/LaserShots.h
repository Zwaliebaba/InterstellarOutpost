// Every laser shot in flight, simulated by the server (Design/MVP-Flight.md §4a; ADR-007).
#pragma once

#include "Combat.h"
#include "Direction.h"
#include "FlightProtocol.h"
#include "HullBox.h"
#include "IsoProjection.h"
#include "PoseHistory.h"
#include "RockBlocking.h"
#include "SegmentSweep.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// One laser shot in flight, as the server has it.
struct ShotState
{
  std::uint32_t id = 0; // never reused, so a client can follow a shot from its ShotFired to its ShotEnded
  Neuron::WorldVector positionWorld;
  Neuron::Direction heading = Neuron::Direction::D1;
  EntityId shooterId = 0; // which ship fired it; its shots never strike it
  Combatant shooter;      // kept with the shot, so it still obeys the zone rule after its shooter is destroyed; Step brings it up
                          // to date from the ship while that is in the scene, so a shooter that has flown into a safe zone
                          // since firing does no damage with a shot already in the air
  int rewindTicks = 0;    // how far back the ships it is tested against stand, from where they are now: to where its shooter's
                          // client drew them when the shot was fired (ADR-033)
};

/// A ship a shot can strike: its hull box, where it stands now, and what the zone rule needs.
struct ShotTarget
{
  EntityId id = 0;
  Combatant combatant;
  HullBox hull;
  HullPose pose; // where a shot with no rewind meets it
};

/// The bounds of the hull box of each ship of one scene where a shot of each rewind meets it, worked out the first time a shot
/// asks and kept for the shots after it: the cheap reject ahead of a ship's sweep, which every shot reads for every ship it may
/// strike. LaserShots keeps one of its own for each call to Step or Fire; a caller that fires several shots with one scene can
/// share one between them. A scene with another tick, or other ships, forgets it; a caller that changes its ships in place calls
/// Forget.
class ShotBounds
{
public:
  /// One ship's bounds, and the generation of the ShotBounds that worked them out; any other, and they are not worked out yet.
  struct Entry
  {
    Neuron::WorldRect boundsWorld;
    std::uint32_t generation = 0;
  };

  /// The entries of _ships, index for index, for shots rewound _rewindTicks (0 to REWIND_MAX_TICKS) in _tick. Ships other than
  /// those asked of last (by where they are held and how many) or another tick forget every entry first.
  [[nodiscard]] std::span<Entry> For(std::span<const ShotTarget> _ships, std::uint32_t _tick, int _rewindTicks);

  /// The generation an entry worked out since the last Forget carries.
  [[nodiscard]] std::uint32_t Generation() const noexcept
  {
    return m_generation;
  }

  /// Forgets every entry, for a new scene or ships that have changed.
  void Forget() noexcept;

private:
  std::array<std::vector<Entry>, static_cast<std::size_t>(REWIND_MAX_TICKS) + 1> m_entries; // by rewind; each keeps its capacity
  const ShotTarget* m_ships = nullptr;                                                      // the ships, and the tick, the entries are for
  std::size_t m_shipCount = 0;
  std::uint32_t m_tick = 0;
  std::uint32_t m_generation = 1; // never 0, which a new entry carries
};

/// What a shot can strike this tick: the stations, the ships where they stand before the tick's flying, the zone, and the
/// belt's rocks where they are this tick. A shot that is rewound meets the ships where _poses has them instead, at the frame
/// before _tick less its rewind; who can be struck, and whether the zone rule lets it, is still decided by the ships as they
/// are now. Without a history, every shot meets the ships where they stand.
struct ShotScene
{
  std::span<const Neuron::WorldRect> stationsWorld;
  std::span<const ShotTarget> ships;
  ZoneKind zone = ZoneKind::PvE;
  RockScene rocks = {};
  const PoseHistory* poses = nullptr;
  std::uint32_t tick = 0;       // the tick being simulated
  ShotBounds* bounds = nullptr; // the caller's, shared by every call given this scene; without, each call works out its own
};

/// Shots fly straight at LASER_SPEED_TILES_PER_SECOND along the heading they were fired on. A shot stops at the first
/// station, rock or ship it enters, of the ships the zone rule lets its shooter damage; the others it passes through. One
/// that runs out of time simply ends. Either way it is reported once, in Ended(), for the tick it ended in.
class LaserShots
{
public:
  /// Moves every shot one tick. Shots that ended in the tick before are forgotten first.
  void Step(const ShotScene& _scene);

  /// A new shot from _shooterId at _shipWorld facing _heading, and its id. It starts LASER_MUZZLE_TILES ahead; if a station
  /// or a ship it can strike is closer than that, the shot strikes it at once and never flies. It is tested against the ships
  /// _rewindTicks back for as long as it flies.
  std::uint32_t Fire(Neuron::WorldVector _shipWorld, Neuron::Direction _heading, const ShotScene& _scene, EntityId _shooterId = 0,
                     Combatant _shooter = {}, int _rewindTicks = 0);

  [[nodiscard]] const std::vector<ShotState>& Shots() const noexcept
  {
    return m_shots;
  }
  /// The shots that ended this tick: on a station, a rock or a ship, LASER_HIT_STANDOFF_TILES short of the face it struck, or
  /// where they ran out of time. A shot that struck a ship is reported as Hull with the ship's id: the caller applies the
  /// damage and changes it to Shield if the shield took it all. Their tick is left at 0 for the caller, which owns the
  /// clock.
  [[nodiscard]] const std::vector<ShotEnded>& Ended() const noexcept
  {
    return m_ended;
  }
  /// The player who fired each shot of Ended(), index for index; NO_PLAYER for a shot nobody controls, a drone's. The story
  /// credits a player with a drone their shot struck (ADR-035).
  [[nodiscard]] const std::vector<PlayerId>& EndedShooters() const noexcept
  {
    return m_endedShooters;
  }

private:
  /// Moves _shot from where it is to _toWorld; false when it hit something, and is gone.
  [[nodiscard]] bool Travel(ShotState& _shot, Neuron::WorldVector _toWorld, const ShotScene& _scene);

  std::vector<ShotState> m_shots;
  std::vector<int> m_ticksLeft; // beside m_shots, index for index
  std::vector<ShotEnded> m_ended;
  std::vector<PlayerId> m_endedShooters; // beside m_ended, index for index
  std::uint32_t m_nextId = 1;
  ShotBounds m_ownBounds; // for a scene that brings none: forgotten at each call
};

} // namespace Game
