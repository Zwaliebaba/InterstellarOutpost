#include "pch.h"

#include "SafeZones.h"

#include "CombatTuning.h"
#include "StationField.h"

#include <algorithm>
#include <utility>

namespace Game
{

SafeZones::SafeZones(std::vector<Neuron::WorldRect> _footprintsWorld)
  : m_footprintsWorld(std::move(_footprintsWorld))
{
}

bool SafeZones::InSafeZone(Neuron::WorldVector _pointWorld) const noexcept
{
  for (const Neuron::WorldRect& footprint : m_footprintsWorld)
  {
    // The offset to the nearest point of the rectangle: zero along an axis the point is within.
    const float offsetX = std::max({footprint.minX - _pointWorld.x, 0.0f, _pointWorld.x - footprint.maxX});
    const float offsetY = std::max({footprint.minY - _pointWorld.y, 0.0f, _pointWorld.y - footprint.maxY});
    if (offsetX * offsetX + offsetY * offsetY <= SAFE_ZONE_TILES * SAFE_ZONE_TILES)
    {
      return true;
    }
  }
  return false;
}

SafeZones MvpSafeZones()
{
  std::vector<Neuron::WorldRect> footprintsWorld;
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    if (placement.spritePath == STARBASE_SPRITE_PATH)
    {
      footprintsWorld.push_back(FootprintWorld(placement));
    }
  }
  return SafeZones(std::move(footprintsWorld));
}

} // namespace Game
