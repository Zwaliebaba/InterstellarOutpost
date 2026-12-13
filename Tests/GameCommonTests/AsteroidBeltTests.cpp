#include "pch.h"

#include "AsteroidBelt.h"
#include "FlightTuning.h"
#include "MiningTuning.h"
#include "ShipFlight.h"
#include "StationField.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

/// How far _pointWorld is from _rect: 0 inside it.
[[nodiscard]] float DistanceToRectTiles(Neuron::WorldVector _pointWorld, const Neuron::WorldRect& _rect)
{
  const float offsetX = std::max({_rect.minX - _pointWorld.x, 0.0f, _pointWorld.x - _rect.maxX});
  const float offsetY = std::max({_rect.minY - _pointWorld.y, 0.0f, _pointWorld.y - _rect.maxY});
  return std::sqrt(offsetX * offsetX + offsetY * offsetY);
}

/// Points of the MVP belt's band, every half tile along and across it, its edges included.
[[nodiscard]] std::vector<Neuron::WorldVector> BandPointsWorld()
{
  std::vector<Neuron::WorldVector> pointsWorld;
  const int alongSteps = static_cast<int>(Game::MVP_BELT.lengthTiles / 0.5f);
  const int acrossSteps = static_cast<int>(Game::MVP_BELT.widthTiles / 0.5f);
  for (int along = 0; along <= alongSteps; ++along)
  {
    for (int across = 0; across <= acrossSteps; ++across)
    {
      const float alongTiles = 0.5f * static_cast<float>(along);
      const float acrossTiles = 0.5f * static_cast<float>(across) - Game::MVP_BELT.widthTiles / 2.0f;
      pointsWorld.push_back(Game::BeltPointWorld(Game::MVP_BELT, alongTiles, acrossTiles));
    }
  }
  return pointsWorld;
}

} // namespace

TEST_CLASS(AsteroidBeltTests)
{
public:
  TEST_METHOD(ARockDriftsFromItsEntryAtTheBeltsSpeed)
  {
    const Game::Rock rock{7u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 600u, {40.0f, -3.0f}};
    const Neuron::WorldVector atEntry = Game::RockPositionWorld(rock, 600.0);
    Assert::AreEqual(40.0f, atEntry.x);
    Assert::AreEqual(-3.0f, atEntry.y);
    // Ten seconds on, a tile further along the drift, which is +x; and half a tick on, half a tick's drift.
    const Neuron::WorldVector later = Game::RockPositionWorld(rock, 600.0 + 10.0 * Game::TICKS_PER_SECOND);
    Assert::AreEqual(41.0f, later.x, 1.0e-4f);
    Assert::AreEqual(-3.0f, later.y);
    const Neuron::WorldVector between = Game::RockPositionWorld(rock, 600.5);
    Assert::AreEqual(40.0f + 0.5f * Game::BELT_DRIFT_TILES_PER_SECOND * Game::TICK_SECONDS, between.x, 1.0e-6f);
    // The drift a tick is the belt's speed along its direction.
    Assert::AreEqual(Game::BELT_DRIFT_TILES_PER_SECOND * Game::TICK_SECONDS, Neuron::Length(Game::BeltDriftPerTickWorld()), 1.0e-9f);
  }

  TEST_METHOD(AWholeTickGivesTheSameBitsHoweverItIsPassed)
  {
    // The server passes its tick and the client a tick it worked out: the same tick is the same position, to the bit.
    const Game::Rock rock{1u, Game::RockSize::Small, 40, 12345u, {33.3f, -1.7f}};
    const std::uint32_t tick = 14000u;
    const Neuron::WorldVector fromServer = Game::RockPositionWorld(rock, static_cast<double>(tick));
    const Neuron::WorldVector fromClient = Game::RockPositionWorld(rock, 13999.0 + 1.0);
    Assert::AreEqual(fromServer.x, fromClient.x);
    Assert::AreEqual(fromServer.y, fromClient.y);
  }

  TEST_METHOD(ARockLeavesWhenItsCenterPassesTheDownstreamEnd)
  {
    const Game::Rock rock{1u, Game::RockSize::Medium, Game::ROCK_ORE_MEDIUM, 0u, Game::MVP_BELT.upstreamWorld};
    // The length at the drift: 24 tiles at 0.1 a second is 240 s.
    const auto crossingTicks = static_cast<std::uint32_t>(Game::BELT_LENGTH_TILES / Game::BELT_DRIFT_TILES_PER_SECOND) * 60u;
    Assert::IsFalse(Game::HasLeftBelt(rock, 0u));
    Assert::IsFalse(Game::HasLeftBelt(rock, crossingTicks - 10u));
    Assert::IsTrue(Game::HasLeftBelt(rock, crossingTicks + 10u));
    Assert::AreEqual(Game::MVP_BELT.lengthTiles, Game::AlongBeltTiles(Game::MVP_BELT, Game::RockPositionWorld(rock, crossingTicks)),
                     1.0e-3f);
  }

  TEST_METHOD(ARocksSizeFollowsItsOreLeft)
  {
    Assert::IsTrue(Game::RockSizeForOre(Game::ROCK_ORE_LARGE) == Game::RockSize::Large);
    Assert::IsTrue(Game::RockSizeForOre(Game::ROCK_MEDIUM_BELOW_ORE) == Game::RockSize::Large);
    Assert::IsTrue(Game::RockSizeForOre(Game::ROCK_MEDIUM_BELOW_ORE - 1) == Game::RockSize::Medium);
    Assert::IsTrue(Game::RockSizeForOre(Game::ROCK_SMALL_BELOW_ORE) == Game::RockSize::Medium);
    Assert::IsTrue(Game::RockSizeForOre(Game::ROCK_SMALL_BELOW_ORE - 1) == Game::RockSize::Small);
    Assert::IsTrue(Game::RockSizeForOre(1) == Game::RockSize::Small);
    // A rock enters as full as its size allows, and each size is smaller than the one before.
    for (const Game::RockSize size : {Game::RockSize::Large, Game::RockSize::Medium, Game::RockSize::Small})
    {
      Assert::IsTrue(Game::RockSizeForOre(Game::RockFullOre(size)) == size);
    }
    Assert::IsTrue(Game::RockRadiusTiles(Game::RockSize::Large) > Game::RockRadiusTiles(Game::RockSize::Medium));
    Assert::IsTrue(Game::RockRadiusTiles(Game::RockSize::Medium) > Game::RockRadiusTiles(Game::RockSize::Small));
  }

  TEST_METHOD(TheBeltLiesBeyondTheFieldsNorthEastEdge)
  {
    // North-east on screen is -y: every rock's center lies past the field's y = 0 edge.
    for (const Neuron::WorldVector pointWorld : BandPointsWorld())
    {
      Assert::IsTrue(pointWorld.y <= 0.0f);
    }
    Assert::AreEqual(1.0f, Neuron::Length(Game::MVP_BELT.driftDirection), 1.0e-6f);
    // Its middle is about 25 tiles from the Starbase's deck.
    const auto starbase = std::ranges::find(Game::STATION_PLACEMENTS, Game::STARBASE_SPRITE_PATH, &Game::StationPlacement::spritePath);
    Assert::IsTrue(starbase != Game::STATION_PLACEMENTS.end());
    const float middleTiles =
      DistanceToRectTiles(Game::BeltPointWorld(Game::MVP_BELT, Game::MVP_BELT.lengthTiles / 2.0f, 0.0f), Game::FootprintWorld(*starbase));
    Assert::AreEqual(25.0f, middleTiles, 0.5f);
  }

  TEST_METHOD(EveryPointOfTheBeltHasAClearHaulLineToTheDock)
  {
    // A ship flying straight from anywhere in the belt to the dock point passes no station within a tile of its square,
    // as a drone's patrol does: path-finding is not needed for the haul (Design/MVP-Mining.md §4).
    for (const Neuron::WorldVector fromWorld : BandPointsWorld())
    {
      const Neuron::WorldVector legWorld = Game::SHIP_START_WORLD - fromWorld;
      const int steps = static_cast<int>(Neuron::Length(legWorld) / 0.05f) + 1;
      for (int step = 0; step <= steps; ++step)
      {
        const Neuron::WorldVector pointWorld = fromWorld + legWorld * (static_cast<float>(step) / static_cast<float>(steps));
        for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
        {
          const Neuron::WorldRect station = Game::FootprintWorld(placement);
          const Neuron::WorldRect nearWorld{station.minX - 1.0f, station.minY - 1.0f, station.maxX + 1.0f, station.maxY + 1.0f};
          Assert::IsFalse(Neuron::Overlaps(Game::ShipBoundsWorld(pointWorld), nearWorld));
        }
      }
    }
  }

  TEST_METHOD(TheBandSweptByTheLargestRockKeepsClearOfEveryStation)
  {
    for (const Neuron::WorldVector pointWorld : BandPointsWorld())
    {
      for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
      {
        Assert::IsTrue(DistanceToRectTiles(pointWorld, Game::FootprintWorld(placement)) > Game::ROCK_RADIUS_LARGE_TILES + 1.0f);
      }
    }
  }
};

} // namespace GameCommonTests
