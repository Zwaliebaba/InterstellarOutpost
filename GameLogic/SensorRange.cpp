#include "pch.h"

#include "SensorRange.h"

#include "CombatTuning.h"

namespace Game
{

bool InSensorRange(Neuron::WorldVector _pointWorld, std::span<const Neuron::WorldVector> _observersWorld, float _rangeTiles) noexcept
{
  const float rangeSquared = _rangeTiles * _rangeTiles;
  return std::ranges::any_of(_observersWorld,
                             [_pointWorld, rangeSquared](Neuron::WorldVector _observerWorld)
                             {
                               const Neuron::WorldVector offset = _pointWorld - _observerWorld;
                               return offset.x * offset.x + offset.y * offset.y <= rangeSquared;
                             });
}

std::vector<EntityId> UpdateSensed(std::span<const EntityId> _sensedBefore, std::span<const SensorContact> _contacts,
                                   std::span<const Neuron::WorldVector> _observersWorld)
{
  std::vector<EntityId> sensed;
  for (const SensorContact& contact : _contacts)
  {
    const bool wasSensed = std::ranges::find(_sensedBefore, contact.id) != _sensedBefore.end();
    const float rangeTiles = wasSensed ? SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES : SENSOR_RANGE_TILES;
    if (InSensorRange(contact.positionWorld, _observersWorld, rangeTiles))
    {
      sensed.push_back(contact.id);
    }
  }
  return sensed;
}

} // namespace Game
