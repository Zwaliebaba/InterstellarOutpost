#include "pch.h"

#include "FlightProtocol.h"

#include <bit>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

TEST_CLASS(FlightProtocolTests)
{
public:
  TEST_METHOD(EveryCommandRoundTrips)
  {
    for (const Game::ThrottleInput throttle : {Game::ThrottleInput::Hold, Game::ThrottleInput::Raise, Game::ThrottleInput::Lower})
    {
      for (const Game::TurnInput turn : {Game::TurnInput::None, Game::TurnInput::Left, Game::TurnInput::Right})
      {
        for (const bool fire : {false, true})
        {
          const Game::ShipCommand sent{throttle, turn, fire};
          Game::ShipCommand received{Game::ThrottleInput::Lower, Game::TurnInput::Right, !fire};
          Assert::IsTrue(Game::Decode(Game::Encode(sent), received));
          Assert::IsTrue(received.throttle == sent.throttle);
          Assert::IsTrue(received.turn == sent.turn);
          Assert::AreEqual(sent.fire, received.fire);
        }
      }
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
    sent.fired = true;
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
    Assert::IsTrue(received.fired);
  }

  TEST_METHOD(ShotSnapshotsRoundTrip)
  {
    Game::ShotSnapshot sent;
    sent.tick = 77u;
    sent.shots = {{1u, {3.5f, 4.25f}, Neuron::Direction::D2}, {0xFFFFFFFFu, {-1.0f, 47.9f}, Neuron::Direction::D8}};
    sent.hitsWorld = {{26.9f, 21.0f}};
    Game::ShotSnapshot received;
    Assert::IsTrue(Game::Decode(Game::Encode(sent), received));
    Assert::AreEqual(sent.tick, received.tick);
    Assert::AreEqual(sent.shots.size(), received.shots.size());
    for (std::size_t index = 0; index < sent.shots.size(); ++index)
    {
      Assert::AreEqual(sent.shots[index].id, received.shots[index].id);
      Assert::AreEqual(sent.shots[index].positionWorld.x, received.shots[index].positionWorld.x);
      Assert::AreEqual(sent.shots[index].positionWorld.y, received.shots[index].positionWorld.y);
      Assert::IsTrue(sent.shots[index].heading == received.shots[index].heading);
    }
    Assert::AreEqual(std::size_t{1}, received.hitsWorld.size());
    Assert::AreEqual(26.9f, received.hitsWorld[0].x);

    Game::ShotSnapshot empty;
    Assert::IsTrue(Game::Decode(Game::Encode(Game::ShotSnapshot{}), empty));
    Assert::IsTrue(empty.shots.empty() && empty.hitsWorld.empty());
  }

  TEST_METHOD(AShotCountThatCannotBeThereIsRejected)
  {
    // A forged count of four billion shots in a nine-byte message: rejected before anything is reserved for them.
    std::vector<std::byte> bytes = Game::Encode(Game::ShotSnapshot{});
    for (std::size_t offset = 5; offset < 9; ++offset)
    {
      bytes[offset] = std::byte{0xFF};
    }
    Game::ShotSnapshot snapshot;
    Assert::IsFalse(Game::Decode(bytes, snapshot));

    // A shot with no heading.
    Game::ShotSnapshot one;
    one.shots.push_back({1u, {}, Neuron::Direction::D1});
    bytes = Game::Encode(one);
    bytes[1 + 4 + 4 + 4 + 8] = std::byte{0}; // kind, tick, count, id, position, then the heading
    Assert::IsFalse(Game::Decode(bytes, snapshot));
  }

  TEST_METHOD(KindsAreReadFromTheFirstByte)
  {
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::ShipCommand{})) == Game::MessageKind::ShipCommand);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::ShipSnapshot{})) == Game::MessageKind::ShipSnapshot);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::ShotSnapshot{})) == Game::MessageKind::ShotSnapshot);
    Assert::IsFalse(Game::KindOf(std::vector<std::byte>{}).has_value());
    Assert::IsFalse(Game::KindOf(std::vector<std::byte>{std::byte{0}}).has_value());
    Assert::IsFalse(Game::KindOf(std::vector<std::byte>{std::byte{4}}).has_value());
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
    const std::byte zero{0};
    const std::byte one{1};
    const std::byte three{3};
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, zero, zero}, command));          // short
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, three, zero, zero}, command));   // no throttle 3
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, zero, three, zero}, command));   // no turn 3
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, zero, zero, three}, command));   // not a bool
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, one, one, one, zero}, command)); // left over
    Assert::IsTrue(Game::Decode(std::vector<std::byte>{kind, one, one, one}, command));        // and the whole one is fine
  }

  TEST_METHOD(ASnapshotMustFaceSomewhere)
  {
    std::vector<std::byte> bytes = Game::Encode(Game::ShipSnapshot{});
    bytes[bytes.size() - 3] = std::byte{0}; // the facing byte, just before the thrusting and fired flags
    Game::ShipSnapshot snapshot;
    Assert::IsFalse(Game::Decode(bytes, snapshot));
  }
};

} // namespace GameCommonTests
