#include "pch.h"

#include "PredictedShot.h"

#include "FlightTuning.h"
#include "SegmentSweep.h"

namespace Game
{

PredictedShot PredictShot(std::uint32_t _tick, std::uint32_t _sequence, Neuron::WorldVector _shipWorld, Neuron::Direction _heading,
                          std::span<const Neuron::WorldRect> _stationsWorld, const RockScene& _rocks) noexcept
{
  constexpr float TILES_PER_TICK = LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS;
  const Neuron::WorldVector directionWorld = Neuron::DirectionVector(_heading);

  PredictedShot predicted;
  predicted.shot = {_tick, 0, 0, _sequence, _shipWorld + directionWorld * LASER_MUZZLE_TILES, _heading};
  predicted.endTicksInFlight = static_cast<float>(LASER_LIFETIME_TICKS);

  // From the ship, not the muzzle: the server sweeps the step out to the muzzle too, so a station in between is struck.
  const float pathTiles = LASER_MUZZLE_TILES + TILES_PER_TICK * static_cast<float>(LASER_LIFETIME_TICKS);
  const std::optional<float> entry = FirstEntry(_shipWorld, _shipWorld + directionWorld * pathTiles, _stationsWorld);
  std::optional<float> contactTiles;
  if (entry.has_value())
  {
    contactTiles = *entry * pathTiles;
  }
  // Rocks move, so each step is swept against them where they are on its tick: the muzzle step on the firing tick, then one
  // tick's flight on each tick after. The first step that enters one ends it, unless a station is entered first.
  if (!_rocks.rocks.empty())
  {
    for (int step = 0; step <= LASER_LIFETIME_TICKS; ++step)
    {
      const float fromTiles = step == 0 ? 0.0f : LASER_MUZZLE_TILES + TILES_PER_TICK * static_cast<float>(step - 1);
      const float toTiles = step == 0 ? LASER_MUZZLE_TILES : fromTiles + TILES_PER_TICK;
      if (contactTiles.has_value() && *contactTiles <= fromTiles)
      {
        break;
      }
      const std::optional<float> rockEntry = FirstRockEntry(_shipWorld + directionWorld * fromTiles, _shipWorld + directionWorld * toTiles,
                                                            {_rocks.rocks, _rocks.tick + static_cast<std::uint32_t>(step)});
      if (rockEntry.has_value())
      {
        const float rockContactTiles = fromTiles + *rockEntry * (toTiles - fromTiles);
        if (!contactTiles.has_value() || rockContactTiles < *contactTiles)
        {
          contactTiles = rockContactTiles;
        }
        break;
      }
    }
  }
  if (contactTiles.has_value())
  {
    predicted.endTicksInFlight = std::max(0.0f, (*contactTiles - LASER_MUZZLE_TILES) / TILES_PER_TICK);
    predicted.endsOnStation = true;
    predicted.hitWorld = _shipWorld + directionWorld * (*contactTiles - LASER_HIT_STANDOFF_TILES);
  }
  return predicted;
}

} // namespace Game
