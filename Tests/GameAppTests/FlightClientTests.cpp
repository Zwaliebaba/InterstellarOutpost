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
    command.turn = Game::TurnInput::Left;
    Assert::IsTrue(client.SendCommand(command));
    std::vector<std::byte> message;
    Assert::IsTrue(pair.server->Receive(message));
    Game::ShipCommand received;
    Assert::IsTrue(Game::Decode(message, received));
    Assert::IsTrue(received.turn == Game::TurnInput::Left);

    Game::ShipSnapshot ship;
    ship.tick = 5;
    Game::ShotSnapshot shots;
    shots.tick = 5;
    shots.shots.push_back({9u, {1.0f, 2.0f}, Neuron::Direction::D6});
    Assert::IsTrue(pair.server->Send(Game::Encode(ship)));
    Assert::IsTrue(pair.server->Send(Game::Encode(shots)));

    Game::ServerMessage arrived;
    Assert::IsTrue(client.Receive(arrived));
    Assert::IsTrue(std::holds_alternative<Game::ShipSnapshot>(arrived));
    Assert::AreEqual(5u, std::get<Game::ShipSnapshot>(arrived).tick);
    Assert::IsTrue(client.Receive(arrived));
    Assert::IsTrue(std::holds_alternative<Game::ShotSnapshot>(arrived));
    Assert::AreEqual(9u, std::get<Game::ShotSnapshot>(arrived).shots.at(0).id);
    Assert::IsFalse(client.Receive(arrived));
    Assert::IsTrue(client.IsConnected());
  }

  TEST_METHOD(AMalformedSnapshotClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(std::vector<std::byte>{std::byte{0xFF}}));
    Game::ServerMessage message;
    Assert::IsFalse(client.Receive(message));
    Assert::IsFalse(client.IsConnected());
  }

  TEST_METHOD(ACommandFromTheServerClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Game::FlightClient client(std::move(pair.client));
    Assert::IsTrue(pair.server->Send(Game::Encode(Game::ShipCommand{})));
    Game::ServerMessage message;
    Assert::IsFalse(client.Receive(message));
    Assert::IsFalse(client.IsConnected());
  }
};

} // namespace GameAppTests
