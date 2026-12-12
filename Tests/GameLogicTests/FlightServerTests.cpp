#include "pch.h"

#include "FlightProtocol.h"
#include "FlightServer.h"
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

  void Thrust(std::optional<Neuron::Direction> _direction) const
  {
    Game::ShipCommand command;
    command.thrust = _direction;
    Assert::IsTrue(transport->Send(Game::Encode(command)));
  }

  /// The newest snapshot that has arrived; fails the test if none has.
  [[nodiscard]] Game::ShipSnapshot Latest() const
  {
    Game::ShipSnapshot latest;
    bool any = false;
    std::vector<std::byte> message;
    while (transport->Receive(message))
    {
      Assert::IsTrue(Game::Decode(message, latest));
      any = true;
    }
    Assert::IsTrue(any);
    return latest;
  }
};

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
    pilot.Thrust(Game::SHIP_START_FACING);
    for (int tick = 0; tick < 30; ++tick)
    {
      server.Tick(); // one command, thirty ticks: the thrust is held
    }
    const Game::ShipSnapshot thrusting = pilot.Latest();
    Assert::IsTrue(thrusting.thrusting);
    const float speed = std::hypot(thrusting.velocityTilesPerSecond.x, thrusting.velocityTilesPerSecond.y);
    Assert::IsTrue(speed > 1.0f);

    pilot.Thrust(std::nullopt);
    server.Tick();
    Assert::IsFalse(pilot.Latest().thrusting);
  }

  TEST_METHOD(EachPilotFliesTheirOwnShip)
  {
    Game::FlightServer server;
    const TestPilot moving(server);
    const TestPilot idle(server);
    moving.Thrust(Game::SHIP_START_FACING);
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
    rogue.Thrust(Game::SHIP_START_FACING); // after the malformed one: must not count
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
