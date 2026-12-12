#include "pch.h"

#include "PredictedShot.h"

#include "FlightTuning.h"
#include "SegmentSweep.h"

namespace Game
{

PredictedShot PredictShot(std::uint32_t _tick, std::uint32_t _sequence, Neuron::WorldVector _shipWorld, Neuron::Direction _heading,
                          std::span<const Neuron::WorldRect> _stationsWorld) noexcept
{
  constexpr float TILES_PER_TICK = LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS;
  const Neuron::WorldVector directionWorld = Neuron::DirectionVector(_heading);

  PredictedShot predicted;
  predicted.shot = {_tick, 0, 0, _sequence, _shipWorld + directionWorld * LASER_MUZZLE_TILES, _heading};
  predicted.endTicksInFlight = static_cast<float>(LASER_LIFETIME_TICKS);

  // From the ship, not the muzzle: the server sweeps the step out to the muzzle too, so a station in between is struck.
  const float pathTiles = LASER_MUZZLE_TILES + TILES_PER_TICK * static_cast<float>(LASER_LIFETIME_TICKS);
  const std::optional<float> entry = FirstEntry(_shipWorld, _shipWorld + directionWorld * pathTiles, _stationsWorld);
  if (entry.has_value())
  {
    const float contactTiles = *entry * pathTiles;
    predicted.endTicksInFlight = std::max(0.0f, (contactTiles - LASER_MUZZLE_TILES) / TILES_PER_TICK);
    predicted.endsOnStation = true;
    predicted.hitWorld = _shipWorld + directionWorld * (contactTiles - LASER_HIT_STANDOFF_TILES);
  }
  return predicted;
}

} // namespace Game
