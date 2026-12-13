#include "pch.h"

#include "SimulatedPilot.h"

#include "Direction.h"
#include "FlightTuning.h"

namespace Game
{

namespace
{

constexpr int HOLD_MIN_TICKS = 1 * TICKS_PER_SECOND;
constexpr int HOLD_MAX_TICKS = 4 * TICKS_PER_SECOND;

/// A steering point this close is reached, and the pilot picks another.
constexpr float ARRIVE_TILES = 2.0f;

/// The slowest set speed the pilot picks: below it a ship barely gets anywhere.
constexpr float MIN_TARGET_SPEED_TILES_PER_SECOND = 1.0f;

/// How far the speed may be from the setting before the throttle moves: a little over one tick's change of either kind.
constexpr float SPEED_SLACK_TILES_PER_SECOND = 0.15f;

/// Half a facing step: the cosine of 11.25 degrees. A ship whose bearing from the nose has at least this cosine is ahead.
constexpr float HALF_STEP_COSINE = 0.98078528f;

constexpr float LASER_RANGE_TILES = static_cast<float>(LASER_LIFETIME_TICKS) * LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS;

[[nodiscard]] float Dot(Neuron::WorldVector _a, Neuron::WorldVector _b) noexcept
{
  return _a.x * _b.x + _a.y * _b.y;
}

/// The direction of the sixteen whose vector lies closest to _offsetWorld, or _current for no offset.
[[nodiscard]] Neuron::Direction FacingToward(Neuron::WorldVector _offsetWorld, Neuron::Direction _current) noexcept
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

/// The turn that gets from _current to _desired in the fewest steps. Right is clockwise on screen, up the art's numbering;
/// half way round, it turns right.
[[nodiscard]] TurnInput TurnToward(Neuron::Direction _current, Neuron::Direction _desired) noexcept
{
  const int clockwiseSteps =
    ((Neuron::DirectionIndex(_desired) - Neuron::DirectionIndex(_current)) % Neuron::DIRECTION_COUNT + Neuron::DIRECTION_COUNT) %
    Neuron::DIRECTION_COUNT;
  if (clockwiseSteps == 0)
  {
    return TurnInput::None;
  }
  return clockwiseSteps <= Neuron::DIRECTION_COUNT / 2 ? TurnInput::Right : TurnInput::Left;
}

} // namespace

SimulatedPilot::SimulatedPilot(std::uint64_t _seed, const Neuron::WorldRect& _areaWorld) noexcept
  : m_areaWorld(_areaWorld),
    m_randomState(_seed),
    m_targetWorld{(_areaWorld.minX + _areaWorld.maxX) * 0.5f, (_areaWorld.minY + _areaWorld.maxY) * 0.5f}
{
}

std::uint64_t SimulatedPilot::NextRandom() noexcept
{
  // SplitMix64: a fixed, portable sequence for a given seed.
  m_randomState += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = m_randomState;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

float SimulatedPilot::NextUnit() noexcept
{
  // The top 24 bits fit a float exactly, so the result is below 1 and the same everywhere.
  return static_cast<float>(NextRandom() >> 40) / 16777216.0f;
}

Neuron::WorldVector SimulatedPilot::RandomPointWorld() noexcept
{
  const float x = m_areaWorld.minX + NextUnit() * (m_areaWorld.maxX - m_areaWorld.minX);
  const float y = m_areaWorld.minY + NextUnit() * (m_areaWorld.maxY - m_areaWorld.minY);
  return {x, y};
}

void SimulatedPilot::RenewThrottle() noexcept
{
  m_targetSpeedTilesPerSecond =
    MIN_TARGET_SPEED_TILES_PER_SECOND + NextUnit() * (MAX_SPEED_TILES_PER_SECOND - MIN_TARGET_SPEED_TILES_PER_SECOND);
  m_holdTicksLeft = HOLD_MIN_TICKS + static_cast<int>(NextRandom() % static_cast<std::uint64_t>(HOLD_MAX_TICKS - HOLD_MIN_TICKS + 1));
}

ShipCommand SimulatedPilot::Next(const SectorSnapshot& _latest) noexcept
{
  ShipCommand command;
  if (_latest.ownShipId == 0)
  {
    return command;
  }
  const ShipFlightState& own = _latest.ownShip;

  // A new setting and a new point when the hold has run out, and a new point alone when this one is reached. The point is
  // always inside the area, so a pilot outside it steers back in by flying to it.
  --m_holdTicksLeft;
  if (m_holdTicksLeft <= 0)
  {
    RenewThrottle();
    m_targetWorld = RandomPointWorld();
  }
  else if (Neuron::Length(m_targetWorld - own.positionWorld) <= ARRIVE_TILES)
  {
    m_targetWorld = RandomPointWorld();
  }

  const Neuron::Direction desired = FacingToward(m_targetWorld - own.positionWorld, own.facing);
  command.turn = TurnToward(own.facing, desired);

  if (own.speedTilesPerSecond < m_targetSpeedTilesPerSecond - SPEED_SLACK_TILES_PER_SECOND)
  {
    command.throttle = ThrottleInput::Raise;
  }
  else if (own.speedTilesPerSecond > m_targetSpeedTilesPerSecond + SPEED_SLACK_TILES_PER_SECOND)
  {
    command.throttle = ThrottleInput::Lower;
  }

  const Neuron::WorldVector noseWorld = Neuron::DirectionVector(own.facing);
  for (const SensedShip& ship : _latest.ships)
  {
    if (ship.id == _latest.ownShipId)
    {
      continue;
    }
    const Neuron::WorldVector offsetWorld = ship.positionWorld - own.positionWorld;
    const float distanceTiles = Neuron::Length(offsetWorld);
    if (distanceTiles <= LASER_RANGE_TILES && Dot(noseWorld, offsetWorld) >= HALF_STEP_COSINE * distanceTiles)
    {
      command.fire = true;
      break;
    }
  }
  return command;
}

} // namespace Game
