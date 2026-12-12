#include "pch.h"

#include "FlightClient.h"
#include "LoopbackTransport.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(FlightClientTests)
{
public:
  TEST_METHOD(CommandsGoOutAndSnapshotsComeBack)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));

    Game::ShipCommand command;
    command.thrust = Neuron::Direction::D4;
    Assert::IsTrue(client.SendCommand(command));
    std::vector<std::byte> message;
    Assert::IsTrue(pair.server->Receive(message));
    Game::ShipCommand received;
    Assert::IsTrue(Game::Decode(message, received));
    Assert::IsTrue(received.thrust == Neuron::Direction::D4);

    Game::ShipSnapshot snapshot;
    snapshot.tick = 5;
    Assert::IsTrue(pair.server->Send(Game::Encode(snapshot)));
    Game::ShipSnapshot arrived;
    Assert::IsTrue(client.ReceiveSnapshot(arrived));
    Assert::AreEqual(5u, arrived.tick);
    Assert::IsFalse(client.ReceiveSnapshot(arrived));
  }

  TEST_METHOD(AMalformedSnapshotClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(std::vector<std::byte>{std::byte{0xFF}}));
    Game::ShipSnapshot snapshot;
    Assert::IsFalse(client.ReceiveSnapshot(snapshot));
    Assert::IsFalse(client.IsConnected());
  }
};

} // namespace GameAppTests
