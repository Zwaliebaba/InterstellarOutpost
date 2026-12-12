// Every laser shot in flight, simulated by the server (Design/MVP-Flight.md §4a; ADR-007).
#pragma once

#include "Combat.h"
#include "Direction.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"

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
  Combatant shooter;      // kept with the shot, so it still obeys the zone rule after its shooter is destroyed
};

/// A ship a shot can strike: its collision square, and what the zone rule needs.
struct ShotTarget
{
  EntityId id = 0;
  Combatant combatant;
  Neuron::WorldRect boundsWorld;
};

/// What a shot can strike this tick: the stations, the ships where they stand before the tick's flying, and the zone.
struct ShotScene
{
  std::span<const Neuron::WorldRect> stationsWorld;
  std::span<const ShotTarget> ships;
  ZoneKind zone = ZoneKind::PvE;
};

/// Where the segment from _fromWorld to _toWorld first enters any of _obstaclesWorld, as a fraction of the way along it.
/// Nothing if it enters none. A segment that only grazes a face or a corner does not count as entering. A segment that
/// starts inside an obstacle enters it at 0; the ship never stands inside one, so a shot never does.
[[nodiscard]] std::optional<float> FirstEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld,
                                              std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept;

/// Shots fly straight at LASER_SPEED_TILES_PER_SECOND along the heading they were fired on. A shot stops at the first
/// station or ship it enters, of the ships the zone rule lets its shooter damage; the others it passes through. One that
/// runs out of time simply ends. Either way it is reported once, in Ended(), for the tick it ended in.
class LaserShots
{
public:
  /// Moves every shot one tick. Shots that ended in the tick before are forgotten first.
  void Step(const ShotScene& _scene);

  /// A new shot from _shooterId at _shipWorld facing _heading, and its id. It starts LASER_MUZZLE_TILES ahead; if a station
  /// or a ship it can strike is closer than that, the shot strikes it at once and never flies.
  std::uint32_t Fire(Neuron::WorldVector _shipWorld, Neuron::Direction _heading, const ShotScene& _scene, EntityId _shooterId = 0,
                     Combatant _shooter = {});

  [[nodiscard]] const std::vector<ShotState>& Shots() const noexcept
  {
    return m_shots;
  }
  /// The shots that ended this tick: on a station or a ship, LASER_HIT_STANDOFF_TILES short of the face it struck, or
  /// where they ran out of time. A shot that struck a ship is reported as Hull with the ship's id: the caller applies the
  /// damage and changes it to Shield if the shield took it all. Their tick is left at 0 for the caller, which owns the
  /// clock.
  [[nodiscard]] const std::vector<ShotEnded>& Ended() const noexcept
  {
    return m_ended;
  }

private:
  /// Moves _shot from where it is to _toWorld; false when it hit something, and is gone.
  [[nodiscard]] bool Travel(ShotState& _shot, Neuron::WorldVector _toWorld, const ShotScene& _scene);

  std::vector<ShotState> m_shots;
  std::vector<int> m_ticksLeft; // beside m_shots, index for index
  std::vector<ShotEnded> m_ended;
  std::uint32_t m_nextId = 1;
};

} // namespace Game
