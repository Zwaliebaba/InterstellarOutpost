#include "pch.h"

#include "CombatTuning.h"
#include "DroneRoutes.h"
#include "SafeZones.h"
#include "StationField.h"

#include <algorithm>
#include <cmath>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The Starbase's footprint, from the placement table.
[[nodiscard]] Neuron::WorldRect StarbaseWorld()
{
  const auto placement = std::ranges::find(Game::STATION_PLACEMENTS, Game::STARBASE_SPRITE_PATH, &Game::StationPlacement::spritePath);
  Assert::IsTrue(placement != Game::STATION_PLACEMENTS.end());
  return Game::FootprintWorld(*placement);
}

/// How far _pointWorld is from _rect: 0 inside it.
[[nodiscard]] float DistanceToRectTiles(Neuron::WorldVector _pointWorld, const Neuron::WorldRect& _rect)
{
  const float offsetX = std::max({_rect.minX - _pointWorld.x, 0.0f, _pointWorld.x - _rect.maxX});
  const float offsetY = std::max({_rect.minY - _pointWorld.y, 0.0f, _pointWorld.y - _rect.maxY});
  return std::sqrt(offsetX * offsetX + offsetY * offsetY);
}

} // namespace

TEST_CLASS(DroneRoutesTests)
{
public:
  TEST_METHOD(EveryDroneRouteStaysOutsideTheZoneByATileAndThreeTilesFromEveryStation)
  {
    const Game::SafeZones zones = Game::MvpSafeZones();
    const Neuron::WorldRect starbase = StarbaseWorld();
    for (const auto& route : Game::DRONE_ROUTES)
    {
      for (std::size_t index = 0; index < route.size(); ++index)
      {
        const Neuron::WorldVector fromWorld = route[index];
        const Neuron::WorldVector legWorld = route[(index + 1) % route.size()] - fromWorld;
        for (int step = 0; step <= 100; ++step)
        {
          const Neuron::WorldVector pointWorld = fromWorld + legWorld * (static_cast<float>(step) / 100.0f);
          Assert::IsFalse(zones.InSafeZone(pointWorld));
          Assert::IsTrue(DistanceToRectTiles(pointWorld, starbase) >= Game::SAFE_ZONE_TILES + 1.0f);
          for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
          {
            Assert::IsTrue(DistanceToRectTiles(pointWorld, Game::FootprintWorld(placement)) >= 3.0f);
          }
        }
      }
    }
  }
};

} // namespace GameLogicTests
