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
  TEST_METHOD(TheFirstTurnStepIsImmediateThenOneEvery45Ms)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D1);
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {}, OPEN_FIELD);
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D2);

    int ticks = 1;
    while (ship.Facing() != Neuron::Direction::D9 && ticks < 100)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {}, OPEN_FIELD);
      ++ticks;
    }
    // A reversal: seven more steps 45 ms apart, about 315 ms, so the 20th tick at the latest.
    Assert::IsTrue(ticks >= 19 && ticks <= 21);
  }

  TEST_METHOD(LeftIsDownTheNumberingAndWrapsRound)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D1);
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Left, {}, OPEN_FIELD);
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D16);
  }

  TEST_METHOD(ReleasingTheKeyStopsTheTurnAndATapIsOneStep)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D7);
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {}, OPEN_FIELD);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, {}, OPEN_FIELD);
    }
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D8);
  }

  TEST_METHOD(TheSetSpeedHoldsWithNoKeyDown)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND / 2; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, OPEN_FIELD);
    }
    const float setSpeed = ship.SpeedTilesPerSecond();
    Assert::AreEqual(Game::THRUST_TILES_PER_SECOND_SQ * 0.5f, setSpeed, 1.0e-3f);

    const float startX = ship.PositionWorld().x;
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, {}, OPEN_FIELD);
    }
    Assert::AreEqual(setSpeed, ship.SpeedTilesPerSecond());
    Assert::IsTrue(ship.IsThrusting());
    Assert::AreEqual(startX + setSpeed, ship.PositionWorld().x, 1.0e-3f); // one second at the set speed
  }

  TEST_METHOD(SpeedIsCappedAndSlowingDownStopsWithoutReversing)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    const Neuron::WorldRect wideField{-1000.0f, -1000.0f, 1000.0f, 1000.0f};
    for (int tick = 0; tick < 5 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, wideField);
    }
    Assert::AreEqual(Game::MAX_SPEED_TILES_PER_SECOND, ship.SpeedTilesPerSecond());

    int ticks = 0;
    while (ship.IsThrusting() && ticks < 10 * Game::TICKS_PER_SECOND)
    {
      ship.Step(Game::ThrottleInput::Lower, Game::TurnInput::None, {}, wideField);
      ++ticks;
    }
    // Half a second from full speed, per FlightTuning.h.
    Assert::IsTrue(ticks >= Game::TICKS_PER_SECOND / 2 - 1 && ticks <= Game::TICKS_PER_SECOND / 2 + 1);

    const float stoppedX = ship.PositionWorld().x;
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Lower, Game::TurnInput::None, {}, wideField);
    }
    Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
    Assert::AreEqual(stoppedX, ship.PositionWorld().x);
  }

  TEST_METHOD(TheShipFliesWhereItsNosePoints)
  {
    // No drift: the tick a turn lands, all of the speed goes the new way.
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, OPEN_FIELD);
    }
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {}, OPEN_FIELD);
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D14);
    const Neuron::WorldVector velocity = ship.VelocityTilesPerSecond();
    const Neuron::WorldVector expected = Neuron::DirectionVector(Neuron::Direction::D14) * ship.SpeedTilesPerSecond();
    Assert::AreEqual(expected.x, velocity.x, 1.0e-5f);
    Assert::AreEqual(expected.y, velocity.y, 1.0e-5f);
  }

  TEST_METHOD(BlockingSlidesAlongAWall)
  {
    // Flying D15 (+x, +y) into a station's north-west face: x stops, y carries on, and the set speed is kept.
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 30.0f}};
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D15);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station, OPEN_FIELD);
    }
    Assert::AreEqual(26.0f - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
    Assert::AreEqual(0.0f, ship.VelocityTilesPerSecond().x);
    Assert::IsTrue(ship.VelocityTilesPerSecond().y > 0.0f);
    Assert::IsTrue(ship.SpeedTilesPerSecond() > 0.0f);
  }

  TEST_METHOD(AHeadOnStopLosesTheSetSpeed)
  {
    // Flying D13 (+x) straight at a face: nothing to slide along, so the ship stops and the engine with it.
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 30.0f}};
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station, OPEN_FIELD);
    }
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, station, OPEN_FIELD);
    }
    Assert::AreEqual(26.0f - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
    Assert::IsFalse(ship.IsThrusting());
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

    // Full speed, turning now and then, for long enough to meet stations, corners and the wall.
    Game::ShipFlight ship(Game::SHIP_START_WORLD, Neuron::Direction::D1);
    for (int tick = 0; tick < 120 * Game::TICKS_PER_SECOND; ++tick)
    {
      const int phase = tick / 90;
      const Game::ThrottleInput throttle = phase % 7 == 6 ? Game::ThrottleInput::Lower : Game::ThrottleInput::Raise;
      Game::TurnInput turn = Game::TurnInput::None;
      if (tick % 90 < phase % 4 * 6)
      {
        turn = phase % 3 == 0 ? Game::TurnInput::Left : Game::TurnInput::Right;
      }
      ship.Step(throttle, turn, obstacles, field);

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
    Game::ShipFlight ship({24.0f, 23.0f}, Neuron::Direction::D15);
    for (int tick = 0; tick < 3 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station, OPEN_FIELD);
    }
    Assert::IsTrue(ship.PositionWorld().x > 26.0f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
  }
};

} // namespace GameCommonTests
