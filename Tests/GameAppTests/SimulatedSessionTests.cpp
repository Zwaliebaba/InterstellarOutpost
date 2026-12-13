#include "pch.h"

#include "FlightProtocol.h"
#include "LoopbackTransport.h"
#include "SimulatedSession.h"

#include <memory>
#include <utility>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr Neuron::WorldRect AREA_WORLD{0.0f, 0.0f, 40.0f, 40.0f};

/// A session on one end of a loopback pair, and the server's end for the test to play the server with.
struct Rig
{
  std::unique_ptr<Neuron::LoopbackTransport> server;
  Game::SimulatedSession session;

  explicit Rig(Neuron::LoopbackTransport::Pair _pair)
    : server(std::move(_pair.server)),
      session(std::move(_pair.client), 11, AREA_WORLD)
  {
  }

  Rig()
    : Rig(Neuron::LoopbackTransport::CreatePair())
  {
  }
};

/// A snapshot with the session's own ship at (20, 20) and _otherShips more beside it.
[[nodiscard]] Game::SectorSnapshot Snapshot(std::uint32_t _tick, std::size_t _otherShips)
{
  Game::SectorSnapshot snapshot;
  snapshot.tick = _tick;
  snapshot.ownShipId = 1;
  snapshot.ownShip.positionWorld = {20.0f, 20.0f};
  for (std::size_t index = 0; index <= _otherShips; ++index)
  {
    Game::SensedShip ship;
    ship.id = static_cast<Game::EntityId>(index + 1);
    ship.positionWorld = {20.0f, 20.0f + 3.0f * static_cast<float>(index)};
    snapshot.ships.push_back(ship);
  }
  return snapshot;
}

/// Every command the server end has received, oldest first. The session's Hello is not a command, and is passed over.
[[nodiscard]] std::vector<Game::ShipCommand> Commands(Neuron::LoopbackTransport& _server)
{
  std::vector<Game::ShipCommand> commands;
  std::vector<std::byte> message;
  while (_server.Receive(message))
  {
    if (Game::KindOf(message) == Game::MessageKind::Hello)
    {
      continue;
    }
    Game::ShipCommand command;
    Assert::IsTrue(Game::Decode(message, command));
    commands.push_back(command);
  }
  return commands;
}

} // namespace

TEST_CLASS(SimulatedSessionTests)
{
public:
  TEST_METHOD(ItSaysHelloFirstWithAnIdFromItsSeed)
  {
    Rig rig;
    std::vector<std::byte> message;
    Assert::IsTrue(rig.server->Receive(message));
    Game::Hello hello;
    Assert::IsTrue(Game::Decode(message, hello));
    Assert::AreEqual(Game::FLIGHT_PROTOCOL_VERSION, hello.protocolVersion);
    Assert::IsTrue(hello.playerId == Game::SimulatedSession::SessionPlayerId(11));
    Assert::IsFalse(rig.server->Receive(message)); // and nothing else until it ticks

    // The same seed always gives the same id, another seed another, and none is nil.
    Assert::IsTrue(Game::SimulatedSession::SessionPlayerId(11) == Game::SimulatedSession::SessionPlayerId(11));
    for (std::uint64_t seed = 0; seed < 1000; ++seed)
    {
      Assert::IsFalse(Game::SimulatedSession::SessionPlayerId(seed).IsNil());
      Assert::IsTrue(Game::SimulatedSession::SessionPlayerId(seed) != Game::SimulatedSession::SessionPlayerId(seed + 1));
    }
  }

  TEST_METHOD(BeforeTheFirstSnapshotItSendsNeutralCommandsInSequence)
  {
    Rig rig;
    rig.session.Tick();
    rig.session.Tick();
    const std::vector<Game::ShipCommand> commands = Commands(*rig.server);
    Assert::AreEqual(std::size_t{2}, commands.size());
    for (std::size_t index = 0; index < commands.size(); ++index)
    {
      Assert::AreEqual(static_cast<std::uint32_t>(index + 1), commands[index].sequence);
      Assert::IsTrue(commands[index].throttle == Game::ThrottleInput::Hold);
      Assert::IsTrue(commands[index].turn == Game::TurnInput::None);
      Assert::IsFalse(commands[index].fire);
    }
    Assert::AreEqual(std::uint64_t{0}, rig.session.SnapshotsReceived());
    Assert::AreEqual(0.0, rig.session.MeanShipsSensed());
  }

  TEST_METHOD(ItTakesInEverySnapshotThatHasArrivedAndSendsOneCommand)
  {
    Rig rig;
    Assert::IsTrue(rig.server->Send(Game::Encode(Snapshot(3, 2)))); // 3 ships
    Assert::IsTrue(rig.server->Send(Game::Encode(Snapshot(6, 4)))); // 5 ships
    Assert::IsTrue(rig.server->Send(Game::Encode(Snapshot(9, 3)))); // 4 ships
    rig.session.Tick();
    Assert::AreEqual(std::uint64_t{3}, rig.session.SnapshotsReceived());
    Assert::AreEqual(4.0, rig.session.MeanShipsSensed());
    Assert::AreEqual(std::size_t{3}, rig.session.DecodeStatisticsNs().Count());
    Assert::AreEqual(std::size_t{1}, Commands(*rig.server).size());
    Assert::IsTrue(rig.session.IsConnected());
  }

  TEST_METHOD(ItFliesFromTheLatestSnapshot)
  {
    Rig rig;
    // Another ship dead ahead of the nose (D1 looks along +Y) and in range, in the newest snapshot only.
    Assert::IsTrue(rig.server->Send(Game::Encode(Snapshot(3, 0))));
    Game::SectorSnapshot latest = Snapshot(6, 1);
    latest.ownShip.facing = Neuron::Direction::D1;
    latest.ships[1].positionWorld = {20.0f, 26.0f};
    Assert::IsTrue(rig.server->Send(Game::Encode(latest)));
    rig.session.Tick();
    const std::vector<Game::ShipCommand> commands = Commands(*rig.server);
    Assert::AreEqual(std::size_t{1}, commands.size());
    Assert::IsTrue(commands[0].fire);
  }

  TEST_METHOD(DecodeTimesAreCollectedAndCanBeReset)
  {
    Rig rig;
    Assert::IsTrue(rig.server->Send(Game::Encode(Snapshot(3, 5))));
    rig.session.Tick();
    Assert::AreEqual(std::size_t{1}, rig.session.DecodeStatisticsNs().Count());
    Assert::IsTrue(rig.session.DecodeStatisticsNs().Median() >= 0.0);
    rig.session.ResetStatistics();
    Assert::AreEqual(std::size_t{0}, rig.session.DecodeStatisticsNs().Count());
    Assert::AreEqual(std::uint64_t{0}, rig.session.SnapshotsReceived());
    Assert::AreEqual(0.0, rig.session.MeanShipsSensed());
    Assert::IsTrue(rig.session.IsConnected());
    // It still has the snapshot to fly by.
    rig.session.Tick();
    Assert::AreEqual(std::size_t{2}, Commands(*rig.server).size());
  }

  TEST_METHOD(AMalformedSnapshotDisconnectsTheSession)
  {
    Rig rig;
    std::vector<std::byte> garbage = Game::Encode(Snapshot(3, 2));
    garbage.resize(garbage.size() - 3); // short: the message ends part way through a record
    Assert::IsTrue(rig.server->Send(garbage));
    rig.session.Tick();
    Assert::IsFalse(rig.session.IsConnected());
    Assert::AreEqual(std::uint64_t{0}, rig.session.SnapshotsReceived());
    Assert::IsFalse(rig.server->IsOpen());
    // A closed session does nothing more.
    rig.session.Tick();
    Assert::AreEqual(std::uint64_t{0}, rig.session.SnapshotsReceived());
  }

  TEST_METHOD(AMessageThatIsNotASnapshotDisconnectsTheSession)
  {
    Rig rig;
    Game::ShipCommand command;
    command.sequence = 1;
    Assert::IsTrue(rig.server->Send(Game::Encode(command)));
    rig.session.Tick();
    Assert::IsFalse(rig.session.IsConnected());
  }

  TEST_METHOD(TheServerClosingTheConnectionShowsAsDisconnected)
  {
    Rig rig;
    rig.server->Close();
    Assert::IsFalse(rig.session.IsConnected());
    rig.session.Tick();
    Assert::IsFalse(rig.session.IsConnected());
  }
};

} // namespace GameAppTests
