#include "pch.h"

#include "ShipFlight.h"

#include "FlightTuning.h"

namespace Game
{

namespace
{

// Contact tolerance. A ship stopped at an edge sits within float rounding of it, and must not count as overlapping the
// face it rests against, or it would stick there instead of sliding.
constexpr float CONTACT_EPSILON_TILES = 1.0e-4f;

struct Span
{
  float min = 0.0f;
  float max = 0.0f;
};

[[nodiscard]] bool SpansOverlap(Span _a, Span _b) noexcept
{
  return _a.min < _b.max - CONTACT_EPSILON_TILES && _b.min < _a.max - CONTACT_EPSILON_TILES;
}

/// How far the ship can travel along one axis, out of _deltaTiles, before it meets an obstacle or the field's edge.
[[nodiscard]] float ClampMove(Span _shipAlong, Span _shipAcross, float _deltaTiles, std::span<const Neuron::WorldRect> _obstaclesWorld,
                              const Neuron::WorldRect& _fieldWorld, bool _alongX, bool& _outBlocked) noexcept
{
  const auto along = [_alongX](const Neuron::WorldRect& _rect)
  { return _alongX ? Span{_rect.minX, _rect.maxX} : Span{_rect.minY, _rect.maxY}; };
  const auto across = [_alongX](const Neuron::WorldRect& _rect)
  { return _alongX ? Span{_rect.minY, _rect.maxY} : Span{_rect.minX, _rect.maxX}; };

  float deltaTiles = _deltaTiles;
  const auto limit = [&deltaTiles, &_outBlocked](float _allowedTiles)
  {
    if (deltaTiles > 0.0f && _allowedTiles < deltaTiles)
    {
      deltaTiles = std::max(_allowedTiles, 0.0f);
      _outBlocked = true;
    }
    else if (deltaTiles < 0.0f && _allowedTiles > deltaTiles)
    {
      deltaTiles = std::min(_allowedTiles, 0.0f);
      _outBlocked = true;
    }
  };

  for (const Neuron::WorldRect& obstacle : _obstaclesWorld)
  {
    if (!SpansOverlap(_shipAcross, across(obstacle)))
    {
      continue;
    }
    const Span obstacleAlong = along(obstacle);
    if (_deltaTiles > 0.0f && obstacleAlong.min >= _shipAlong.max - CONTACT_EPSILON_TILES)
    {
      limit(obstacleAlong.min - _shipAlong.max);
    }
    else if (_deltaTiles < 0.0f && obstacleAlong.max <= _shipAlong.min + CONTACT_EPSILON_TILES)
    {
      limit(obstacleAlong.max - _shipAlong.min);
    }
  }

  const Span fieldAlong = along(_fieldWorld);
  if (_deltaTiles > 0.0f)
  {
    limit(fieldAlong.max - _shipAlong.max);
  }
  else if (_deltaTiles < 0.0f)
  {
    limit(fieldAlong.min - _shipAlong.min);
  }
  return deltaTiles;
}

} // namespace

Neuron::WorldRect ShipBoundsWorld(Neuron::WorldVector _positionWorld) noexcept
{
  return {_positionWorld.x - SHIP_HALF_EXTENT_TILES, _positionWorld.y - SHIP_HALF_EXTENT_TILES, _positionWorld.x + SHIP_HALF_EXTENT_TILES,
          _positionWorld.y + SHIP_HALF_EXTENT_TILES};
}

ShipFlight::ShipFlight(Neuron::WorldVector _positionWorld, Neuron::Direction _facing) noexcept
  : m_positionWorld(_positionWorld),
    m_facing(_facing)
{
}

void ShipFlight::Step(std::optional<Neuron::Direction> _input, std::span<const Neuron::WorldRect> _obstaclesWorld,
                      const Neuron::WorldRect& _fieldWorld) noexcept
{
  // 1. Turning: the first step is immediate, then one per TURN_STEP_MS, with the remainder carried so the average holds.
  if (_input.has_value() && *_input != m_facing)
  {
    if (m_turnCooldownMs <= 0.0f)
    {
      m_facing = Neuron::TurnToward(m_facing, *_input);
      m_turnCooldownMs += TURN_STEP_MS;
    }
    m_turnCooldownMs -= TICK_MS;
  }
  else
  {
    m_turnCooldownMs = std::max(0.0f, m_turnCooldownMs - TICK_MS);
  }

  // 2. Thrust along the current facing, so a turn carves a curve. 3. The speed cap. 4. Drag when no key is held.
  m_thrusting = _input.has_value();
  if (m_thrusting)
  {
    m_velocityTilesPerSecond = m_velocityTilesPerSecond + Neuron::DirectionVector(m_facing) * (THRUST_TILES_PER_SECOND_SQ * TICK_SECONDS);
    const float speed = Neuron::Length(m_velocityTilesPerSecond);
    if (speed > MAX_SPEED_TILES_PER_SECOND)
    {
      m_velocityTilesPerSecond = m_velocityTilesPerSecond * (MAX_SPEED_TILES_PER_SECOND / speed);
    }
  }
  else
  {
    m_velocityTilesPerSecond = m_velocityTilesPerSecond * std::exp(-DRAG_PER_SECOND * TICK_SECONDS);
    if (Neuron::Length(m_velocityTilesPerSecond) < REST_SPEED_TILES_PER_SECOND)
    {
      m_velocityTilesPerSecond = {};
    }
  }

  // 5. Move on X, then on Y. A blocked axis loses its velocity, so the ship slides along what stopped it.
  Neuron::WorldRect bounds = ShipBoundsWorld(m_positionWorld);
  bool blocked = false;
  const float moveXTiles = ClampMove({bounds.minX, bounds.maxX}, {bounds.minY, bounds.maxY}, m_velocityTilesPerSecond.x * TICK_SECONDS,
                                     _obstaclesWorld, _fieldWorld, true, blocked);
  m_positionWorld.x += moveXTiles;
  if (blocked)
  {
    m_velocityTilesPerSecond.x = 0.0f;
  }

  bounds = ShipBoundsWorld(m_positionWorld);
  blocked = false;
  const float moveYTiles = ClampMove({bounds.minY, bounds.maxY}, {bounds.minX, bounds.maxX}, m_velocityTilesPerSecond.y * TICK_SECONDS,
                                     _obstaclesWorld, _fieldWorld, false, blocked);
  m_positionWorld.y += moveYTiles;
  if (blocked)
  {
    m_velocityTilesPerSecond.y = 0.0f;
  }
}

} // namespace Game
