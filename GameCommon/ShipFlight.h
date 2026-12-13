// The ship's flight model and blocking (Design/MVP-Flight.md §4 and §5), one fixed tick at a time.
#pragma once

#include "Direction.h"
#include "FlightTuning.h"
#include "IsoProjection.h"
#include "RockBlocking.h"

#include <cstdint>
#include <span>

namespace Game
{

/// What the pilot does to the set speed this tick: raise it (W), lower it (S), or leave it where it is.
enum class ThrottleInput : std::uint8_t
{
  Hold,
  Raise,
  Lower
};

/// Which way the pilot turns the nose this tick: A is left, D is right, both or neither is no turn.
enum class TurnInput : std::uint8_t
{
  None,
  Left,
  Right
};

/// A ship's collision square at a position: _halfExtentTiles round it, the Frigate's unless said otherwise.
[[nodiscard]] Neuron::WorldRect ShipBoundsWorld(Neuron::WorldVector _positionWorld,
                                                float _halfExtentTiles = SHIP_HALF_EXTENT_TILES) noexcept;

/// Everything a ShipFlight is: enough to rebuild one exactly, which is what the client's prediction needs
/// (Design/MVP-Combat.md §5). Position and velocity alone are not: the set speed and the turn timer decide the next tick.
struct ShipFlightState
{
  Neuron::WorldVector positionWorld;
  Neuron::WorldVector velocityTilesPerSecond;
  Neuron::Direction facing = Neuron::Direction::D1;
  float speedTilesPerSecond = 0.0f;
  float turnCooldownMs = 0.0f;
};

class ShipFlight
{
public:
  /// A ship whose collision square has _halfExtentTiles: what it stops at stations with.
  ShipFlight(Neuron::WorldVector _positionWorld, Neuron::Direction _facing, float _halfExtentTiles = SHIP_HALF_EXTENT_TILES) noexcept;
  explicit ShipFlight(const ShipFlightState& _state, float _halfExtentTiles = SHIP_HALF_EXTENT_TILES) noexcept;

  /// One tick: turn a step, change the set speed, then fly along the nose on X and on Y, stopping at any obstacle or rock
  /// and sliding along it. Space has no edge: nothing else stops the ship. First, a rock of _rocks that has drifted into
  /// the ship since the last tick pushes it out along the drift, as far as the obstacles let it (ADR-023).
  void Step(ThrottleInput _throttle, TurnInput _turn, std::span<const Neuron::WorldRect> _obstaclesWorld,
            const RockScene& _rocks = {}) noexcept;

  /// Brings the ship to a dead stop where it is: no set speed and no velocity, as after a ram (Design/MVP-Combat.md §3).
  void Stop() noexcept;

  /// Pushes the ship by _offsetWorld, on X and then on Y, stopping at any obstacle as Step does. Facing, set speed and
  /// turn timer are unchanged. A ram separates two ships with it.
  void Displace(Neuron::WorldVector _offsetWorld, std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept;

  [[nodiscard]] Neuron::WorldVector PositionWorld() const noexcept
  {
    return m_positionWorld;
  }
  /// What the ship actually moved this tick, per second: the nose times the set speed, less any axis that was blocked.
  [[nodiscard]] Neuron::WorldVector VelocityTilesPerSecond() const noexcept
  {
    return m_velocityTilesPerSecond;
  }
  /// The speed the pilot has set, which the ship holds with no key down.
  [[nodiscard]] float SpeedTilesPerSecond() const noexcept
  {
    return m_speedTilesPerSecond;
  }
  [[nodiscard]] Neuron::Direction Facing() const noexcept
  {
    return m_facing;
  }
  /// The engine burns whenever the ship has a speed: nothing in space keeps it moving otherwise.
  [[nodiscard]] bool IsThrusting() const noexcept
  {
    return m_speedTilesPerSecond > 0.0f;
  }
  /// The ship's collision square where it is.
  [[nodiscard]] Neuron::WorldRect BoundsWorld() const noexcept
  {
    return ShipBoundsWorld(m_positionWorld, m_halfExtentTiles);
  }
  [[nodiscard]] ShipFlightState State() const noexcept
  {
    return {m_positionWorld, m_velocityTilesPerSecond, m_facing, m_speedTilesPerSecond, m_turnCooldownMs};
  }

private:
  Neuron::WorldVector m_positionWorld;
  Neuron::WorldVector m_velocityTilesPerSecond;
  Neuron::Direction m_facing;
  float m_speedTilesPerSecond = 0.0f;
  float m_turnCooldownMs = 0.0f;
  float m_halfExtentTiles = SHIP_HALF_EXTENT_TILES;
};

} // namespace Game
