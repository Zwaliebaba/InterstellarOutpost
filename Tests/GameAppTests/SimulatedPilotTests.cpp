#include "pch.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "ShipFlight.h"
#include "SimulatedPilot.h"

#include <algorithm>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr Neuron::WorldRect AREA_WORLD{0.0f, 0.0f, 40.0f, 40.0f};

/// A snapshot as a pilot at _positionWorld, facing _facing, would be sent it, with the ships of _others around it.
[[nodiscard]] Game::SectorSnapshot SnapshotOf(const Game::ShipFlightState& _own, const std::vector<Neuron::WorldVector>& _othersWorld = {})
{
  Game::SectorSnapshot snapshot;
  snapshot.ownShipId = 1;
  snapshot.ownShip = _own;
  Game::SensedShip ownShip;
  ownShip.id = 1;
  ownShip.positionWorld = _own.positionWorld;
  ownShip.facing = _own.facing;
  snapshot.ships.push_back(ownShip);
  Game::EntityId id = 2;
  for (const Neuron::WorldVector otherWorld : _othersWorld)
  {
    Game::SensedShip other;
    other.id = id++;
    other.positionWorld = otherWorld;
    snapshot.ships.push_back(other);
  }
  return snapshot;
}

[[nodiscard]] Game::ShipFlightState FlyingAt(Neuron::WorldVector _positionWorld, Neuron::Direction _facing)
{
  Game::ShipFlightState state;
  state.positionWorld = _positionWorld;
  state.facing = _facing;
  return state;
}

/// Whether a pilot at the origin facing +X (D49) fires with one other ship at _otherWorld.
[[nodiscard]] bool FiresAt(Neuron::WorldVector _otherWorld)
{
  Game::SimulatedPilot pilot(1, AREA_WORLD);
  return pilot.Next(SnapshotOf(FlyingAt({0.0f, 0.0f}, Neuron::Direction::D49), {_otherWorld})).fire;
}

/// A pilot flying a ship for _ticks, as the server would: its command is applied with ShipFlight, and the next snapshot is
/// the ship's state. Records every command.
struct Flight
{
  Game::SimulatedPilot pilot;
  Game::ShipFlight ship;
  std::vector<Game::ShipCommand> commands;

  Flight(std::uint64_t _seed, Neuron::WorldVector _startWorld, Neuron::Direction _facing)
    : pilot(_seed, AREA_WORLD),
      ship(_startWorld, _facing)
  {
  }

  void Fly(int _ticks)
  {
    for (int tick = 0; tick < _ticks; ++tick)
    {
      const Game::ShipCommand command = pilot.Next(SnapshotOf(ship.State()));
      commands.push_back(command);
      ship.Step(command.throttle, command.turn, {});
    }
  }
};

[[nodiscard]] bool Same(const Game::ShipCommand& _a, const Game::ShipCommand& _b)
{
  return _a.sequence == _b.sequence && _a.throttle == _b.throttle && _a.turn == _b.turn && _a.fire == _b.fire;
}

} // namespace

TEST_CLASS(SimulatedPilotTests)
{
public:
  TEST_METHOD(OneSeedAndOneRunOfSnapshotsGiveOneRunOfCommands)
  {
    Flight first(42, {20.0f, 20.0f}, Neuron::Direction::D1);
    Flight second(42, {20.0f, 20.0f}, Neuron::Direction::D1);
    first.Fly(3000);
    second.Fly(3000);
    Assert::AreEqual(first.commands.size(), second.commands.size());
    for (std::size_t index = 0; index < first.commands.size(); ++index)
    {
      Assert::IsTrue(Same(first.commands[index], second.commands[index]));
    }
  }

  TEST_METHOD(DifferentSeedsFlyDifferently)
  {
    Flight first(1, {20.0f, 20.0f}, Neuron::Direction::D1);
    Flight second(2, {20.0f, 20.0f}, Neuron::Direction::D1);
    first.Fly(3000);
    second.Fly(3000);
    bool differed = false;
    for (std::size_t index = 0; index < first.commands.size(); ++index)
    {
      differed = differed || !Same(first.commands[index], second.commands[index]);
    }
    Assert::IsTrue(differed);
    Assert::IsTrue(first.ship.PositionWorld().x != second.ship.PositionWorld().x ||
                   first.ship.PositionWorld().y != second.ship.PositionWorld().y);
  }

  TEST_METHOD(ItSpeedsUpAndMovesAboutItsArea)
  {
    Flight flight(7, {20.0f, 20.0f}, Neuron::Direction::D1);
    float fastestTilesPerSecond = 0.0f;
    float farthestTiles = 0.0f;
    for (int second = 0; second < 60; ++second)
    {
      flight.Fly(Game::TICKS_PER_SECOND);
      fastestTilesPerSecond = std::max(fastestTilesPerSecond, flight.ship.SpeedTilesPerSecond());
      farthestTiles = std::max(farthestTiles, Neuron::Length(flight.ship.PositionWorld() - Neuron::WorldVector{20.0f, 20.0f}));
    }
    Assert::IsTrue(fastestTilesPerSecond >= 1.0f);
    Assert::IsTrue(fastestTilesPerSecond <= Game::MAX_SPEED_TILES_PER_SECOND);
    Assert::IsTrue(farthestTiles > 5.0f);
  }

  TEST_METHOD(ItHeadsBackIntoItsAreaFromOutsideAndStaysNear)
  {
    Flight flight(9, {-60.0f, 20.0f}, Neuron::Direction::D17); // far west of the area, nose pointing further west
    flight.Fly(30 * Game::TICKS_PER_SECOND);
    Assert::IsTrue(flight.ship.PositionWorld().x > -1.0f);
    // From then on it never strays far: it turns for a point inside as soon as it is out.
    for (int tick = 0; tick < 60 * Game::TICKS_PER_SECOND; ++tick)
    {
      flight.Fly(1);
      const Neuron::WorldVector positionWorld = flight.ship.PositionWorld();
      Assert::IsTrue(positionWorld.x > -8.0f && positionWorld.x < 48.0f && positionWorld.y > -8.0f && positionWorld.y < 48.0f);
    }
  }

  TEST_METHOD(ItFiresAtAShipDeadAheadInRange)
  {
    Assert::IsTrue(FiresAt({8.0f, 0.0f}));
    Assert::IsTrue(FiresAt({11.9f, 0.0f}));
    Assert::IsTrue(FiresAt({8.0f, 1.0f})); // about 7 degrees off the nose, inside half a step
  }

  TEST_METHOD(ItDoesNotFireAtAShipBehindOffTheNoseOrOutOfRange)
  {
    Assert::IsFalse(FiresAt({-8.0f, 0.0f})); // behind
    Assert::IsFalse(FiresAt({8.0f, 3.0f}));  // about 20 degrees off the nose, past half a step
    Assert::IsFalse(FiresAt({0.0f, 8.0f}));  // a quarter turn off
    Assert::IsFalse(FiresAt({12.5f, 0.0f})); // ahead but beyond the laser's twelve tiles
    Assert::IsFalse(FiresAt({40.0f, 0.0f}));
  }

  TEST_METHOD(ItDoesNotFireAtItself)
  {
    Game::SimulatedPilot pilot(1, AREA_WORLD);
    Assert::IsFalse(pilot.Next(SnapshotOf(FlyingAt({0.0f, 0.0f}, Neuron::Direction::D49))).fire);
  }

  TEST_METHOD(ItFiresIfAnyOfSeveralShipsIsInTheSights)
  {
    Game::SimulatedPilot pilot(1, AREA_WORLD);
    const Game::SectorSnapshot snapshot =
      SnapshotOf(FlyingAt({0.0f, 0.0f}, Neuron::Direction::D49), {{-5.0f, 0.0f}, {0.0f, 9.0f}, {6.0f, 0.0f}});
    Assert::IsTrue(pilot.Next(snapshot).fire);
  }

  TEST_METHOD(WithNoShipItsCommandIsNeutral)
  {
    Game::SimulatedPilot pilot(1, AREA_WORLD);
    Game::SectorSnapshot snapshot = SnapshotOf(FlyingAt({0.0f, 0.0f}, Neuron::Direction::D49), {{8.0f, 0.0f}});
    snapshot.ownShipId = 0;
    const Game::ShipCommand command = pilot.Next(snapshot);
    Assert::IsTrue(command.throttle == Game::ThrottleInput::Hold);
    Assert::IsTrue(command.turn == Game::TurnInput::None);
    Assert::IsFalse(command.fire);
  }

  TEST_METHOD(ItNeverAsksForAnythingAPlayerCouldNot)
  {
    // Every command is one the wire carries and the server accepts: a known throttle and turn, the trigger, and no
    // sequence, which only the client sets.
    Flight flight(5, {20.0f, 20.0f}, Neuron::Direction::D1);
    flight.Fly(5000);
    for (const Game::ShipCommand& command : flight.commands)
    {
      Assert::AreEqual(0u, command.sequence);
      Game::ShipCommand decoded;
      Assert::IsTrue(Game::Decode(Game::Encode(command), decoded));
      Assert::IsTrue(Same(command, decoded));
    }
  }
};

} // namespace GameAppTests
