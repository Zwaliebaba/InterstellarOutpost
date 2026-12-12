#include "pch.h"

#include "OrderPilot.h"

#include "CombatTuning.h"
#include "FlightTuning.h"

#include <numbers>

namespace Game
{

namespace
{

constexpr float HALF_STEP_DEGREES = 180.0f / static_cast<float>(Neuron::DIRECTION_COUNT);
constexpr float LASER_RANGE_TILES = LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS * static_cast<float>(LASER_LIFETIME_TICKS);

[[nodiscard]] float Dot(Neuron::WorldVector _a, Neuron::WorldVector _b) noexcept
{
  return _a.x * _b.x + _a.y * _b.y;
}

/// How far a ship flying at _speedTilesPerSecond goes before S brings it to a stop.
[[nodiscard]] float StoppingTiles(float _speedTilesPerSecond) noexcept
{
  return _speedTilesPerSecond * _speedTilesPerSecond / (2.0f * BRAKE_TILES_PER_SECOND_SQ);
}

/// Fly toward _pointWorld and be stopped by the time it is _stopShortTiles away. Far from the point, a ship already within
/// half a step and the slack of the bearing flies on, so it doesn't flick between two facings while the bearing lies
/// between them; near it, it turns to the nearest facing every time.
[[nodiscard]] ShipCommand SteerTo(const ShipFlightState& _ship, Neuron::WorldVector _pointWorld, float _stopShortTiles) noexcept
{
  const Neuron::WorldVector offsetWorld = _pointWorld - _ship.positionWorld;
  const float distanceTiles = Neuron::Length(offsetWorld);
  const float offDegrees = DegreesOffNose(_ship.facing, offsetWorld);
  const bool slack = distanceTiles > STEER_SLACK_MIN_TILES;

  ShipCommand command;
  const Neuron::Direction desired = FacingToward(offsetWorld, _ship.facing);
  if (slack ? offDegrees > HALF_STEP_DEGREES + STEER_SLACK_DEGREES : desired != _ship.facing)
  {
    command.turn = TurnToward(_ship.facing, desired);
  }

  // Slow down to turn when more than a step off, and to stop in time; otherwise open up.
  const float remainingTiles = distanceTiles - _stopShortTiles;
  const float nextTickTiles = _ship.speedTilesPerSecond * TICK_SECONDS;
  if (offDegrees > 2.0f * HALF_STEP_DEGREES + STEER_SLACK_DEGREES ||
      remainingTiles <= StoppingTiles(_ship.speedTilesPerSecond) + nextTickTiles)
  {
    command.throttle = ThrottleInput::Lower;
  }
  else
  {
    command.throttle = ThrottleInput::Raise;
  }
  return command;
}

[[nodiscard]] ShipCommand Stop() noexcept
{
  ShipCommand command;
  command.throttle = ThrottleInput::Lower;
  return command;
}

} // namespace

Neuron::Direction FacingToward(Neuron::WorldVector _offsetWorld, Neuron::Direction _current) noexcept
{
  if (_offsetWorld.x == 0.0f && _offsetWorld.y == 0.0f)
  {
    return _current;
  }
  Neuron::Direction best = _current;
  float bestDot = -2.0f;
  for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
  {
    const Neuron::Direction candidate = Neuron::DirectionFromIndex(index);
    const float dot = Dot(Neuron::DirectionVector(candidate), _offsetWorld);
    if (dot > bestDot)
    {
      bestDot = dot;
      best = candidate;
    }
  }
  return best;
}

TurnInput TurnToward(Neuron::Direction _current, Neuron::Direction _desired) noexcept
{
  // Right is clockwise on screen, up the art's numbering (ShipFlight.cpp).
  const int clockwiseSteps =
    ((Neuron::DirectionIndex(_desired) - Neuron::DirectionIndex(_current)) % Neuron::DIRECTION_COUNT + Neuron::DIRECTION_COUNT) %
    Neuron::DIRECTION_COUNT;
  if (clockwiseSteps == 0)
  {
    return TurnInput::None;
  }
  return clockwiseSteps <= Neuron::DIRECTION_COUNT / 2 ? TurnInput::Right : TurnInput::Left;
}

float DegreesOffNose(Neuron::Direction _facing, Neuron::WorldVector _offsetWorld) noexcept
{
  const float lengthTiles = Neuron::Length(_offsetWorld);
  if (lengthTiles == 0.0f)
  {
    return 0.0f;
  }
  const float cosine = std::clamp(Dot(Neuron::DirectionVector(_facing), _offsetWorld) / lengthTiles, -1.0f, 1.0f);
  return std::acos(cosine) * 180.0f / std::numbers::pi_v<float>;
}

OrderPilot::OrderPilot(Order _order)
  : m_order(std::move(_order))
{
}

void OrderPilot::SetOrder(Order _order)
{
  m_order = std::move(_order);
  m_done = false;
}

ShipCommand OrderPilot::NextCommand(const ShipFlightState& _ship, const ShipLookup& _findShip)
{
  if (auto* moveTo = std::get_if<MoveToOrder>(&m_order))
  {
    if (m_done || Neuron::Length(moveTo->pointWorld - _ship.positionWorld) <= ARRIVE_TILES)
    {
      m_done = true;
      return Stop();
    }
    return SteerTo(_ship, moveTo->pointWorld, 0.0f);
  }

  if (auto* patrol = std::get_if<PatrolOrder>(&m_order))
  {
    if (patrol->pointsWorld.empty())
    {
      return Stop();
    }
    patrol->nextIndex %= patrol->pointsWorld.size();
    if (Neuron::Length(patrol->pointsWorld[patrol->nextIndex] - _ship.positionWorld) <= ARRIVE_TILES)
    {
      patrol->nextIndex = (patrol->nextIndex + 1) % patrol->pointsWorld.size();
    }
    return SteerTo(_ship, patrol->pointsWorld[patrol->nextIndex], 0.0f);
  }

  if (const auto* attack = std::get_if<AttackOrder>(&m_order))
  {
    const std::optional<ShipSighting> target = _findShip(attack->targetId);
    if (!target.has_value())
    {
      m_done = true;
      return Stop();
    }
    const Neuron::WorldVector offsetWorld = target->positionWorld - _ship.positionWorld;
    const float distanceTiles = Neuron::Length(offsetWorld);
    // Close to the attack range by steering at the target, but always aim precisely: the gun has no slack.
    ShipCommand command = SteerTo(_ship, target->positionWorld, ATTACK_RANGE_TILES);
    const Neuron::Direction desired = FacingToward(offsetWorld, _ship.facing);
    command.turn = TurnToward(_ship.facing, desired);
    if (distanceTiles <= ATTACK_RANGE_TILES)
    {
      command.throttle = ThrottleInput::Lower;
    }
    command.fire = DegreesOffNose(_ship.facing, offsetWorld) <= HALF_STEP_DEGREES && distanceTiles <= LASER_RANGE_TILES;
    return command;
  }

  const auto& follow = std::get<FollowOrder>(m_order);
  const std::optional<ShipSighting> leader = _findShip(follow.leaderId);
  if (!leader.has_value())
  {
    return Stop();
  }
  const Neuron::WorldVector stationWorld = leader->positionWorld - Neuron::DirectionVector(leader->facing) * FOLLOW_TILES;
  if (Neuron::Length(stationWorld - _ship.positionWorld) <= ARRIVE_TILES)
  {
    ShipCommand command = Stop();
    command.turn = TurnToward(_ship.facing, leader->facing);
    return command;
  }
  return SteerTo(_ship, stationWorld, 0.0f);
}

} // namespace Game
