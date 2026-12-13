#include "pch.h"

#include "CombatTuning.h"
#include "DroneRoutes.h"
#include "FlightTuning.h"
#include "OrderPilot.h"
#include "ShipFlight.h"
#include "StationField.h"

#include <optional>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

constexpr int TICKS_PER_SECOND = 60;
constexpr float HALF_STEP_DEGREES = 180.0f / static_cast<float>(Neuron::DIRECTION_COUNT);

/// No other ship in the sector.
[[nodiscard]] std::optional<Game::ShipSighting> NoShips(Game::EntityId /*_id*/)
{
  return std::nullopt;
}

[[nodiscard]] std::vector<Neuron::WorldRect> Stations()
{
  std::vector<Neuron::WorldRect> stations;
  stations.reserve(Game::STATION_PLACEMENTS.size());
  for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
  {
    stations.push_back(Game::FootprintWorld(placement));
  }
  return stations;
}

/// Flies _ship by _pilot for one tick, as the server does: the pilot reads the ship, then the ship flies its command.
Game::ShipCommand FlyOneTick(Game::ShipFlight& _ship, Game::OrderPilot& _pilot, const Game::ShipLookup& _findShip,
                             std::span<const Neuron::WorldRect> _obstaclesWorld = {})
{
  const Game::ShipCommand command = _pilot.NextCommand(_ship.State(), _findShip);
  _ship.Step(command.throttle, command.turn, _obstaclesWorld);
  return command;
}

} // namespace

TEST_CLASS(OrderPilotTests)
{
public:
  TEST_METHOD(FacingTowardPicksTheNearestOfTheSixteen)
  {
    for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
    {
      const Neuron::Direction direction = Neuron::DirectionFromIndex(index);
      Assert::IsTrue(Game::FacingToward(Neuron::DirectionVector(direction) * 7.0f, Neuron::Direction::D17) == direction);
    }
    // Nowhere to go: the facing stays.
    Assert::IsTrue(Game::FacingToward({0.0f, 0.0f}, Neuron::Direction::D25) == Neuron::Direction::D25);
  }

  TEST_METHOD(TurnTowardTakesTheShorterWay)
  {
    // Right is up the numbering, clockwise on screen.
    Assert::IsTrue(Game::TurnToward(Neuron::Direction::D1, Neuron::Direction::D1) == Game::TurnInput::None);
    Assert::IsTrue(Game::TurnToward(Neuron::Direction::D1, Neuron::Direction::D5) == Game::TurnInput::Right);
    Assert::IsTrue(Game::TurnToward(Neuron::Direction::D1, Neuron::Direction::D61) == Game::TurnInput::Left);
    Assert::IsTrue(Game::TurnToward(Neuron::Direction::D61, Neuron::Direction::D9) == Game::TurnInput::Right);
    Assert::IsTrue(Game::TurnToward(Neuron::Direction::D9, Neuron::Direction::D61) == Game::TurnInput::Left);
    // Straight behind is either way; it goes right, as both keys at once would not.
    Assert::IsTrue(Game::TurnToward(Neuron::Direction::D1, Neuron::Direction::D33) == Game::TurnInput::Right);
  }

  TEST_METHOD(DegreesOffNoseMeasuresFromWhereTheShipFaces)
  {
    const Neuron::WorldVector noseWorld = Neuron::DirectionVector(Neuron::Direction::D41);
    Assert::AreEqual(0.0f, Game::DegreesOffNose(Neuron::Direction::D41, noseWorld * 3.0f), 0.01f);
    Assert::AreEqual(180.0f, Game::DegreesOffNose(Neuron::Direction::D41, noseWorld * -3.0f), 0.01f);
    Assert::AreEqual(90.0f, Game::DegreesOffNose(Neuron::Direction::D41, Neuron::DirectionVector(Neuron::Direction::D57)), 0.01f);
    Assert::AreEqual(HALF_STEP_DEGREES * 2.0f,
                     Game::DegreesOffNose(Neuron::Direction::D41, Neuron::DirectionVector(Neuron::Direction::D42)), 0.01f);
  }

  TEST_METHOD(MoveToArrivesAndStopsFromAnyStart)
  {
    const Neuron::WorldVector offsetsWorld[] = {{10.0f, 0.0f},  {-7.0f, 13.0f}, {3.0f, -2.0f},
                                                {25.0f, 25.0f}, {-0.3f, 0.8f},  {-18.0f, -5.0f}};
    for (const Neuron::WorldVector offsetWorld : offsetsWorld)
    {
      for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
      {
        Game::ShipFlight ship({0.0f, 0.0f}, Neuron::DirectionFromIndex(index));
        Game::OrderPilot pilot(Game::MoveToOrder{offsetWorld});
        // Long enough to cross the distance at full speed twice, with turning and stopping on top.
        const int limitTicks =
          static_cast<int>((2.0f * Neuron::Length(offsetWorld) / Game::MAX_SPEED_TILES_PER_SECOND + 5.0f) * TICKS_PER_SECOND);
        int tick = 0;
        while (!pilot.IsDone() && tick < limitTicks)
        {
          FlyOneTick(ship, pilot, NoShips);
          ++tick;
        }
        Assert::IsTrue(pilot.IsDone());
        Assert::IsTrue(Neuron::Length(offsetWorld - ship.PositionWorld()) <= Game::ARRIVE_TILES);

        // Done, it brakes, and comes to rest close by: it never overshoots by more than its stop.
        for (int second = 0; second < TICKS_PER_SECOND; ++second)
        {
          FlyOneTick(ship, pilot, NoShips);
        }
        Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
        Assert::IsTrue(Neuron::Length(offsetWorld - ship.PositionWorld()) <= Game::ARRIVE_TILES + 1.0f);
      }
    }
  }

  TEST_METHOD(PatrolGoesRoundAndRound)
  {
    const std::vector<Neuron::WorldVector> pointsWorld = {{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 8.0f}, {0.0f, 8.0f}};
    Game::ShipFlight ship(pointsWorld[0], Neuron::Direction::D1);
    Game::OrderPilot pilot(Game::PatrolOrder{pointsWorld, 1});
    int arrivals = 0;
    std::size_t lastIndex = 1;
    for (int tick = 0; tick < 120 * TICKS_PER_SECOND; ++tick)
    {
      FlyOneTick(ship, pilot, NoShips);
      const std::size_t index = std::get<Game::PatrolOrder>(pilot.CurrentOrder()).nextIndex;
      if (index != lastIndex)
      {
        // Always on to the next point, never skipping one.
        Assert::AreEqual((lastIndex + 1) % pointsWorld.size(), index);
        ++arrivals;
        lastIndex = index;
      }
    }
    Assert::IsFalse(pilot.IsDone());
    Assert::IsTrue(arrivals >= 3 * static_cast<int>(pointsWorld.size()));
  }

  TEST_METHOD(EveryDroneRouteIsFlownWithoutTouchingAStation)
  {
    const std::vector<Neuron::WorldRect> stations = Stations();
    for (const auto& route : Game::DRONE_ROUTES)
    {
      const std::vector<Neuron::WorldVector> pointsWorld(route.begin(), route.end());
      Game::ShipFlight ship(pointsWorld[0], Game::FacingToward(pointsWorld[1] - pointsWorld[0], Neuron::Direction::D1));
      Game::OrderPilot pilot(Game::PatrolOrder{pointsWorld, 1});
      int arrivals = 0;
      std::size_t lastIndex = 1;
      for (int tick = 0; tick < 120 * TICKS_PER_SECOND; ++tick)
      {
        FlyOneTick(ship, pilot, NoShips, stations);
        for (const Neuron::WorldRect& station : stations)
        {
          // A station within a tile of the ship's square would mean the route runs too close to one.
          const Neuron::WorldRect nearWorld{station.minX - 1.0f, station.minY - 1.0f, station.maxX + 1.0f, station.maxY + 1.0f};
          Assert::IsFalse(Neuron::Overlaps(Game::ShipBoundsWorld(ship.PositionWorld()), nearWorld));
        }
        const std::size_t index = std::get<Game::PatrolOrder>(pilot.CurrentOrder()).nextIndex;
        arrivals += index != lastIndex ? 1 : 0;
        lastIndex = index;
      }
      Assert::IsTrue(arrivals >= 2 * static_cast<int>(pointsWorld.size()));
      // Far enough from where a player enters that one is not attacked on arrival.
      for (const Neuron::WorldVector pointWorld : pointsWorld)
      {
        Assert::IsTrue(Neuron::Length(pointWorld - Game::SHIP_START_WORLD) > Game::DRONE_AGGRO_TILES);
      }
    }
  }

  TEST_METHOD(AttackClosesToRangeAndFiresOnlyWhenAimed)
  {
    const Game::ShipSighting target{{20.0f, 3.0f}, Neuron::Direction::D17};
    const Game::ShipLookup findTarget = [&target](Game::EntityId _id) -> std::optional<Game::ShipSighting>
    { return _id == 7 ? std::optional(target) : std::nullopt; };
    for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
    {
      Game::ShipFlight ship({0.0f, 0.0f}, Neuron::DirectionFromIndex(index));
      Game::OrderPilot pilot(Game::AttackOrder{7});
      int shots = 0;
      for (int tick = 0; tick < 10 * TICKS_PER_SECOND; ++tick)
      {
        const Game::ShipFlightState before = ship.State();
        const Game::ShipCommand command = FlyOneTick(ship, pilot, findTarget);
        if (command.fire)
        {
          // The gun fires along the nose as it was when the command was chosen: the shot must be headed at the target.
          const Neuron::WorldVector offsetWorld = target.positionWorld - before.positionWorld;
          Assert::IsTrue(Game::DegreesOffNose(before.facing, offsetWorld) <= HALF_STEP_DEGREES + 0.01f);
          Assert::IsTrue(Neuron::Length(offsetWorld) <=
                         Game::LASER_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS * Game::LASER_LIFETIME_TICKS);
          ++shots;
        }
      }
      Assert::IsFalse(pilot.IsDone());
      Assert::IsTrue(shots > 100); // it ends up holding fire on the target every tick, aimed
      // It holds off near the attack range rather than ramming.
      const float distanceTiles = Neuron::Length(target.positionWorld - ship.PositionWorld());
      Assert::IsTrue(distanceTiles <= Game::ATTACK_RANGE_TILES);
      Assert::IsTrue(distanceTiles >= Game::ATTACK_RANGE_TILES - 2.0f);
      Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
    }
  }

  TEST_METHOD(AnAttackIsDoneWhenItsTargetLeaves)
  {
    Game::ShipFlight ship({0.0f, 0.0f}, Neuron::Direction::D1);
    Game::OrderPilot pilot(Game::AttackOrder{3});
    const Game::ShipCommand command = pilot.NextCommand(ship.State(), NoShips);
    Assert::IsTrue(pilot.IsDone());
    Assert::IsFalse(command.fire);
    Assert::IsTrue(command.throttle == Game::ThrottleInput::Lower);

    // A new order clears it.
    pilot.SetOrder(Game::MoveToOrder{{5.0f, 0.0f}});
    Assert::IsFalse(pilot.IsDone());
  }

  TEST_METHOD(FollowKeepsStationBehindTheLeader)
  {
    const Game::ShipSighting leader{{10.0f, 10.0f}, Neuron::Direction::D41};
    const Game::ShipLookup findLeader = [&leader](Game::EntityId /*_id*/) -> std::optional<Game::ShipSighting> { return leader; };
    Game::ShipFlight ship({0.0f, 0.0f}, Neuron::Direction::D1);
    Game::OrderPilot pilot(Game::FollowOrder{2});
    for (int tick = 0; tick < 15 * TICKS_PER_SECOND; ++tick)
    {
      FlyOneTick(ship, pilot, findLeader);
    }
    const Neuron::WorldVector stationWorld = leader.positionWorld - Neuron::DirectionVector(leader.facing) * Game::FOLLOW_TILES;
    Assert::IsTrue(Neuron::Length(stationWorld - ship.PositionWorld()) <= Game::ARRIVE_TILES + 1.0f);
    Assert::IsTrue(ship.Facing() == leader.facing);
    Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());
    Assert::IsFalse(pilot.IsDone());
  }
};

} // namespace GameLogicTests
