#include "pch.h"

#include "FlightTuning.h"
#include "PredictedShot.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr float TILES_PER_TICK = Game::LASER_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS;
constexpr Neuron::WorldVector SHIP_WORLD = {10.0f, 20.0f};
constexpr Neuron::Direction ALONG_X = Neuron::Direction::D13;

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
};

} // namespace GameAppTests
