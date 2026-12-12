#include "pch.h"

#include "FlightInput.h"
#include "FlightTuning.h"
#include "ShipFlight.h"
#include "StationField.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameTests
{

namespace
{

constexpr Engine::WorldRect OPEN_FIELD{0.0f, 0.0f, 48.0f, 48.0f};

bool Inside(const Engine::WorldRect& _ship, const Engine::WorldRect& _obstacle)
{
  constexpr float TOLERANCE = 1.0e-3f;
  return _ship.minX < _obstacle.maxX - TOLERANCE && _obstacle.minX < _ship.maxX - TOLERANCE && _ship.minY < _obstacle.maxY - TOLERANCE &&
         _obstacle.minY < _ship.maxY - TOLERANCE;
}

} // namespace

TEST_CLASS(FlightInputTests)
{
public:
  TEST_METHOD(AllSixteenKeyCombinations)
  {
    using Engine::Direction;
    for (int mask = 0; mask < 16; ++mask)
    {
      Game::FlightKeys keys;
      keys.up = (mask & 1) != 0;
      keys.right = (mask & 2) != 0;
      keys.down = (mask & 4) != 0;
      keys.left = (mask & 8) != 0;
      const int screenX = (keys.right ? 1 : 0) - (keys.left ? 1 : 0);
      const int screenY = (keys.down ? 1 : 0) - (keys.up ? 1 : 0);

      // Indexed by [screenY + 1][screenX + 1], +y down.
      const std::array<std::array<std::optional<Direction>, 3>, 3> expected = {{
        {Direction::D5, Direction::D7, Direction::D9},
        {Direction::D3, std::nullopt, Direction::D11},
        {Direction::D1, Direction::D15, Direction::D13},
      }};
      const int row = screenY + 1;
      const int column = screenX + 1;
      Assert::IsTrue(Game::DirectionFromKeys(keys) == expected[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)]);
    }
  }

  TEST_METHOD(OppositeKeysCancel)
  {
    Assert::IsFalse(Game::DirectionFromKeys({true, false, true, false}).has_value());
    Assert::IsFalse(Game::DirectionFromKeys({true, true, true, true}).has_value());
    Assert::IsTrue(Game::DirectionFromKeys({true, true, true, false}) == Engine::Direction::D11);
  }
};

TEST_CLASS(ShipFlightTests)
{
public:
  TEST_METHOD(TheFirstTurnStepIsImmediateAndAReversalTakesEightSteps)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Engine::Direction::D1);
    ship.Step(Engine::Direction::D9, {}, OPEN_FIELD);
    Assert::IsTrue(ship.Facing() == Engine::Direction::D2);

    int ticks = 1;
    while (ship.Facing() != Engine::Direction::D9 && ticks < 100)
    {
      ship.Step(Engine::Direction::D9, {}, OPEN_FIELD);
      ++ticks;
    }
    // Seven more steps 45 ms apart: about 315 ms, so the 20th tick at the latest.
    Assert::IsTrue(ticks >= 19 && ticks <= 21);
  }

  TEST_METHOD(SpeedIsCapped)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Engine::Direction::D13);
    for (int tick = 0; tick < 5 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Engine::Direction::D13, {}, Engine::WorldRect{-1000.0f, -1000.0f, 1000.0f, 1000.0f});
    }
    Assert::AreEqual(Game::MAX_SPEED_TILES_PER_SECOND, Engine::Length(ship.VelocityTilesPerSecond()), 1.0e-3f);
  }

  TEST_METHOD(DragBringsTheShipToRest)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Engine::Direction::D11);
    for (int tick = 0; tick < 2 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Engine::Direction::D11, {}, OPEN_FIELD);
    }
    int ticks = 0;
    while (Engine::Length(ship.VelocityTilesPerSecond()) > 0.0f && ticks < 10 * Game::TICKS_PER_SECOND)
    {
      ship.Step(std::nullopt, {}, OPEN_FIELD);
      ++ticks;
    }
    Assert::IsTrue(Engine::Length(ship.VelocityTilesPerSecond()) == 0.0f);
    Assert::IsFalse(ship.IsThrusting());
    // About 3 s from full speed, per FlightTuning.h.
    Assert::IsTrue(ticks > 2 * Game::TICKS_PER_SECOND && ticks < 4 * Game::TICKS_PER_SECOND);
  }

  TEST_METHOD(BlockingSlidesAlongAWall)
  {
    // Flying D15 (+x, +y) into a station's north-west face: x stops, y carries on.
    const std::array<Engine::WorldRect, 1> station = {Engine::WorldRect{26.0f, 20.0f, 31.0f, 30.0f}};
    Game::ShipFlight ship({24.0f, 24.0f}, Engine::Direction::D15);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Engine::Direction::D15, station, OPEN_FIELD);
    }
    Assert::AreEqual(26.0f - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
    Assert::AreEqual(0.0f, ship.VelocityTilesPerSecond().x);
    Assert::IsTrue(ship.VelocityTilesPerSecond().y > 0.0f);
  }

  TEST_METHOD(NeverEndsInsideAFootprintOrOutsideTheField)
  {
    std::vector<Engine::WorldRect> obstacles;
    obstacles.reserve(Game::STATION_PLACEMENTS.size());
    for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
    {
      obstacles.push_back(Game::FootprintWorld(placement));
    }
    const Engine::WorldRect field = Game::FieldWorld();

    // Fly every direction, changing every 1.5 s, for long enough to meet stations, corners and the wall.
    Game::ShipFlight ship(Game::SHIP_START_WORLD, Engine::Direction::D1);
    for (int tick = 0; tick < 120 * Game::TICKS_PER_SECOND; ++tick)
    {
      const int phase = tick / 90;
      const std::optional<Engine::Direction> input =
        phase % 9 == 8 ? std::nullopt : std::optional<Engine::Direction>(Engine::DirectionFromIndex(phase * 5 % Engine::DIRECTION_COUNT));
      ship.Step(input, obstacles, field);

      const Engine::WorldRect bounds = Game::ShipBoundsWorld(ship.PositionWorld());
      for (const Engine::WorldRect& obstacle : obstacles)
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
    const std::array<Engine::WorldRect, 1> station = {Engine::WorldRect{26.0f, 20.0f, 31.0f, 25.0f}};
    Game::ShipFlight ship({24.0f, 23.0f}, Engine::Direction::D15);
    for (int tick = 0; tick < 3 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Engine::Direction::D15, station, OPEN_FIELD);
    }
    Assert::IsTrue(ship.PositionWorld().x > 26.0f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
  }
};

} // namespace GameTests
