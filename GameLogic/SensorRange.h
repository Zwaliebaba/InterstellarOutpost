// What a side's sensors reach: which ships a player is sent, and which events (Design.md, Sensors; ADR-010).
#pragma once

#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "SpatialGrid.h"

#include <cstdint>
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

/// How near a point is to a side's observers, in the two ranges the sensors have.
enum class SensorReach : std::uint8_t
{
  Out,        // beyond SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES of every observer
  Hysteresis, // within that of one, but within SENSOR_RANGE_TILES of none
  In          // within SENSOR_RANGE_TILES of one
};

/// The observers of one side, indexed so that a point is tested only against the observers near it. The answers are those of
/// InSensorRange over all of them, found without looking at the far ones. It is built once a tick and shared by every player of
/// the side.
class SensorCoverage
{
public:
  SensorCoverage() = default;

  explicit SensorCoverage(std::span<const Neuron::WorldVector> _observersWorld);

  /// InSensorRange of _pointWorld against these observers, for a _rangeTiles of at most
  /// SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES (a larger one is still right, only slower).
  [[nodiscard]] bool InRange(Neuron::WorldVector _pointWorld, float _rangeTiles) const noexcept;

  /// Which of the two ranges _pointWorld is within.
  [[nodiscard]] SensorReach ReachOf(Neuron::WorldVector _pointWorld) const noexcept;

private:
  SpatialGrid m_grid;
};

/// The reach of every one of _contacts, in order.
[[nodiscard]] std::vector<SensorReach> ReachOfContacts(const SensorCoverage& _coverage, std::span<const SensorContact> _contacts);

/// Which of _contacts a side senses now, from what it sensed before and from how near each is to its observers
/// (_reach, one per contact, in order). A contact comes into range within SENSOR_RANGE_TILES of any observer, and once in,
/// stays until it is beyond SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES of all of them, so a ship on the edge doesn't
/// flicker. _extraObserversWorld are observers of this side alone, such as the place a player's ship was lost: a contact's
/// reach is the nearer of _reach and theirs. The result is in the order of _contacts.
[[nodiscard]] std::vector<EntityId> UpdateSensed(std::span<const EntityId> _sensedBefore, std::span<const SensorContact> _contacts,
                                                 std::span<const SensorReach> _reach,
                                                 std::span<const Neuron::WorldVector> _extraObserversWorld = {});

/// UpdateSensed with every one of _observersWorld as an observer.
[[nodiscard]] std::vector<EntityId> UpdateSensed(std::span<const EntityId> _sensedBefore, std::span<const SensorContact> _contacts,
                                                 std::span<const Neuron::WorldVector> _observersWorld);

} // namespace Game
