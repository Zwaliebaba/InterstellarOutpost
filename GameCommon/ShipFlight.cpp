#include "pch.h"

#include "ShipFlight.h"

#include "FlightTuning.h"
#include "RockBlocking.h"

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

/// How far the ship can travel along one axis, out of _deltaTiles, before it meets an obstacle or a rock of _rocks.
[[nodiscard]] float ClampMove(Span _shipAlong, Span _shipAcross, float _deltaTiles, std::span<const Neuron::WorldRect> _obstaclesWorld,
                              bool _alongX, bool& _outBlocked, const RockScene& _rocks = {}) noexcept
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

  const auto meet = [&](const Neuron::WorldRect& _obstacle)
  {
    if (!SpansOverlap(_shipAcross, across(_obstacle)))
    {
      return;
    }
    const Span obstacleAlong = along(_obstacle);
    if (_deltaTiles > 0.0f && obstacleAlong.min >= _shipAlong.max - CONTACT_EPSILON_TILES)
    {
      limit(obstacleAlong.min - _shipAlong.max);
    }
    else if (_deltaTiles < 0.0f && obstacleAlong.max <= _shipAlong.min + CONTACT_EPSILON_TILES)
    {
      limit(obstacleAlong.max - _shipAlong.min);
    }
  };
  for (const Neuron::WorldRect& obstacle : _obstaclesWorld)
  {
    meet(obstacle);
  }
  // A rock is met as the rectangle that stands for its circle on this move, which the ship meets where it meets the circle.
  if (!_rocks.rocks.empty())
  {
    const Neuron::WorldRect shipWorld = _alongX ? Neuron::WorldRect{_shipAlong.min, _shipAcross.min, _shipAlong.max, _shipAcross.max}
                                                : Neuron::WorldRect{_shipAcross.min, _shipAlong.min, _shipAcross.max, _shipAlong.max};
    for (const Rock& rock : _rocks.rocks)
    {
      meet(
        CircleAsRectAlongAxis(shipWorld, RockPositionWorld(rock, static_cast<double>(_rocks.tick)), RockRadiusTiles(rock.size), _alongX));
    }
  }
  return deltaTiles;
}

} // namespace

Neuron::WorldRect ShipBoundsWorld(Neuron::WorldVector _positionWorld, float _halfExtentTiles) noexcept
{
  return {_positionWorld.x - _halfExtentTiles, _positionWorld.y - _halfExtentTiles, _positionWorld.x + _halfExtentTiles,
          _positionWorld.y + _halfExtentTiles};
}

ShipFlight::ShipFlight(Neuron::WorldVector _positionWorld, Neuron::Direction _facing, float _halfExtentTiles) noexcept
  : m_positionWorld(_positionWorld),
    m_facing(_facing),
    m_halfExtentTiles(_halfExtentTiles)
{
}

ShipFlight::ShipFlight(const ShipFlightState& _state, float _halfExtentTiles) noexcept
  : m_positionWorld(_state.positionWorld),
    m_velocityTilesPerSecond(_state.velocityTilesPerSecond),
    m_facing(_state.facing),
    m_speedTilesPerSecond(_state.speedTilesPerSecond),
    m_turnCooldownMs(_state.turnCooldownMs),
    m_halfExtentTiles(_halfExtentTiles)
{
}

void ShipFlight::Step(ThrottleInput _throttle, TurnInput _turn, std::span<const Neuron::WorldRect> _obstaclesWorld,
                      const RockScene& _rocks) noexcept
{
  // 0. A rock that drifted into the ship since the last tick pushes it out along the drift, without changing its speed
  // or its course. A ship can't push a rock.
  for (const Rock& rock : _rocks.rocks)
  {
    const float pushTiles = PushOutTiles(BoundsWorld(), RockPositionWorld(rock, static_cast<double>(_rocks.tick)),
                                         RockRadiusTiles(rock.size), MVP_BELT.driftDirection);
    if (pushTiles > 0.0f)
    {
      Displace(MVP_BELT.driftDirection * pushTiles, _obstaclesWorld);
    }
  }

  // 1. Turning: the first step is immediate, then one per TURN_STEP_MS while the key is held, with the remainder carried
  // so the average holds. Left is counter-clockwise on screen, which is down the art's numbering.
  if (_turn != TurnInput::None)
  {
    if (m_turnCooldownMs <= 0.0f)
    {
      const int step = _turn == TurnInput::Left ? -1 : 1;
      m_facing = Neuron::DirectionFromIndex(Neuron::DirectionIndex(m_facing) + step);
      m_turnCooldownMs += TURN_STEP_MS;
    }
    m_turnCooldownMs -= TICK_MS;
  }
  else
  {
    m_turnCooldownMs = std::max(0.0f, m_turnCooldownMs - TICK_MS);
  }

  // 2. The set speed: W raises it to the cap, S lowers it to a stop. With neither, it holds. There is no reverse.
  if (_throttle == ThrottleInput::Raise)
  {
    m_speedTilesPerSecond = std::min(m_speedTilesPerSecond + THRUST_TILES_PER_SECOND_SQ * TICK_SECONDS, MAX_SPEED_TILES_PER_SECOND);
  }
  else if (_throttle == ThrottleInput::Lower)
  {
    m_speedTilesPerSecond = std::max(m_speedTilesPerSecond - BRAKE_TILES_PER_SECOND_SQ * TICK_SECONDS, 0.0f);
  }

  // 3. Fly along the nose: no drift, so a turn changes the course at once.
  m_velocityTilesPerSecond = Neuron::DirectionVector(m_facing) * m_speedTilesPerSecond;

  // 4. Move on X, then on Y. A blocked axis loses its velocity, so the ship slides along what stopped it.
  Neuron::WorldRect bounds = BoundsWorld();
  bool blocked = false;
  const float moveXTiles = ClampMove({bounds.minX, bounds.maxX}, {bounds.minY, bounds.maxY}, m_velocityTilesPerSecond.x * TICK_SECONDS,
                                     _obstaclesWorld, true, blocked, _rocks);
  m_positionWorld.x += moveXTiles;
  if (blocked)
  {
    m_velocityTilesPerSecond.x = 0.0f;
  }

  bounds = BoundsWorld();
  blocked = false;
  const float moveYTiles = ClampMove({bounds.minY, bounds.maxY}, {bounds.minX, bounds.maxX}, m_velocityTilesPerSecond.y * TICK_SECONDS,
                                     _obstaclesWorld, false, blocked, _rocks);
  m_positionWorld.y += moveYTiles;
  if (blocked)
  {
    m_velocityTilesPerSecond.y = 0.0f;
  }

  // 5. Nose against something, with nothing to slide along: the ship has stopped, and the set speed goes with it.
  if (m_velocityTilesPerSecond.x == 0.0f && m_velocityTilesPerSecond.y == 0.0f)
  {
    m_speedTilesPerSecond = 0.0f;
  }
}

void ShipFlight::Stop() noexcept
{
  m_speedTilesPerSecond = 0.0f;
  m_velocityTilesPerSecond = {};
}

void ShipFlight::Displace(Neuron::WorldVector _offsetWorld, std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept
{
  Neuron::WorldRect bounds = BoundsWorld();
  bool blocked = false;
  m_positionWorld.x += ClampMove({bounds.minX, bounds.maxX}, {bounds.minY, bounds.maxY}, _offsetWorld.x, _obstaclesWorld, true, blocked);
  bounds = BoundsWorld();
  m_positionWorld.y += ClampMove({bounds.minY, bounds.maxY}, {bounds.minX, bounds.maxX}, _offsetWorld.y, _obstaclesWorld, false, blocked);
}

} // namespace Game
