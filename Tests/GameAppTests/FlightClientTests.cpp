#include "pch.h"

#include "FlightClient.h"
#include "LoopbackTransport.h"

#include <array>
#include <cstdint>
#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(FlightClientTests)
{
public:
  TEST_METHOD(AHelloSaysWhoThePlayerIsInThisProtocol)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
    bytes[3] = std::byte{0x5A};
    const Game::PlayerId playerId = Game::PlayerId::FromBytes(bytes);
    Assert::IsTrue(client.SendHello(playerId));
    std::vector<std::byte> message;
    Assert::IsTrue(pair.server->Receive(message));
    Game::Hello hello;
    Assert::IsTrue(Game::Decode(message, hello));
    Assert::AreEqual(Game::FLIGHT_PROTOCOL_VERSION, hello.protocolVersion);
    Assert::IsTrue(hello.playerId == playerId);
    Assert::AreEqual(0u, client.LastSequence()); // a Hello is not a command

    pair.server->Close();
    Assert::IsFalse(client.SendHello(playerId));
  }

  TEST_METHOD(AnOrderGoesOutAsItIsAndIsNotACommand)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(client.SendOrder({12u, {Game::OrderKind::Mine, 34u}}));
    std::vector<std::byte> message;
    Assert::IsTrue(pair.server->Receive(message));
    Game::OrderRequest received;
    Assert::IsTrue(Game::Decode(message, received));
    Assert::AreEqual(12u, received.shipId);
    Assert::IsTrue(received.order.kind == Game::OrderKind::Mine);
    Assert::AreEqual(34u, received.order.rockId);
    Assert::AreEqual(0u, client.LastSequence());
    Assert::IsTrue(client.UnappliedCommands().empty()); // nothing is predicted of it

    pair.server->Close();
    Assert::IsFalse(client.SendOrder({12u, {Game::OrderKind::Dock, 0u}}));
  }

  TEST_METHOD(CommandsGoOutInSequenceAndSnapshotsComeBack)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::AreEqual(0u, client.LastSequence());

    Game::ShipCommand command;
    command.sequence = 99; // the client numbers commands itself
    command.turn = Game::TurnInput::Left;
    Assert::IsTrue(client.SendCommand(command));
    Assert::IsTrue(client.SendCommand(command));
    Assert::AreEqual(2u, client.LastSequence());
    for (const std::uint32_t expected : {1u, 2u})
    {
      std::vector<std::byte> message;
      Assert::IsTrue(pair.server->Receive(message));
      Game::ShipCommand received;
      Assert::IsTrue(Game::Decode(message, received));
      Assert::AreEqual(expected, received.sequence);
      Assert::IsTrue(received.turn == Game::TurnInput::Left);
    }

    Game::SectorSnapshot snapshot;
    snapshot.tick = 5;
    snapshot.shotsFired.push_back({5u, 9u, 1u, 2u, {1.0f, 2.0f}, Neuron::Direction::D21});
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));

    Game::SectorSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(5u, arrived.tick);
    Assert::AreEqual(9u, arrived.shotsFired.at(0).shotId);
    Assert::IsFalse(client.Receive(arrived));
    Assert::IsTrue(client.IsConnected());
  }

  TEST_METHOD(CommandsAreKeptUntilASnapshotSaysTheyWereApplied)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Game::ShipCommand command;
    for (int count = 0; count < 4; ++count)
    {
      command.fire = count % 2 == 0;
      Assert::IsTrue(client.SendCommand(command));
    }
    Assert::AreEqual(std::size_t{4}, client.UnappliedCommands().size());

    Game::SectorSnapshot snapshot;
    snapshot.lastAppliedSequence = 2;
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));
    Game::SectorSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    const std::span<const Game::ShipCommand> unapplied = client.UnappliedCommands();
    Assert::AreEqual(std::size_t{2}, unapplied.size());
    Assert::AreEqual(3u, unapplied[0].sequence);
    Assert::IsTrue(unapplied[0].fire);
    Assert::AreEqual(4u, unapplied[1].sequence);

    snapshot.lastAppliedSequence = 4;
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));
    Assert::IsTrue(client.Receive(arrived));
    Assert::IsTrue(client.UnappliedCommands().empty());
  }

  TEST_METHOD(TheClientKeepsTheBeltFromTheSnapshotsRockRecords)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(client.Rocks().empty());

    Game::SectorSnapshot whole;
    whole.tick = 3;
    whole.rocksEntered = {{{1u, Game::RockSize::Large, 300, 0u, {33.0f, -3.0f}}}, {{2u, Game::RockSize::Small, 40, 0u, {34.0f, -1.0f}}}};
    Game::SectorSnapshot changes;
    changes.tick = 6;
    changes.rocksChanged = {{1u, Game::RockSize::Medium, 120}};
    changes.rocksGone = {{2u}};
    Assert::IsTrue(pair.server->Send(Game::Encode(whole)));
    Assert::IsTrue(pair.server->Send(Game::Encode(changes)));

    Game::SectorSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(std::size_t{2}, client.Rocks().size());
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(std::size_t{1}, client.Rocks().size());
    Assert::AreEqual(1u, client.Rocks()[0].id);
    Assert::IsTrue(client.Rocks()[0].size == Game::RockSize::Medium);
    Assert::AreEqual(120, client.Rocks()[0].oreLeft);
  }

  TEST_METHOD(TheClientKeepsTheStockpileAndItsOwnMiners)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsFalse(client.StockpileOre().has_value());

    Game::SectorSnapshot snapshot;
    snapshot.tick = 3;
    Game::SensedShip ownMiner;
    ownMiner.id = 4;
    ownMiner.shipClass = Game::ShipClass::Miner;
    ownMiner.ownedByYou = true;
    ownMiner.mining = true;
    ownMiner.cargoOre = 42;
    ownMiner.minerPhase = Game::MinerPhase::Mining;
    Game::SensedShip otherMiner;
    otherMiner.id = 7;
    otherMiner.shipClass = Game::ShipClass::Miner;
    Game::SensedShip ownFrigate;
    ownFrigate.id = 2;
    ownFrigate.ownedByYou = true;
    snapshot.ships = {ownFrigate, ownMiner, otherMiner};
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::Stockpile{250})));

    Game::SectorSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(std::size_t{1}, client.OwnMiners().size());
    Assert::AreEqual(4u, client.OwnMiners()[0].id);
    Assert::AreEqual(42, static_cast<int>(client.OwnMiners()[0].cargoOre));
    Assert::IsTrue(client.OwnMiners()[0].minerPhase == Game::MinerPhase::Mining);
    Assert::IsFalse(client.StockpileOre().has_value()); // it follows the snapshot, and has not been read yet

    // A stockpile on its own is kept, and the client says there is no snapshot.
    Assert::IsFalse(client.Receive(arrived));
    Assert::IsTrue(client.IsConnected());
    Assert::AreEqual(250u, client.StockpileOre().value_or(0u));
  }

  TEST_METHOD(TheClientKeepsEveryMinersSlotADestroyedOneIncluded)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(client.MinerSlots().empty());

    // The first Miner is destroyed and back in 600 ticks; the second flies as ship 9.
    Game::SectorSnapshot snapshot;
    Game::SensedShip ownMiner;
    ownMiner.id = 9;
    ownMiner.shipClass = Game::ShipClass::Miner;
    ownMiner.ownedByYou = true;
    snapshot.ships = {ownMiner};
    snapshot.minerSlots = {{0u, std::uint16_t{600}}, {9u, std::uint16_t{0}}};
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));
    Game::SectorSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(std::size_t{1}, client.OwnMiners().size());
    Assert::AreEqual(std::size_t{2}, client.MinerSlots().size());
    Assert::AreEqual(0u, client.MinerSlots()[0].shipId);
    Assert::AreEqual(600, static_cast<int>(client.MinerSlots()[0].respawnTicks));
    Assert::AreEqual(9u, client.MinerSlots()[1].shipId);

    // The next snapshot's slots replace them: the first is back as ship 11.
    snapshot.minerSlots = {{11u, std::uint16_t{0}}, {9u, std::uint16_t{0}}};
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(11u, client.MinerSlots()[0].shipId);
    Assert::AreEqual(0, static_cast<int>(client.MinerSlots()[0].respawnTicks));
  }

  TEST_METHOD(TheClientKeepsTheStoryAndAnswersTheOfferToSkip)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsFalse(client.Story().has_value());

    // The story's step comes on its own, as the stockpile does, and is kept whatever follows it.
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::StoryStatus{Game::StoryStep::Contact, false})));
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::SectorSnapshot{})));
    Game::SectorSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::IsTrue(client.Story() == Game::StoryStatus{Game::StoryStep::Contact, false});
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::StoryStatus{Game::StoryStep::Done, true})));
    Assert::IsFalse(client.Receive(arrived)); // no snapshot, and the connection is still open
    Assert::IsTrue(client.IsConnected());
    Assert::IsTrue(client.Story() == Game::StoryStatus{Game::StoryStep::Done, true});

    Assert::IsTrue(client.SendStoryRequest({Game::StoryChoice::Skip}));
    std::vector<std::byte> message;
    Assert::IsTrue(pair.server->Receive(message));
    Game::StoryRequest received;
    Assert::IsTrue(Game::Decode(message, received));
    Assert::IsTrue(received.choice == Game::StoryChoice::Skip);
    Assert::AreEqual(0u, client.LastSequence()); // not a command

    pair.server->Close();
    Assert::IsFalse(client.SendStoryRequest({Game::StoryChoice::GoOn}));
  }

  TEST_METHOD(AMalformedSnapshotClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(std::vector<std::byte>{std::byte{0xFF}}));
    Game::SectorSnapshot snapshot;
    Assert::IsFalse(client.Receive(snapshot));
    Assert::IsFalse(client.IsConnected());
  }

  TEST_METHOD(ACommandFromTheServerClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::ShipCommand{})));
    Game::SectorSnapshot snapshot;
    Assert::IsFalse(client.Receive(snapshot));
    Assert::IsFalse(client.IsConnected());
  }
};

} // namespace GameAppTests
