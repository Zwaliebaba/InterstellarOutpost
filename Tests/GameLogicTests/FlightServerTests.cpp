#include "pch.h"

#include "CombatTuning.h"
#include "FlightProtocol.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "LoopbackTransport.h"
#include "OrderPilot.h"
#include "StationField.h"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The client's end of one connection to the server under test.
struct TestPilot
{
  std::unique_ptr<Neuron::LoopbackTransport> transport;
  std::uint32_t lastSequence = 0;

  explicit TestPilot(Game::FlightServer& _server)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    _server.Connect(std::move(pair.server));
    transport = std::move(pair.client);
  }

  /// Sends _command as the next in sequence, as FlightClient does.
  void Send(Game::ShipCommand _command)
  {
    _command.sequence = ++lastSequence;
    Assert::IsTrue(transport->Send(Game::Encode(_command)));
  }

  /// Every snapshot that has arrived, oldest first. Fails the test on anything else, or if nothing has arrived.
  [[nodiscard]] std::vector<Game::WorldSnapshot> Drain() const
  {
    std::vector<Game::WorldSnapshot> snapshots;
    std::vector<std::byte> message;
    while (transport->Receive(message))
    {
      Assert::IsTrue(Game::Decode(message, snapshots.emplace_back()));
    }
    Assert::IsFalse(snapshots.empty());
    return snapshots;
  }

  /// The newest snapshot that has arrived.
  [[nodiscard]] Game::WorldSnapshot Latest() const
  {
    return Drain().back();
  }
};

constexpr Game::ShipCommand FULL_AHEAD{0, Game::ThrottleInput::Raise, Game::TurnInput::None, false};
constexpr Game::ShipCommand ALL_STOP{0, Game::ThrottleInput::Lower, Game::TurnInput::None, false};
constexpr Game::ShipCommand TURN_RIGHT{0, Game::ThrottleInput::Hold, Game::TurnInput::Right, false};
constexpr Game::ShipCommand HOLD{0, Game::ThrottleInput::Hold, Game::TurnInput::None, false};
constexpr Game::ShipCommand FIRE{0, Game::ThrottleInput::Hold, Game::TurnInput::None, true};

void TickTimes(Game::FlightServer& _server, int _ticks)
{
  for (int tick = 0; tick < _ticks; ++tick)
  {
    _server.Tick();
  }
}

/// The ship with _id in _snapshot, if the player's sensors reach it.
[[nodiscard]] const Game::SensedShip* Sensed(const Game::WorldSnapshot& _snapshot, Game::EntityId _id)
{
  const auto ship = std::ranges::find(_snapshot.ships, _id, &Game::SensedShip::id);
  return ship != _snapshot.ships.end() ? &*ship : nullptr;
}

/// A short patrol straight below the start, clear of every station: ATTACK_RANGE_TILES from a player who has just entered,
/// so its drone attacks at once.
constexpr std::array<Neuron::WorldVector, 2> NEAR_PATROL = {{{24.0f, 32.0f}, {24.0f, 33.0f}}};

} // namespace

TEST_CLASS(FlightServerTests)
{
public:
  TEST_METHOD(AShipEntersAtTheStartAndIsSentEveryTick)
  {
    Game::FlightServer server;
    const TestPilot pilot(server);
    Assert::AreEqual(std::size_t{1}, server.ShipCount());
    server.Tick();
    const Game::WorldSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.tick);
    Assert::AreEqual(0u, snapshot.lastAppliedSequence);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, snapshot.ownShip.positionWorld.x);
    Assert::AreEqual(Game::SHIP_START_WORLD.y, snapshot.ownShip.positionWorld.y);
    Assert::IsTrue(snapshot.ownShip.facing == Game::SHIP_START_FACING);
    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);

    // The own ship is among the sensed ships too, as a Frigate of the players' side at full strength.
    Assert::AreEqual(std::size_t{1}, snapshot.ships.size());
    const Game::SensedShip& own = snapshot.ships[0];
    Assert::AreEqual(snapshot.ownShipId, own.id);
    Assert::AreEqual(Game::PLAYER_FACTION, own.faction);
    Assert::IsTrue(own.shipClass == Game::ShipClass::Frigate);
    Assert::AreEqual(std::uint8_t{100}, own.hullPercent);

    server.Tick();
    Assert::AreEqual(std::size_t{1}, pilot.Drain().size()); // SNAPSHOT_INTERVAL_TICKS is 1 for now
  }

  TEST_METHOD(EachShipIsAnEntityWithItsOwnId)
  {
    Game::FlightServer server;
    const TestPilot first(server);
    const TestPilot second(server);
    server.Tick();
    const Game::WorldSnapshot firstSnapshot = first.Latest();
    const Game::WorldSnapshot secondSnapshot = second.Latest();
    Assert::IsTrue(firstSnapshot.ownShipId != secondSnapshot.ownShipId);
    // Allies share their sensors, so the players' ships always see each other.
    Assert::AreEqual(std::size_t{2}, firstSnapshot.ships.size());
    Assert::AreEqual(std::size_t{2}, secondSnapshot.ships.size());
  }

  TEST_METHOD(CommandsAreAppliedOneATickInOrder)
  {
    Game::FlightServer server;
    TestPilot pilot(server);
    // Three commands arrive before one tick: each still gets a tick of its own.
    pilot.Send(TURN_RIGHT);
    pilot.Send(HOLD);
    pilot.Send(FULL_AHEAD);
    server.Tick();
    Game::WorldSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.lastAppliedSequence);
    Assert::IsTrue(snapshot.ownShip.facing == Neuron::DirectionFromIndex(Neuron::DirectionIndex(Game::SHIP_START_FACING) + 1));

    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);

    server.Tick();
    snapshot = pilot.Latest();
    Assert::AreEqual(2u, snapshot.lastAppliedSequence);
    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);
    server.Tick();
    snapshot = pilot.Latest();
    Assert::AreEqual(3u, snapshot.lastAppliedSequence);
    Assert::IsTrue(snapshot.ownShip.speedTilesPerSecond > 0.0f); // the third command, and only now
  }

  TEST_METHOD(TheLastCommandHoldsWhileNoneArrive)
  {
    Game::FlightServer server;
    TestPilot pilot(server);
    pilot.Send(FULL_AHEAD);
    TickTimes(server, 30); // one command, thirty ticks: the throttle is held open
    Game::WorldSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.lastAppliedSequence);
    Assert::IsTrue(snapshot.ownShip.speedTilesPerSecond > 1.0f);

    pilot.Send(ALL_STOP);
    TickTimes(server, 60);
    snapshot = pilot.Latest();
    Assert::AreEqual(2u, snapshot.lastAppliedSequence);
    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);
  }

  TEST_METHOD(AQueueTooLongDropsItsOldestCommands)
  {
    Game::FlightServer server;
    TestPilot pilot(server);
    const int sent = Game::COMMAND_QUEUE_LIMIT + 3;
    for (int index = 0; index < sent; ++index)
    {
      pilot.Send(HOLD);
    }
    server.Tick();
    // The three oldest were dropped: the first applied is the fourth sent.
    Assert::AreEqual(4u, pilot.Latest().lastAppliedSequence);
    TickTimes(server, Game::COMMAND_QUEUE_LIMIT - 1);
    Assert::AreEqual(static_cast<std::uint32_t>(sent), pilot.Latest().lastAppliedSequence);
  }

  TEST_METHOD(AShotIsSentOnceWhenFiredAndOnceWhenItEnds)
  {
    Game::FlightServer server;
    TestPilot pilot(server);
    pilot.Send(FIRE);
    server.Tick();
    const Game::WorldSnapshot first = pilot.Latest();
    Assert::AreEqual(std::size_t{1}, first.shotsFired.size());
    const Game::ShotFired& shot = first.shotsFired[0];
    Assert::AreEqual(1u, shot.tick);
    Assert::AreEqual(first.ownShipId, shot.shooterId);
    Assert::AreEqual(1u, shot.shooterSequence);
    Assert::IsTrue(shot.heading == Game::SHIP_START_FACING);
    const Neuron::WorldVector muzzleWorld =
      Game::SHIP_START_WORLD + Neuron::DirectionVector(Game::SHIP_START_FACING) * Game::LASER_MUZZLE_TILES;
    Assert::AreEqual(muzzleWorld.x, shot.originWorld.x, 1.0e-5f);
    Assert::AreEqual(muzzleWorld.y, shot.originWorld.y, 1.0e-5f);

    // Held fire shoots again a cooldown later, and on no tick between; the first shot ends once, where it ran out.
    pilot.Send(HOLD);
    TickTimes(server, Game::LASER_LIFETIME_TICKS);
    int fired = 0;
    std::vector<Game::ShotEnded> ended;
    for (const Game::WorldSnapshot& snapshot : pilot.Drain())
    {
      fired += static_cast<int>(snapshot.shotsFired.size());
      ended.insert(ended.end(), snapshot.shotsEnded.begin(), snapshot.shotsEnded.end());
    }
    Assert::AreEqual(0, fired); // the HOLD that followed released the trigger
    Assert::AreEqual(std::size_t{1}, ended.size());
    Assert::AreEqual(shot.shotId, ended[0].shotId);
    Assert::IsTrue(ended[0].reason == Game::ShotEndReason::Expired);
    Assert::AreEqual(1u + Game::LASER_LIFETIME_TICKS, ended[0].tick);
    // It ended where the client would have drawn it: on the line from its origin.
    const Neuron::WorldVector expectedWorld = Game::ShotPositionWorld(shot, static_cast<float>(Game::LASER_LIFETIME_TICKS));
    Assert::AreEqual(expectedWorld.x, ended[0].positionWorld.x, 1.0e-3f);
    Assert::AreEqual(expectedWorld.y, ended[0].positionWorld.y, 1.0e-3f);
  }

  TEST_METHOD(HoldingFireShootsAtTheCooldown)
  {
    Game::FlightServer server;
    TestPilot pilot(server);
    pilot.Send(FIRE);
    TickTimes(server, Game::LASER_COOLDOWN_TICKS + 1);
    const std::vector<Game::WorldSnapshot> snapshots = pilot.Drain();
    int fired = 0;
    for (const Game::WorldSnapshot& snapshot : snapshots)
    {
      fired += static_cast<int>(snapshot.shotsFired.size());
    }
    Assert::AreEqual(2, fired);
    Assert::AreEqual(std::size_t{1}, snapshots.front().shotsFired.size());
    Assert::AreEqual(std::size_t{1}, snapshots.back().shotsFired.size());
  }

  TEST_METHOD(EventsWaitForTheNextSnapshot)
  {
    // Every third tick: what happens between snapshots is all in the next one, each with its own tick.
    Game::FlightServer server(3);
    TestPilot pilot(server);
    pilot.Send(FIRE);
    TickTimes(server, 2);
    std::vector<std::byte> nothing;
    Assert::IsFalse(pilot.transport->Receive(nothing));
    server.Tick();
    const std::vector<Game::WorldSnapshot> snapshots = pilot.Drain();
    Assert::AreEqual(std::size_t{1}, snapshots.size());
    Assert::AreEqual(3u, snapshots[0].tick);
    Assert::AreEqual(std::size_t{1}, snapshots[0].shotsFired.size());
    Assert::AreEqual(1u, snapshots[0].shotsFired[0].tick);
    Assert::AreEqual(1u, snapshots[0].lastAppliedSequence); // one command, applied and then held
  }

  TEST_METHOD(EachPilotFliesTheirOwnShip)
  {
    Game::FlightServer server;
    TestPilot moving(server);
    const TestPilot idle(server);
    moving.Send(FULL_AHEAD);
    TickTimes(server, 30);
    Assert::IsTrue(moving.Latest().ownShip.speedTilesPerSecond > 0.0f);
    const Game::WorldSnapshot still = idle.Latest();
    Assert::AreEqual(0.0f, still.ownShip.speedTilesPerSecond);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, still.ownShip.positionWorld.x);
  }

  TEST_METHOD(AMalformedCommandClosesTheConnectionAndRemovesTheShip)
  {
    Game::FlightServer server;
    TestPilot rogue(server);
    const TestPilot honest(server);
    Assert::IsTrue(rogue.transport->Send(std::vector<std::byte>{std::byte{0xFF}}));
    rogue.Send(FULL_AHEAD); // after the malformed one: must not count
    server.Tick();
    Assert::IsFalse(rogue.transport->IsOpen());
    server.Tick();
    Assert::AreEqual(std::size_t{1}, server.ShipCount());
    Assert::IsTrue(honest.transport->IsOpen());
    Assert::AreEqual(std::size_t{1}, honest.Latest().ships.size());
  }

  TEST_METHOD(APilotWhoLeavesTakesTheirShip)
  {
    Game::FlightServer server;
    {
      const TestPilot leaving(server);
    }
    server.Tick();
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
  }

  TEST_METHOD(ADroneIsAnEnemyDestroyerOnPatrol)
  {
    Game::FlightServer server;
    const TestPilot pilot(server);
    // Beyond DRONE_AGGRO_TILES of the start, inside the sensors.
    const std::vector<Neuron::WorldVector> patrolWorld = {{24.0f, 40.0f}, {24.0f, 44.0f}};
    const Game::EntityId droneId = server.AddDrone(patrolWorld);
    Assert::AreEqual(std::size_t{2}, server.ShipCount());
    server.Tick();
    const Game::WorldSnapshot first = pilot.Latest();
    Assert::IsTrue(droneId != first.ownShipId);
    const Game::SensedShip* drone = Sensed(first, droneId);
    Assert::IsNotNull(drone);
    Assert::AreEqual(Game::ENEMY_FACTION, drone->faction);
    Assert::IsTrue(drone->shipClass == Game::ShipClass::Destroyer);

    // Round and round between its two points, and it leaves the player alone.
    float leastY = patrolWorld[1].y;
    float mostY = patrolWorld[0].y;
    for (int tick = 0; tick < 20 * 60; ++tick)
    {
      server.Tick();
      for (const Game::WorldSnapshot& snapshot : pilot.Drain())
      {
        drone = Sensed(snapshot, droneId);
        Assert::IsNotNull(drone);
        leastY = std::min(leastY, drone->positionWorld.y);
        mostY = std::max(mostY, drone->positionWorld.y);
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          Assert::IsTrue(shot.shooterId != droneId);
        }
      }
    }
    Assert::IsTrue(leastY < patrolWorld[0].y + 0.6f);
    Assert::IsTrue(mostY > patrolWorld[1].y - 0.6f);
  }

  TEST_METHOD(ADroneAttacksAPlayerWhoComesNear)
  {
    Game::FlightServer server;
    const TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    int droneShots = 0;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      server.Tick();
      for (const Game::WorldSnapshot& snapshot : pilot.Drain())
      {
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    // At its own rate: half a player's.
    Assert::IsTrue(droneShots >= 5 * 60 / Game::DRONE_LASER_COOLDOWN_TICKS - 4);
    Assert::IsTrue(droneShots <= 5 * 60 / Game::DRONE_LASER_COOLDOWN_TICKS + 1);
  }

  TEST_METHOD(ADroneGivesUpOnAPlayerPastItsLeash)
  {
    Game::FlightServer server;
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);

    // Turn away from the drone, straight up the field, and fly until well past the leash, though still within the
    // sensors, so the drone can be watched.
    const Neuron::Direction away = Game::FacingToward({0.0f, -1.0f}, Game::SHIP_START_FACING);
    Game::WorldSnapshot snapshot;
    server.Tick();
    snapshot = pilot.Latest();
    for (int tick = 0; snapshot.ownShip.facing != away; ++tick)
    {
      Assert::IsTrue(tick < 60);
      pilot.Send({0, Game::ThrottleInput::Hold, Game::TurnToward(snapshot.ownShip.facing, away), false});
      server.Tick();
      snapshot = pilot.Latest();
    }
    const float stopYWorld = NEAR_PATROL[0].y - Game::DRONE_LEASH_TILES - 6.0f;
    for (int tick = 0; snapshot.ownShip.positionWorld.y > stopYWorld; ++tick)
    {
      Assert::IsTrue(tick < 20 * 60);
      pilot.Send(FULL_AHEAD);
      server.Tick();
      snapshot = pilot.Latest();
    }
    pilot.Send(ALL_STOP);
    TickTimes(server, 3 * 60);
    (void)pilot.Drain();

    // Back on its patrol, and no longer firing.
    int droneShots = 0;
    for (int tick = 0; tick < 10 * 60; ++tick)
    {
      server.Tick();
      for (const Game::WorldSnapshot& late : pilot.Drain())
      {
        snapshot = late;
        for (const Game::ShotFired& shot : late.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    Assert::AreEqual(0, droneShots);
    const Game::SensedShip* drone = Sensed(snapshot, droneId);
    Assert::IsNotNull(drone);
    Assert::IsTrue(drone->positionWorld.y >= NEAR_PATROL[0].y - 1.0f);
  }
};

} // namespace GameLogicTests
