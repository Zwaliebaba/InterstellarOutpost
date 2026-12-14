#include "pch.h"

#include "CombatTuning.h"
#include "DroneRoutes.h"
#include "FlightTuning.h"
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

TEST_CLASS(SafeZonesTests)
{
public:
  TEST_METHOD(NoZonesMeansNowhereIsSafe)
  {
    const Game::SafeZones none;
    Assert::AreEqual(std::size_t{0}, none.Count());
    Assert::IsFalse(none.InSafeZone({40.0f, 25.0f}));
  }

  TEST_METHOD(EverywhereInsideTheFootprintIsInside)
  {
    const Neuron::WorldRect starbase = StarbaseWorld();
    const Game::SafeZones zones({starbase});
    Assert::IsTrue(zones.InSafeZone({(starbase.minX + starbase.maxX) / 2.0f, (starbase.minY + starbase.maxY) / 2.0f}));
    Assert::IsTrue(zones.InSafeZone({starbase.minX, starbase.minY}));
    Assert::IsTrue(zones.InSafeZone({starbase.maxX, starbase.maxY}));
  }

  TEST_METHOD(AStraightEdgeIsExactlySafeZoneTilesOut)
  {
    const Neuron::WorldRect starbase = StarbaseWorld();
    const Game::SafeZones zones({starbase});
    const float midX = (starbase.minX + starbase.maxX) / 2.0f;
    const float midY = (starbase.minY + starbase.maxY) / 2.0f;
    const float reach = Game::SAFE_ZONE_TILES;
    const float justBeyond = reach + 0.01f;
    // On the edge itself: inside. A hair further: outside. On each of the four sides.
    Assert::IsTrue(zones.InSafeZone({starbase.maxX + reach, midY}));
    Assert::IsFalse(zones.InSafeZone({starbase.maxX + justBeyond, midY}));
    Assert::IsTrue(zones.InSafeZone({starbase.minX - reach, midY}));
    Assert::IsFalse(zones.InSafeZone({starbase.minX - justBeyond, midY}));
    Assert::IsTrue(zones.InSafeZone({midX, starbase.maxY + reach}));
    Assert::IsFalse(zones.InSafeZone({midX, starbase.maxY + justBeyond}));
    Assert::IsTrue(zones.InSafeZone({midX, starbase.minY - reach}));
    Assert::IsFalse(zones.InSafeZone({midX, starbase.minY - justBeyond}));
  }

  TEST_METHOD(TheCornersAreRounded)
  {
    const Neuron::WorldRect starbase = StarbaseWorld();
    const Game::SafeZones zones({starbase});
    const float reach = Game::SAFE_ZONE_TILES;
    // Twelve tiles out along both axes is 17 tiles from the corner: outside. 8.4 along both is 11.88: inside; 8.5 is 12.02: out.
    Assert::IsFalse(zones.InSafeZone({starbase.maxX + reach, starbase.maxY + reach}));
    Assert::IsTrue(zones.InSafeZone({starbase.maxX + 8.4f, starbase.maxY + 8.4f}));
    Assert::IsFalse(zones.InSafeZone({starbase.maxX + 8.5f, starbase.maxY + 8.5f}));
    Assert::IsTrue(zones.InSafeZone({starbase.minX - 8.4f, starbase.minY - 8.4f}));
    Assert::IsFalse(zones.InSafeZone({starbase.minX - 8.5f, starbase.minY - 8.5f}));
    Assert::IsTrue(zones.InSafeZone({starbase.maxX + 8.4f, starbase.minY - 8.4f}));
    Assert::IsFalse(zones.InSafeZone({starbase.maxX + 8.5f, starbase.minY - 8.5f}));
    Assert::IsTrue(zones.InSafeZone({starbase.minX - 8.4f, starbase.maxY + 8.4f}));
    Assert::IsFalse(zones.InSafeZone({starbase.minX - 8.5f, starbase.maxY + 8.5f}));
    // Along the corner's own row the zone still reaches the full distance.
    Assert::IsTrue(zones.InSafeZone({starbase.maxX + reach, starbase.maxY}));
  }

  TEST_METHOD(TheMvpFieldHasOneZoneRoundTheStarbase)
  {
    const Game::SafeZones zones = Game::MvpSafeZones();
    Assert::AreEqual(std::size_t{1}, zones.Count());
    // The Starbase is 6 x 6 at 37, 22: the zone spans x 25 to 55 and y 10 to 40, along the middle of each side.
    Assert::IsTrue(zones.InSafeZone({25.0f, 25.0f}));
    Assert::IsFalse(zones.InSafeZone({24.9f, 25.0f}));
    Assert::IsTrue(zones.InSafeZone({55.0f, 25.0f}));
    Assert::IsTrue(zones.InSafeZone({40.0f, 10.0f}));
    Assert::IsFalse(zones.InSafeZone({40.0f, 9.9f}));
    Assert::IsTrue(zones.InSafeZone({40.0f, 40.0f}));
    Assert::IsFalse(zones.InSafeZone({40.0f, 40.1f}));
    // The field's centre, where ships used to start, is no longer inside; the old start was just outside.
    Assert::IsFalse(zones.InSafeZone({24.0f, 24.0f}));
  }

  TEST_METHOD(TheStartAndTheStoryArrivalAreInsideTheZoneAndThreeTilesClearOfEveryStation)
  {
    for (const Neuron::WorldVector arrivalWorld : {Game::SHIP_START_WORLD, Game::STORY_ARRIVAL_WORLD})
    {
      Assert::IsTrue(Game::MvpSafeZones().InSafeZone(arrivalWorld));
      const Neuron::WorldRect square = {arrivalWorld.x - Game::SHIP_HALF_EXTENT_TILES, arrivalWorld.y - Game::SHIP_HALF_EXTENT_TILES,
                                        arrivalWorld.x + Game::SHIP_HALF_EXTENT_TILES, arrivalWorld.y + Game::SHIP_HALF_EXTENT_TILES};
      for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
      {
        const Neuron::WorldRect footprint = Game::FootprintWorld(placement);
        Assert::IsTrue(DistanceToRectTiles(arrivalWorld, footprint) >= 3.0f);
        // The ship's square, too: the corners of the square are the nearest points of it.
        const float nearestCornerTiles = std::min(
          {DistanceToRectTiles({square.minX, square.minY}, footprint), DistanceToRectTiles({square.maxX, square.minY}, footprint),
           DistanceToRectTiles({square.minX, square.maxY}, footprint), DistanceToRectTiles({square.maxX, square.maxY}, footprint)});
        Assert::IsTrue(nearestCornerTiles >= 3.0f);
      }
    }
    // The story's arrival is eleven tiles east of the deck (Design/Story.md §3).
    Assert::AreEqual(11.0f, DistanceToRectTiles(Game::STORY_ARRIVAL_WORLD, StarbaseWorld()));
  }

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
