#include "pch.h"

#include "ByteReader.h"
#include "ByteWriter.h"
#include "PlayerId.h"

#include <array>
#include <map>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

/// The id whose bytes are _first, _first + 1, ... in order.
[[nodiscard]] Game::PlayerId Counting(unsigned _first)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  for (std::size_t index = 0; index < bytes.size(); ++index)
  {
    bytes[index] = static_cast<std::byte>((_first + index) & 0xFFu);
  }
  return Game::PlayerId::FromBytes(bytes);
}

} // namespace

TEST_CLASS(PlayerIdTests)
{
public:
  TEST_METHOD(TheDefaultIsNilAndNoPlayer)
  {
    constexpr Game::PlayerId NIL_ID;
    static_assert(NIL_ID.IsNil());
    Assert::IsTrue(NIL_ID == Game::NO_PLAYER);
    Assert::IsFalse(Counting(0).IsNil()); // bytes 0 to 15: only the first is zero
    Assert::AreEqual(std::string(32, '0'), NIL_ID.Hex());
  }

  TEST_METHOD(TheBytesAreKeptInOrderAndShownAsHex)
  {
    const Game::PlayerId id = Counting(0xF8);
    Assert::AreEqual(std::string("f8f9fafbfcfdfeff0001020304050607"), id.Hex());
    Assert::IsTrue(id.Bytes()[0] == std::byte{0xF8});
    Assert::IsTrue(id.Bytes()[15] == std::byte{0x07});
    Assert::IsTrue(Game::PlayerId::FromBytes(id.Bytes()) == id);
  }

  TEST_METHOD(IdsCompareByteByByteAndKeyAMap)
  {
    Assert::IsTrue(Counting(1) < Counting(2));
    Assert::IsTrue(Counting(2) > Counting(1));
    Assert::IsTrue(Counting(1) != Counting(2));
    std::array<std::byte, Game::PlayerId::SIZE_BYTES> lastByte{};
    lastByte[15] = std::byte{1};
    Assert::IsTrue(Game::PlayerId() < Game::PlayerId::FromBytes(lastByte));
    Assert::IsTrue(Game::PlayerId::FromBytes(lastByte) < Counting(1)); // the first byte decides

    std::map<Game::PlayerId, int> players;
    players[Counting(3)] = 3;
    players[Counting(1)] = 1;
    players[Counting(3)] = 33;
    Assert::AreEqual(std::size_t{2}, players.size());
    Assert::AreEqual(1, players.begin()->second);
    Assert::AreEqual(33, players.at(Counting(3)));
  }

  TEST_METHOD(AnIdRoundTripsThroughTheByteStreams)
  {
    Neuron::ByteWriter writer;
    Counting(0x40).Write(writer);
    const std::vector<std::byte> bytes = writer.TakeBytes();
    Assert::AreEqual(Game::PlayerId::SIZE_BYTES, bytes.size());
    Neuron::ByteReader reader(bytes);
    Game::PlayerId read;
    Assert::IsTrue(Game::PlayerId::Read(reader, read));
    Assert::IsTrue(reader.IsComplete());
    Assert::IsTrue(read == Counting(0x40));

    // Fifteen bytes are not an id, and the output is left alone.
    Neuron::ByteReader shortReader{std::span(bytes).first(15)};
    Game::PlayerId untouched = Counting(9);
    Assert::IsFalse(Game::PlayerId::Read(shortReader, untouched));
    Assert::IsTrue(untouched == Counting(9));
  }
};

} // namespace GameCommonTests
