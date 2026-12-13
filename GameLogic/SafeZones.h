// The safe zones of a sector: places where nobody damages or is damaged (Design/MVP-Network.md §4; ADR-017).
#pragma once

#include "IsoProjection.h"

#include <cstddef>
#include <vector>

namespace Game
{

/// The safe zones of one sector. Each is a station's footprint grown by SAFE_ZONE_TILES: a point is inside when its distance
/// from the footprint is SAFE_ZONE_TILES or less, so the zone is the footprint with rounded corners. Nothing marks its edge.
class SafeZones
{
public:
  SafeZones() = default;

  /// One zone round each of _footprintsWorld.
  explicit SafeZones(std::vector<Neuron::WorldRect> _footprintsWorld);

  /// True when _pointWorld is inside any zone, on its edge included.
  [[nodiscard]] bool InSafeZone(Neuron::WorldVector _pointWorld) const noexcept;

  [[nodiscard]] std::size_t Count() const noexcept
  {
    return m_footprintsWorld.size();
  }

private:
  std::vector<Neuron::WorldRect> m_footprintsWorld;
};

/// The MVP field's safe zones: the one round the Starbase's footprint, taken from the station placements.
[[nodiscard]] SafeZones MvpSafeZones();

} // namespace Game
