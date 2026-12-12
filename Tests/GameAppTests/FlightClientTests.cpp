#include "pch.h"

#include "FlightClient.h"
#include "LoopbackTransport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(FlightClientTests)
{
public:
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

    Game::WorldSnapshot snapshot;
    snapshot.tick = 5;
    snapshot.shotsFired.push_back({5u, 9u, 1u, 2u, {1.0f, 2.0f}, Neuron::Direction::D6});
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));

    Game::WorldSnapshot arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::AreEqual(5u, arrived.tick);
    Assert::AreEqual(9u, arrived.shotsFired.at(0).shotId);
    Assert::IsFalse(client.Receive(arrived));
    Assert::IsTrue(client.IsConnected());
  }

  TEST_METHOD(AMalformedSnapshotClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(std::vector<std::byte>{std::byte{0xFF}}));
    Game::WorldSnapshot snapshot;
    Assert::IsFalse(client.Receive(snapshot));
    Assert::IsFalse(client.IsConnected());
  }

  TEST_METHOD(ACommandFromTheServerClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::ShipCommand{})));
    Game::WorldSnapshot snapshot;
    Assert::IsFalse(client.Receive(snapshot));
    Assert::IsFalse(client.IsConnected());
  }
};

} // namespace GameAppTests
