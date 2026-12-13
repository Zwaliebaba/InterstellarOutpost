#include "pch.h"

#include "SensorRange.h"

#include "CombatTuning.h"

namespace Game
{

namespace
{

constexpr float REACH_TILES = SENSOR_RANGE_TILES + SENSOR_HYSTERESIS_TILES;

/// Whether _observerWorld is within a range whose square is _rangeSquared of _pointWorld. The one place the test is written, so
/// every path rounds it the same way.
[[nodiscard]] bool WithinSquared(Neuron::WorldVector _pointWorld, Neuron::WorldVector _observerWorld, float _rangeSquared) noexcept
{
  const Neuron::WorldVector offset = _pointWorld - _observerWorld;
  return offset.x * offset.x + offset.y * offset.y <= _rangeSquared;
}

[[nodiscard]] SensorReach ReachOfObserver(Neuron::WorldVector _pointWorld, Neuron::WorldVector _observerWorld) noexcept
{
  if (WithinSquared(_pointWorld, _observerWorld, SENSOR_RANGE_TILES * SENSOR_RANGE_TILES))
  {
    return SensorReach::In;
  }
  return WithinSquared(_pointWorld, _observerWorld, REACH_TILES * REACH_TILES) ? SensorReach::Hysteresis : SensorReach::Out;
}

} // namespace

bool InSensorRange(Neuron::WorldVector _pointWorld, std::span<const Neuron::WorldVector> _observersWorld, float _rangeTiles) noexcept
{
  const float rangeSquared = _rangeTiles * _rangeTiles;
  return std::ranges::any_of(_observersWorld, [_pointWorld, rangeSquared](Neuron::WorldVector _observerWorld)
                             { return WithinSquared(_pointWorld, _observerWorld, rangeSquared); });
}

SensorCoverage::SensorCoverage(std::span<const Neuron::WorldVector> _observersWorld)
  : m_grid(REACH_TILES, _observersWorld)
{
}

bool SensorCoverage::InRange(Neuron::WorldVector _pointWorld, float _rangeTiles) const noexcept
{
  const float rangeSquared = _rangeTiles * _rangeTiles;
  return m_grid.VisitNear(_pointWorld, _rangeTiles, [_pointWorld, rangeSquared](std::uint32_t, Neuron::WorldVector _observerWorld)
                          { return WithinSquared(_pointWorld, _observerWorld, rangeSquared); });
}

SensorReach SensorCoverage::ReachOf(Neuron::WorldVector _pointWorld) const noexcept
{
  SensorReach reach = SensorReach::Out;
  m_grid.VisitNear(_pointWorld, REACH_TILES,
                   [_pointWorld, &reach](std::uint32_t, Neuron::WorldVector _observerWorld)
                   {
                     reach = std::max(reach, ReachOfObserver(_pointWorld, _observerWorld));
                     return reach == SensorReach::In;
                   });
  return reach;
}

std::vector<SensorReach> ReachOfContacts(const SensorCoverage& _coverage, std::span<const SensorContact> _contacts)
{
  std::vector<SensorReach> reach;
  reach.reserve(_contacts.size());
  for (const SensorContact& contact : _contacts)
  {
    reach.push_back(_coverage.ReachOf(contact.positionWorld));
  }
  return reach;
}

std::vector<EntityId> UpdateSensed(std::span<const EntityId> _sensedBefore, std::span<const SensorContact> _contacts,
                                   std::span<const SensorReach> _reach, std::span<const Neuron::WorldVector> _extraObserversWorld)
{
  // "Sensed before" is asked only of a contact on the edge, by binary search; the list is in contact order, which is
  // ascending ids for a server, so it is rarely copied to be sorted.
  std::vector<EntityId> sortedBefore;
  std::span<const EntityId> before = _sensedBefore;
  if (!std::ranges::is_sorted(before))
  {
    sortedBefore.assign(before.begin(), before.end());
    std::ranges::sort(sortedBefore);
    before = sortedBefore;
  }

  std::vector<EntityId> sensed;
  for (std::size_t index = 0; index < _contacts.size(); ++index)
  {
    const SensorContact& contact = _contacts[index];
    SensorReach reach = _reach[index];
    for (const Neuron::WorldVector extraWorld : _extraObserversWorld)
    {
      if (reach == SensorReach::In)
      {
        break;
      }
      reach = std::max(reach, ReachOfObserver(contact.positionWorld, extraWorld));
    }
    if (reach == SensorReach::In || (reach == SensorReach::Hysteresis && std::ranges::binary_search(before, contact.id)))
    {
      sensed.push_back(contact.id);
    }
  }
  return sensed;
}

std::vector<EntityId> UpdateSensed(std::span<const EntityId> _sensedBefore, std::span<const SensorContact> _contacts,
                                   std::span<const Neuron::WorldVector> _observersWorld)
{
  return UpdateSensed(_sensedBefore, _contacts, ReachOfContacts(SensorCoverage(_observersWorld), _contacts));
}

} // namespace Game
