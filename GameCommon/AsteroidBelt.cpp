#include "pch.h"

#include "AsteroidBelt.h"

#include "FlightTuning.h"

namespace Game
{

Neuron::WorldVector BeltDriftPerTickWorld() noexcept
{
  return MVP_BELT.driftDirection * (BELT_DRIFT_TILES_PER_SECOND * TICK_SECONDS);
}

Neuron::WorldVector RockPositionWorld(const Rock& _rock, double _tick) noexcept
{
  // The elapsed ticks are a whole number for a server tick, exact in a float for the 4 minutes a rock spends in the belt.
  const auto elapsedTicks = static_cast<float>(_tick - static_cast<double>(_rock.entryTick));
  return _rock.entryWorld + BeltDriftPerTickWorld() * elapsedTicks;
}

Neuron::WorldVector BeltPointWorld(const BeltShape& _belt, float _alongTiles, float _acrossTiles) noexcept
{
  const Neuron::WorldVector acrossDirection{-_belt.driftDirection.y, _belt.driftDirection.x};
  return _belt.upstreamWorld + _belt.driftDirection * _alongTiles + acrossDirection * _acrossTiles;
}

float AlongBeltTiles(const BeltShape& _belt, Neuron::WorldVector _pointWorld) noexcept
{
  const Neuron::WorldVector offsetWorld = _pointWorld - _belt.upstreamWorld;
  return offsetWorld.x * _belt.driftDirection.x + offsetWorld.y * _belt.driftDirection.y;
}

bool HasLeftBelt(const Rock& _rock, std::uint32_t _tick) noexcept
{
  return AlongBeltTiles(MVP_BELT, RockPositionWorld(_rock, static_cast<double>(_tick))) >= MVP_BELT.lengthTiles;
}

RockSize RockSizeForOre(int _oreLeft) noexcept
{
  if (_oreLeft < ROCK_SMALL_BELOW_ORE)
  {
    return RockSize::Small;
  }
  return _oreLeft < ROCK_MEDIUM_BELOW_ORE ? RockSize::Medium : RockSize::Large;
}

int RockFullOre(RockSize _size) noexcept
{
  switch (_size)
  {
  case RockSize::Large:
    return ROCK_ORE_LARGE;
  case RockSize::Medium:
    return ROCK_ORE_MEDIUM;
  case RockSize::Small:
    break;
  }
  return ROCK_ORE_SMALL;
}

float RockRadiusTiles(RockSize _size) noexcept
{
  switch (_size)
  {
  case RockSize::Large:
    return ROCK_RADIUS_LARGE_TILES;
  case RockSize::Medium:
    return ROCK_RADIUS_MEDIUM_TILES;
  case RockSize::Small:
    break;
  }
  return ROCK_RADIUS_SMALL_TILES;
}

} // namespace Game
