// What a side's sensors reach: which ships a player is sent, and which events (Design.md, Sensors; ADR-010).
#pragma once

#include "FlightProtocol.h"
#include "IsoProjection.h"

#include <span>
#include <vector>

namespace Game
{

/// A ship the sensors could pick up: who it is and where.
struct SensorContact
{
  EntityId id = 0;
  Neuron::WorldVector positionWorld;
};

/// True when _pointWorld is within _rangeTiles of any of _observersWorld, the edge included.
[[nodiscard]] bool InSensorRange(Neuron::WorldVector _pointWorld, std::span<const Neuron::WorldVector> _observersWorld,
                                 float _rangeTiles) noexcept;

/// Which of _contacts a side senses now, from what it sensed before. A contact comes into range within
/// SENSOR_RANGE_TILES of any observer, and once in, stays until it is beyond SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES
/// of all of them, so a ship on the edge doesn't flicker. The result is in the order of _contacts.
[[nodiscard]] std::vector<EntityId> UpdateSensed(std::span<const EntityId> _sensedBefore, std::span<const SensorContact> _contacts,
                                                 std::span<const Neuron::WorldVector> _observersWorld);

} // namespace Game
