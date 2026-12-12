// Every laser shot in flight, simulated by the server (Design/MVP-Flight.md §4a; ADR-007).
#pragma once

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
};

/// Where the segment from _fromWorld to _toWorld first enters any of _obstaclesWorld, as a fraction of the way along it.
/// Nothing if it enters none. A segment that only grazes a face or a corner does not count as entering. A segment that
/// starts inside an obstacle enters it at 0; the ship never stands inside one, so a shot never does.
[[nodiscard]] std::optional<float> FirstEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld,
                                              std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept;

/// Shots fly straight at LASER_SPEED_TILES_PER_SECOND along the heading they were fired on. A shot that reaches a
/// station stops there and becomes a hit; one that runs out of time simply ends. Either way it is reported once, in
/// Ended(), for the tick it ended in. Shots pass through
/// ships: in the MVP the laser does no damage, and a ship has nothing to be hit with.
class LaserShots
{
public:
  /// Moves every shot one tick. Shots that ended in the tick before are forgotten first.
  void Step(std::span<const Neuron::WorldRect> _obstaclesWorld);

  /// A new shot from a ship at _shipWorld facing _heading, and its id. It starts LASER_MUZZLE_TILES ahead; if a station is
  /// closer than that, the shot hits it at once and never flies.
  std::uint32_t Fire(Neuron::WorldVector _shipWorld, Neuron::Direction _heading, std::span<const Neuron::WorldRect> _obstaclesWorld);

  [[nodiscard]] const std::vector<ShotState>& Shots() const noexcept
  {
    return m_shots;
  }
  /// The shots that ended this tick: on a station, LASER_HIT_STANDOFF_TILES short of the face it struck, or where they
  /// ran out of time. Their tick is left at 0 for the caller, which owns the clock.
  [[nodiscard]] const std::vector<ShotEnded>& Ended() const noexcept
  {
    return m_ended;
  }

private:
  /// Moves _shot from where it is to _toWorld; false when it hit something, and is gone.
  [[nodiscard]] bool Travel(ShotState& _shot, Neuron::WorldVector _toWorld, std::span<const Neuron::WorldRect> _obstaclesWorld);

  std::vector<ShotState> m_shots;
  std::vector<int> m_ticksLeft; // beside m_shots, index for index
  std::vector<ShotEnded> m_ended;
  std::uint32_t m_nextId = 1;
};

} // namespace Game
