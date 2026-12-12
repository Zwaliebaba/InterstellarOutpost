#include "pch.h"

#include "FlightProtocol.h"

#include <bit>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

TEST_CLASS(FlightProtocolTests)
{
public:
  TEST_METHOD(CommandsRoundTripWithAndWithoutThrust)
  {
    for (int number = 0; number <= Neuron::DIRECTION_COUNT; ++number)
    {
      Game::ShipCommand sent;
      if (number > 0)
      {
        sent.thrust = static_cast<Neuron::Direction>(number);
      }
      Game::ShipCommand received;
      received.thrust = Neuron::Direction::D3;
      Assert::IsTrue(Game::Decode(Game::Encode(sent), received));
      Assert::IsTrue(received.thrust == sent.thrust);
    }
  }

  TEST_METHOD(SnapshotsRoundTripExactly)
  {
    Game::ShipSnapshot sent;
    sent.tick = 123456u;
    sent.positionWorld = {23.7f, -0.1f};
    sent.velocityTilesPerSecond = {-4.0f, 1.0e-7f};
    sent.facing = Neuron::Direction::D8;
    sent.thrusting = true;
    Game::ShipSnapshot received;
    Assert::IsTrue(Game::Decode(Game::Encode(sent), received));
    Assert::AreEqual(sent.tick, received.tick);
    Assert::AreEqual(std::bit_cast<std::uint32_t>(sent.positionWorld.x), std::bit_cast<std::uint32_t>(received.positionWorld.x));
    Assert::AreEqual(std::bit_cast<std::uint32_t>(sent.positionWorld.y), std::bit_cast<std::uint32_t>(received.positionWorld.y));
    Assert::AreEqual(std::bit_cast<std::uint32_t>(sent.velocityTilesPerSecond.x),
                     std::bit_cast<std::uint32_t>(received.velocityTilesPerSecond.x));
    Assert::AreEqual(std::bit_cast<std::uint32_t>(sent.velocityTilesPerSecond.y),
                     std::bit_cast<std::uint32_t>(received.velocityTilesPerSecond.y));
    Assert::IsTrue(received.facing == sent.facing);
    Assert::IsTrue(received.thrusting);
  }

  TEST_METHOD(AMessageOfTheWrongKindIsRejected)
  {
    Game::ShipSnapshot snapshot;
    Assert::IsFalse(Game::Decode(Game::Encode(Game::ShipCommand{}), snapshot));
    Game::ShipCommand command;
    Assert::IsFalse(Game::Decode(Game::Encode(Game::ShipSnapshot{}), command));
  }

  TEST_METHOD(MalformedCommandsAreRejected)
  {
    Game::ShipCommand command;
    const std::byte kind{static_cast<std::uint8_t>(Game::MessageKind::ShipCommand)};
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{}, command));
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind}, command));                             // short
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, std::byte{9}}, command));               // no direction 9
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, std::byte{1}, std::byte{0}}, command)); // left over
  }

  TEST_METHOD(ASnapshotMustFaceSomewhere)
  {
    std::vector<std::byte> bytes = Game::Encode(Game::ShipSnapshot{});
    bytes[bytes.size() - 2] = std::byte{0}; // the facing byte, just before the thrusting flag
    Game::ShipSnapshot snapshot;
    Assert::IsFalse(Game::Decode(bytes, snapshot));
  }
};

} // namespace GameCommonTests
