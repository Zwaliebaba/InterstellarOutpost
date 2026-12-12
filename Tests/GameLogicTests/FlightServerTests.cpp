#include "pch.h"

#include "FlightProtocol.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "LoopbackTransport.h"
#include "StationField.h"

#include <memory>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The client's end of one connection to the server under test.
struct TestPilot
{
  std::unique_ptr<Neuron::LoopbackTransport> transport;

  explicit TestPilot(Game::FlightServer& _server)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    _server.Connect(std::move(pair.server));
    transport = std::move(pair.client);
  }

  void Send(const Game::ShipCommand& _command) const
  {
    Assert::IsTrue(transport->Send(Game::Encode(_command)));
  }

  /// Everything that has arrived, oldest first: a ship snapshot, then a shot snapshot, each tick. Fails the test on
  /// anything else, or if nothing has arrived.
  struct Received
  {
    std::vector<Game::ShipSnapshot> ships;
    std::vector<Game::ShotSnapshot> shots;
  };
  [[nodiscard]] Received Drain() const
  {
    Received received;
    std::vector<std::byte> message;
    while (transport->Receive(message))
    {
      if (Game::KindOf(message) == Game::MessageKind::ShipSnapshot)
      {
        Assert::IsTrue(Game::Decode(message, received.ships.emplace_back()));
      }
      else
      {
        Assert::IsTrue(Game::Decode(message, received.shots.emplace_back()));
      }
    }
    Assert::IsFalse(received.ships.empty());
    Assert::AreEqual(received.ships.size(), received.shots.size());
    return received;
  }

  /// The newest ship snapshot that has arrived.
  [[nodiscard]] Game::ShipSnapshot Latest() const
  {
    return Drain().ships.back();
  }
};

constexpr Game::ShipCommand FULL_AHEAD{Game::ThrottleInput::Raise, Game::TurnInput::None, false};
constexpr Game::ShipCommand ALL_STOP{Game::ThrottleInput::Lower, Game::TurnInput::None, false};
constexpr Game::ShipCommand FIRE{Game::ThrottleInput::Hold, Game::TurnInput::None, true};

} // namespace

TEST_CLASS(FlightServerTests)
{
public:
  TEST_METHOD(AShipEntersAtTheStartAndIsReportedEveryTick)
  {
    Game::FlightServer server;
    const TestPilot pilot(server);
    Assert::AreEqual(std::size_t{1}, server.ShipCount());
    server.Tick();
    const Game::ShipSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.tick);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, snapshot.positionWorld.x);
    Assert::AreEqual(Game::SHIP_START_WORLD.y, snapshot.positionWorld.y);
    Assert::IsTrue(snapshot.facing == Game::SHIP_START_FACING);
    Assert::IsFalse(snapshot.thrusting);
  }

  TEST_METHOD(TheLatestCommandIsHeldUntilTheNext)
  {
    Game::FlightServer server;
    const TestPilot pilot(server);
    pilot.Send(FULL_AHEAD);
    for (int tick = 0; tick < 30; ++tick)
    {
      server.Tick(); // one command, thirty ticks: the throttle is held open
    }
    const Game::ShipSnapshot thrusting = pilot.Latest();
    Assert::IsTrue(thrusting.thrusting);
    const float speed = std::hypot(thrusting.velocityTilesPerSecond.x, thrusting.velocityTilesPerSecond.y);
    Assert::IsTrue(speed > 1.0f);

    pilot.Send(ALL_STOP);
    for (int tick = 0; tick < 60; ++tick)
    {
      server.Tick();
    }
    Assert::IsFalse(pilot.Latest().thrusting);
  }

  TEST_METHOD(HoldingFireShootsAtTheCooldownAndShotsFly)
  {
    Game::FlightServer server;
    const TestPilot pilot(server);
    pilot.Send(FIRE);
    for (int tick = 0; tick < Game::LASER_COOLDOWN_TICKS + 1; ++tick)
    {
      server.Tick();
    }
    const TestPilot::Received received = pilot.Drain();
    // Fired on the first tick and again a cooldown later, on the last, and on no tick between.
    int fired = 0;
    for (const Game::ShipSnapshot& ship : received.ships)
    {
      fired += ship.fired ? 1 : 0;
    }
    Assert::AreEqual(2, fired);
    Assert::IsTrue(received.ships.front().fired);
    Assert::IsTrue(received.ships[Game::LASER_COOLDOWN_TICKS].fired);

    const Game::ShotSnapshot& latest = received.shots.back();
    Assert::AreEqual(std::size_t{2}, latest.shots.size());
    Assert::AreEqual(received.ships.back().tick, latest.tick);
    for (const Game::ShotState& shot : latest.shots)
    {
      Assert::IsTrue(shot.heading == Game::SHIP_START_FACING);
    }
    // The older shot has flown on from the gun; the newer one is still at it.
    const Neuron::WorldVector muzzleWorld =
      Game::SHIP_START_WORLD + Neuron::DirectionVector(Game::SHIP_START_FACING) * Game::LASER_MUZZLE_TILES;
    Assert::AreEqual(muzzleWorld.y, latest.shots.back().positionWorld.y, 1.0e-4f);
    Assert::IsTrue(latest.shots.front().positionWorld.y > muzzleWorld.y + 2.0f);
  }

  TEST_METHOD(EachPilotFliesTheirOwnShip)
  {
    Game::FlightServer server;
    const TestPilot moving(server);
    const TestPilot idle(server);
    moving.Send(FULL_AHEAD);
    for (int tick = 0; tick < 30; ++tick)
    {
      server.Tick();
    }
    Assert::IsTrue(moving.Latest().thrusting);
    const Game::ShipSnapshot still = idle.Latest();
    Assert::IsFalse(still.thrusting);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, still.positionWorld.x);
  }

  TEST_METHOD(AMalformedCommandClosesTheConnectionAndRemovesTheShip)
  {
    Game::FlightServer server;
    const TestPilot rogue(server);
    const TestPilot honest(server);
    Assert::IsTrue(rogue.transport->Send(std::vector<std::byte>{std::byte{0xFF}}));
    rogue.Send(FULL_AHEAD); // after the malformed one: must not count
    server.Tick();
    Assert::IsFalse(rogue.transport->IsOpen());
    server.Tick();
    Assert::AreEqual(std::size_t{1}, server.ShipCount());
    Assert::IsTrue(honest.transport->IsOpen());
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
};

} // namespace GameLogicTests
