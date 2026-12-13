#include "pch.h"

#include "AsteroidBelt.h"
#include "FlightTuning.h"
#include "MiningTuning.h"
#include "PredictedShot.h"

#include <array>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr float TILES_PER_TICK = Game::LASER_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS;
constexpr Neuron::WorldVector SHIP_WORLD = {10.0f, 20.0f};
constexpr Neuron::Direction ALONG_X = Neuron::Direction::D49;

} // namespace

TEST_CLASS(PredictedShotTests)
{
public:
  TEST_METHOD(AShotIntoOpenSpaceFliesItsWholeLife)
  {
    const Game::PredictedShot predicted = Game::PredictShot(7, 3, SHIP_WORLD, ALONG_X, {});
    Assert::AreEqual(1.0f, Neuron::DirectionVector(ALONG_X).x); // the direction the stations below are placed along
    Assert::AreEqual(7u, predicted.shot.tick);
    Assert::AreEqual(3u, predicted.shot.shooterSequence);
    Assert::AreEqual(0u, predicted.shot.shotId);
    Assert::AreEqual(SHIP_WORLD.x + Game::LASER_MUZZLE_TILES, predicted.shot.originWorld.x);
    Assert::AreEqual(static_cast<float>(Game::LASER_LIFETIME_TICKS), predicted.endTicksInFlight);
    Assert::IsFalse(predicted.endsOnStation);
  }

  TEST_METHOD(AShotStopsAtTheFaceOfAStation)
  {
    const std::vector<Neuron::WorldRect> stations = {{SHIP_WORLD.x + 5.0f, SHIP_WORLD.y - 1.0f, SHIP_WORLD.x + 7.0f, SHIP_WORLD.y + 1.0f}};
    const Game::PredictedShot predicted = Game::PredictShot(1, 1, SHIP_WORLD, ALONG_X, stations);
    Assert::IsTrue(predicted.endsOnStation);
    Assert::AreEqual((5.0f - Game::LASER_MUZZLE_TILES) / TILES_PER_TICK, predicted.endTicksInFlight, 1e-4f);
    Assert::AreEqual(SHIP_WORLD.x + 5.0f - Game::LASER_HIT_STANDOFF_TILES, predicted.hitWorld.x, 1e-4f);
    Assert::AreEqual(SHIP_WORLD.y, predicted.hitWorld.y, 1e-4f);
  }

  TEST_METHOD(AStationInsideTheMuzzleIsStruckAtOnce)
  {
    const std::vector<Neuron::WorldRect> stations = {{SHIP_WORLD.x + 0.5f, SHIP_WORLD.y - 1.0f, SHIP_WORLD.x + 2.0f, SHIP_WORLD.y + 1.0f}};
    const Game::PredictedShot predicted = Game::PredictShot(1, 1, SHIP_WORLD, ALONG_X, stations);
    Assert::IsTrue(predicted.endsOnStation);
    Assert::AreEqual(0.0f, predicted.endTicksInFlight);
    Assert::AreEqual(SHIP_WORLD.x + 0.5f - Game::LASER_HIT_STANDOFF_TILES, predicted.hitWorld.x, 1e-4f);
  }

  TEST_METHOD(AStationOutOfRangeIsNotStruck)
  {
    const float rangeTiles = Game::LASER_MUZZLE_TILES + TILES_PER_TICK * static_cast<float>(Game::LASER_LIFETIME_TICKS);
    const std::vector<Neuron::WorldRect> stations = {
      {SHIP_WORLD.x + rangeTiles + 0.5f, SHIP_WORLD.y - 1.0f, SHIP_WORLD.x + rangeTiles + 2.0f, SHIP_WORLD.y + 1.0f}};
    Assert::IsFalse(Game::PredictShot(1, 1, SHIP_WORLD, ALONG_X, stations).endsOnStation);
  }

  TEST_METHOD(AShotStopsOnARockWhereTheRockIsWhenTheShotGetsThere)
  {
    // A rock 6 tiles ahead, drifting +x away from the gun: the shot meets it a little further on than where it was fired.
    const std::array<Game::Rock, 1> rocks = {
      Game::Rock{1u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 1000u, {SHIP_WORLD.x + 6.0f, SHIP_WORLD.y}}};
    const Game::PredictedShot predicted = Game::PredictShot(1, 1, SHIP_WORLD, ALONG_X, {}, {rocks, 1000u});
    Assert::IsTrue(predicted.endsOnStation); // a hit plays, as on a station
    // The face is 6 - r from the gun, about 4.74 tiles: the muzzle's tile, then 14 ticks of flight at 0.267 a tick, and it is
    // in the 15th, by when the rock has drifted 15 ticks.
    const float faceTiles = 6.0f - Game::ROCK_RADIUS_LARGE_TILES + 15.0f * Game::BELT_DRIFT_TILES_PER_SECOND * Game::TICK_SECONDS;
    Assert::AreEqual(SHIP_WORLD.x + faceTiles - Game::LASER_HIT_STANDOFF_TILES, predicted.hitWorld.x, 1e-4f);
    Assert::AreEqual((faceTiles - Game::LASER_MUZZLE_TILES) / TILES_PER_TICK, predicted.endTicksInFlight, 1e-3f);

    // A station in front of the rock is struck first.
    const std::vector<Neuron::WorldRect> stations = {{SHIP_WORLD.x + 3.0f, SHIP_WORLD.y - 1.0f, SHIP_WORLD.x + 4.0f, SHIP_WORLD.y + 1.0f}};
    const Game::PredictedShot station = Game::PredictShot(1, 1, SHIP_WORLD, ALONG_X, stations, {rocks, 1000u});
    Assert::AreEqual(SHIP_WORLD.x + 3.0f - Game::LASER_HIT_STANDOFF_TILES, station.hitWorld.x, 1e-4f);
  }
};

} // namespace GameAppTests
