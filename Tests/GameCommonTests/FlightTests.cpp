#include "pch.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "ShipFlight.h"
#include "StationField.h"

#include <algorithm>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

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
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {});
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D2);

    int ticks = 1;
    while (ship.Facing() != Neuron::Direction::D9 && ticks < 100)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {});
      ++ticks;
    }
    // A reversal: seven more steps 45 ms apart, about 315 ms, so the 20th tick at the latest.
    Assert::IsTrue(ticks >= 19 && ticks <= 21);
  }

  TEST_METHOD(LeftIsDownTheNumberingAndWrapsRound)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D1);
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Left, {});
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D16);
  }

  TEST_METHOD(ReleasingTheKeyStopsTheTurnAndATapIsOneStep)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D7);
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {});
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, {});
    }
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D8);
  }

  TEST_METHOD(TheSetSpeedHoldsWithNoKeyDown)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND / 2; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
    }
    const float setSpeed = ship.SpeedTilesPerSecond();
    Assert::AreEqual(Game::THRUST_TILES_PER_SECOND_SQ * 0.5f, setSpeed, 1.0e-3f);

    const float startX = ship.PositionWorld().x;
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, {});
    }
    Assert::AreEqual(setSpeed, ship.SpeedTilesPerSecond());
    Assert::IsTrue(ship.IsThrusting());
    Assert::AreEqual(startX + setSpeed, ship.PositionWorld().x, 1.0e-3f); // one second at the set speed
  }

  TEST_METHOD(SpeedIsCappedAndSlowingDownStopsWithoutReversing)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    for (int tick = 0; tick < 5 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
    }
    Assert::AreEqual(Game::MAX_SPEED_TILES_PER_SECOND, ship.SpeedTilesPerSecond());

    int ticks = 0;
    while (ship.IsThrusting() && ticks < 10 * Game::TICKS_PER_SECOND)
    {
      ship.Step(Game::ThrottleInput::Lower, Game::TurnInput::None, {});
      ++ticks;
    }
    // Half a second from full speed, per FlightTuning.h.
    Assert::IsTrue(ticks >= Game::TICKS_PER_SECOND / 2 - 1 && ticks <= Game::TICKS_PER_SECOND / 2 + 1);

    const float stoppedX = ship.PositionWorld().x;
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Lower, Game::TurnInput::None, {});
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
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
    }
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::Right, {});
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
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station);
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
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station);
    }
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, station);
    }
    Assert::AreEqual(26.0f - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
    Assert::IsFalse(ship.IsThrusting());
  }

  TEST_METHOD(NeverEndsInsideAFootprint)
  {
    std::vector<Neuron::WorldRect> obstacles;
    obstacles.reserve(Game::STATION_PLACEMENTS.size());
    for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
    {
      obstacles.push_back(Game::FootprintWorld(placement));
    }

    // From the centre in every direction, at full speed and turning now and then, for long enough to cross the field and
    // meet stations and corners on the way. Space has no edge, so every sortie starts again from the centre.
    for (int heading = 0; heading < Neuron::DIRECTION_COUNT; ++heading)
    {
      for (int pattern = 0; pattern < 4; ++pattern)
      {
        Game::ShipFlight ship(Game::SHIP_START_WORLD, Neuron::DirectionFromIndex(heading));
        for (int tick = 0; tick < 10 * Game::TICKS_PER_SECOND; ++tick)
        {
          Game::TurnInput turn = Game::TurnInput::None;
          if (tick % 60 < pattern * 3)
          {
            turn = (tick / 60 + pattern) % 2 == 0 ? Game::TurnInput::Left : Game::TurnInput::Right;
          }
          ship.Step(Game::ThrottleInput::Raise, turn, obstacles);

          const Neuron::WorldRect bounds = Game::ShipBoundsWorld(ship.PositionWorld());
          for (const Neuron::WorldRect& obstacle : obstacles)
          {
            Assert::IsFalse(Inside(bounds, obstacle));
          }
        }
      }
    }
  }

  TEST_METHOD(NothingHoldsTheShipInsideTheField)
  {
    // Space has no edge: in every direction, a ship that keeps flying ends up far outside the field the stations stand in.
    const Neuron::WorldRect field = Game::FieldWorld();
    for (int heading = 0; heading < Neuron::DIRECTION_COUNT; ++heading)
    {
      const Neuron::Direction facing = Neuron::DirectionFromIndex(heading);
      Game::ShipFlight ship(Game::SHIP_START_WORLD, facing);
      for (int tick = 0; tick < 60 * Game::TICKS_PER_SECOND; ++tick)
      {
        ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
      }
      Assert::AreEqual(Game::MAX_SPEED_TILES_PER_SECOND, ship.SpeedTilesPerSecond());
      const Neuron::WorldVector positionWorld = ship.PositionWorld();
      const float outsideTiles =
        std::max({field.minX - positionWorld.x, positionWorld.x - field.maxX, field.minY - positionWorld.y, positionWorld.y - field.maxY});
      Assert::IsTrue(outsideTiles > 100.0f);
    }
  }

  TEST_METHOD(CornersDoNotSnag)
  {
    // Sliding along the face and past the corner, the ship carries on rather than sticking at the corner.
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 25.0f}};
    Game::ShipFlight ship({24.0f, 23.0f}, Neuron::Direction::D15);
    for (int tick = 0; tick < 3 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station);
    }
    Assert::IsTrue(ship.PositionWorld().x > 26.0f);
    Assert::IsTrue(ship.PositionWorld().y > 25.0f);
  }
  TEST_METHOD(StopLeavesTheShipAtADeadStop)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    for (int tick = 0; tick < Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
    }
    const Neuron::WorldVector whereWorld = ship.PositionWorld();
    ship.Stop();
    Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
    Assert::AreEqual(0.0f, ship.VelocityTilesPerSecond().x);
    Assert::AreEqual(whereWorld.x, ship.PositionWorld().x);
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D13);
    ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, {});
    Assert::AreEqual(whereWorld.x, ship.PositionWorld().x); // and stays there with no key down
  }

  TEST_METHOD(DisplaceMovesTheShipButNotItsCourse)
  {
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13);
    ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
    const float speedTilesPerSecond = ship.SpeedTilesPerSecond();
    const Neuron::WorldVector whereWorld = ship.PositionWorld();
    ship.Displace({0.25f, -0.5f}, {});
    Assert::AreEqual(whereWorld.x + 0.25f, ship.PositionWorld().x, 1.0e-5f);
    Assert::AreEqual(whereWorld.y - 0.5f, ship.PositionWorld().y, 1.0e-5f);
    Assert::AreEqual(speedTilesPerSecond, ship.SpeedTilesPerSecond());
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D13);
  }

  TEST_METHOD(DisplaceStopsAtAStation)
  {
    // Pushed into a station's face, the ship stops at it, as it would flying.
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 30.0f}};
    Game::ShipFlight ship({25.0f, 24.0f}, Neuron::Direction::D1);
    ship.Displace({3.0f, 0.5f}, station);
    Assert::AreEqual(26.0f - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::AreEqual(24.5f, ship.PositionWorld().y, 1.0e-5f);
  }

  TEST_METHOD(ADestroyerStopsAtAStationWithItsOwnSquare)
  {
    // A larger hull meets the face sooner: the square is the class's, not the Frigate's.
    const float halfExtentTiles = Game::ShipHalfExtentTiles(Game::ShipClass::Destroyer);
    Assert::AreEqual(Game::DESTROYER_HALF_EXTENT_TILES, halfExtentTiles);
    Assert::AreEqual(Game::SHIP_HALF_EXTENT_TILES, Game::ShipHalfExtentTiles(Game::ShipClass::Frigate));
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{26.0f, 20.0f, 31.0f, 30.0f}};
    Game::ShipFlight ship({24.0f, 24.0f}, Neuron::Direction::D13, halfExtentTiles);
    for (int tick = 0; tick < 120; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, station);
    }
    Assert::AreEqual(26.0f - halfExtentTiles, ship.PositionWorld().x, 1.0e-3f);
    const Neuron::WorldRect bounds = ship.BoundsWorld();
    Assert::AreEqual(2.0f * halfExtentTiles, bounds.maxX - bounds.minX, 1.0e-5f);
    // Rebuilt from its state for the same class, it keeps the square.
    Assert::AreEqual(bounds.minY, Game::ShipFlight(ship.State(), halfExtentTiles).BoundsWorld().minY);
  }
};

} // namespace GameCommonTests
