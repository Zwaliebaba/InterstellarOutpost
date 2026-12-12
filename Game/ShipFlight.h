// The ship's flight model and blocking (Design/MVP-Flight.md §4 and §5), one fixed tick at a time.
#pragma once

#include "Direction.h"
#include "IsoProjection.h"

#include <optional>
#include <span>

namespace Game
{

/// The ship's collision square at a position: half-extent SHIP_HALF_EXTENT_TILES round it.
[[nodiscard]] Engine::WorldRect ShipBoundsWorld(Engine::WorldVector _positionWorld) noexcept;

class ShipFlight
{
public:
  ShipFlight(Engine::WorldVector _positionWorld, Engine::Direction _facing) noexcept;

  /// One tick: turn a step toward _input, thrust along the facing, cap, drag, then move on X and on Y, stopping at any
  /// obstacle or the edge of _fieldWorld and sliding along it.
  void Step(std::optional<Engine::Direction> _input, std::span<const Engine::WorldRect> _obstaclesWorld,
            const Engine::WorldRect& _fieldWorld) noexcept;

  [[nodiscard]] Engine::WorldVector PositionWorld() const noexcept
  {
    return m_positionWorld;
  }
  [[nodiscard]] Engine::WorldVector VelocityTilesPerSecond() const noexcept
  {
    return m_velocityTilesPerSecond;
  }
  [[nodiscard]] Engine::Direction Facing() const noexcept
  {
    return m_facing;
  }
  [[nodiscard]] bool IsThrusting() const noexcept
  {
    return m_thrusting;
  }

private:
  Engine::WorldVector m_positionWorld;
  Engine::WorldVector m_velocityTilesPerSecond;
  Engine::Direction m_facing;
  float m_turnCooldownMs = 0.0f;
  bool m_thrusting = false;
};

} // namespace Game
