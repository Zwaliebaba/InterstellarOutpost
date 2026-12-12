// The ship's flight model and blocking (Design/MVP-Flight.md §4 and §5), one fixed tick at a time.
#pragma once

#include "Direction.h"
#include "IsoProjection.h"

#include <optional>
#include <span>

namespace Game
{

/// The ship's collision square at a position: half-extent SHIP_HALF_EXTENT_TILES round it.
[[nodiscard]] Neuron::WorldRect ShipBoundsWorld(Neuron::WorldVector _positionWorld) noexcept;

class ShipFlight
{
public:
  ShipFlight(Neuron::WorldVector _positionWorld, Neuron::Direction _facing) noexcept;

  /// One tick: turn a step toward _input, thrust along the facing, cap, drag, then move on X and on Y, stopping at any
  /// obstacle or the edge of _fieldWorld and sliding along it.
  void Step(std::optional<Neuron::Direction> _input, std::span<const Neuron::WorldRect> _obstaclesWorld,
            const Neuron::WorldRect& _fieldWorld) noexcept;

  [[nodiscard]] Neuron::WorldVector PositionWorld() const noexcept
  {
    return m_positionWorld;
  }
  [[nodiscard]] Neuron::WorldVector VelocityTilesPerSecond() const noexcept
  {
    return m_velocityTilesPerSecond;
  }
  [[nodiscard]] Neuron::Direction Facing() const noexcept
  {
    return m_facing;
  }
  [[nodiscard]] bool IsThrusting() const noexcept
  {
    return m_thrusting;
  }

private:
  Neuron::WorldVector m_positionWorld;
  Neuron::WorldVector m_velocityTilesPerSecond;
  Neuron::Direction m_facing;
  float m_turnCooldownMs = 0.0f;
  bool m_thrusting = false;
};

} // namespace Game
