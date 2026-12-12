#include "pch.h"

#include "FlightTuning.h"
#include "ShipFlight.h"
#include "StationField.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

constexpr Neuron::WorldRect OPEN_FIELD{0.0f, 0.0f, 48.0f, 48.0f};

bool Inside(const Neuron::WorldRect& _ship, const Neuron::WorldRect& _obstacle)
{
  constexpr float TOLERANCE = 1.0e-3f;
  return _ship.minX < _obstacle.maxX - TOLERANCE && _obstacle.minX < _ship.maxX - TOLERANCE && _ship.minY < _obstacle.maxY - TOLERANCE &&
         _obstacle.minY < _ship.maxY - TOLERANCE;
}

} // namespace

TEST_CLASS(ShipFlightTests)
{
public:
  TEST_METHOD(TheFirstTurnStepIsImmediateAndAReversalTakesFourSteps)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D1);
    ship.Step(Neuron::Direction::D5, {}, OPEN_FIELD);
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D2);

    int ticks = 1;
    while (ship.Facing() != Neuron::Direction::D5 && ticks < 100)
    {
      ship.Step(Neuron::Direction::D5, {}, OPEN_FIELD);
      ++ticks;
    }
    // Three more steps 90 ms apart: about 270 ms, so the 17th tick at the latest.
    Assert::IsTrue(ticks >= 16 && ticks <= 18);
  }

  TEST_METHOD(SpeedIsCapped)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D7);
    for (int tick = 0; tick < 5 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Neuron::Direction::D7, {}, Neuron::WorldRect{-1000.0f, -1000.0f, 1000.0f, 1000.0f});
    }
    Assert::AreEqual(Game::MAX_SPEED_TILES_PER_SECOND, Neuron::Length(ship.VelocityTilesPerSecond()), 1.0e-3f);
  }

  TEST_METHOD(DragBringsTheShipToRest)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D6);
    for (int tick = 0; tick < 2 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Neuron::Direction::D6, {}, OPEN_FIELD);
    }
    int ticks = 0;
    while (Neuron::Length(ship.VelocityTilesPerSecond()) > 0.0f && ticks < 10 * Game::TICKS_PER_SECOND)
    {
      ship.Step(std::nullopt, {}, OPEN_FIELD);
      ++ticks;
    }
    Assert::IsTrue(Neuron::Length(ship.VelocityTilesPerSecond()) == 0.0f);
    Assert::IsFalse(ship.IsThrusting());
    // About 3 s from full speed, per FlightTuning.h.
    Assert::IsTrue(ticks > 2 * Game::TICKS_PER_SECOND && ticks < 4 * Game::TICKS_PER_SECOND);
  }

  TEST_METHOD(BlockingSlidesAlongAWall)
  {
    // Flying D8 (+x, +y) into a station's north-west face: x stops, y carries on.
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 30.0f}};
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D8);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Neuron::Direction::D8, station, OPEN_FIELD);
    }
    Assert::AreEqual(26.0f - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
    Assert::AreEqual(0.0f, ship.VelocityTilesPerSecond().x);
    Assert::IsTrue(ship.VelocityTilesPerSecond().y > 0.0f);
  }

  TEST_METHOD(NeverEndsInsideAFootprintOrOutsideTheField)
  {
    std::vector<Neuron::WorldRect> obstacles;
    obstacles.reserve(Game::STATION_PLACEMENTS.size());
    for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
    {
      obstacles.push_back(Game::FootprintWorld(placement));
    }
    const Neuron::WorldRect field = Game::FieldWorld();

    // Fly every direction, changing every 1.5 s, for long enough to meet stations, corners and the wall.
    Game::ShipFlight ship(Game::SHIP_START_WORLD, Neuron::Direction::D1);
    for (int tick = 0; tick < 120 * Game::TICKS_PER_SECOND; ++tick)
    {
      const int phase = tick / 90;
      const std::optional<Neuron::Direction> input =
        phase % 9 == 8 ? std::nullopt : std::optional<Neuron::Direction>(Neuron::DirectionFromIndex(phase * 5 % 8));
      ship.Step(input, obstacles, field);

      const Neuron::WorldRect bounds = Game::ShipBoundsWorld(ship.PositionWorld());
      for (const Neuron::WorldRect& obstacle : obstacles)
      {
        Assert::IsFalse(Inside(bounds, obstacle));
      }
      Assert::IsTrue(bounds.minX >= field.minX - 1.0e-3f && bounds.maxX <= field.maxX + 1.0e-3f);
      Assert::IsTrue(bounds.minY >= field.minY - 1.0e-3f && bounds.maxY <= field.maxY + 1.0e-3f);
    }
  }

  TEST_METHOD(CornersDoNotSnag)
  {
    // Sliding along the face and past the corner, the ship carries on rather than sticking at the corner.
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 25.0f}};
    Game::ShipFlight ship({24.0f, 23.0f}, Neuron::Direction::D8);
    for (int tick = 0; tick < 3 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Neuron::Direction::D8, station, OPEN_FIELD);
    }
    Assert::IsTrue(ship.PositionWorld().x > 26.0f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
  }
};

} // namespace GameCommonTests
