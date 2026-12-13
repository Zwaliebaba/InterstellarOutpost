#include "pch.h"

#include "MessageFramer.h"

#include <initializer_list>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

std::vector<std::byte> Bytes(std::initializer_list<int> _values)
{
  std::vector<std::byte> bytes;
  for (const int value : _values)
  {
    bytes.push_back(static_cast<std::byte>(value));
  }
  return bytes;
}

// A message whose bytes count up from _first, so that a byte out of place shows.
std::vector<std::byte> Counting(std::size_t _length, int _first)
{
  std::vector<std::byte> bytes(_length);
  for (std::size_t index = 0; index < _length; ++index)
  {
    bytes[index] = static_cast<std::byte>((static_cast<std::size_t>(_first) + index) & 0xFFu);
  }
  return bytes;
}

std::vector<std::byte> Framed(const std::vector<std::vector<std::byte>>& _messages)
{
  std::vector<std::byte> stream;
  for (const std::vector<std::byte>& message : _messages)
  {
    Assert::IsTrue(Neuron::MessageFramer::Encode(message, stream));
  }
  return stream;
}

} // namespace

TEST_CLASS(MessageFramerTests)
{
public:
  TEST_METHOD(AFrameIsTheLittleEndianLengthThenTheMessage)
  {
    std::vector<std::byte> frame;
    Assert::IsTrue(Neuron::MessageFramer::Encode(Counting(258, 7), frame));
    Assert::AreEqual(static_cast<std::size_t>(262), frame.size());
    Assert::IsTrue(std::vector<std::byte>(frame.begin(), frame.begin() + 4) == Bytes({2, 1, 0, 0}));
    Assert::IsTrue(std::vector<std::byte>(frame.begin() + 4, frame.end()) == Counting(258, 7));
  }

  TEST_METHOD(EncodingAppendsToWhatIsThere)
  {
    std::vector<std::byte> stream = Bytes({9});
    Assert::IsTrue(Neuron::MessageFramer::Encode(Bytes({5}), stream));
    Assert::IsTrue(stream == Bytes({9, 1, 0, 0, 0, 5}));
  }

  TEST_METHOD(AMessageAtTheLimitIsFramedAndOneOverIsNot)
  {
    std::vector<std::byte> frame;
    Assert::IsTrue(Neuron::MessageFramer::Encode(Counting(Neuron::MAX_MESSAGE_BYTES, 0), frame));
    Assert::AreEqual(Neuron::MAX_MESSAGE_BYTES + Neuron::FRAME_HEADER_BYTES, frame.size());

    std::vector<std::byte> refused = Bytes({1});
    Assert::IsFalse(Neuron::MessageFramer::Encode(Counting(Neuron::MAX_MESSAGE_BYTES + 1, 0), refused));
    Assert::IsTrue(refused == Bytes({1}));
  }

  TEST_METHOD(FramesJoinedInOneChunkComeBackInOrder)
  {
    const std::vector<std::vector<std::byte>> sent = {Counting(3, 1), {}, Counting(300, 50), Counting(1, 9)};
    Neuron::MessageFramer framer;
    std::vector<std::vector<std::byte>> received;
    Assert::IsTrue(framer.Decode(Framed(sent), received));
    Assert::IsTrue(received == sent);
    Assert::IsTrue(framer.IsBetweenFrames());
  }

  TEST_METHOD(AFrameSplitAnywhereComesBackWhole)
  {
    const std::vector<std::vector<std::byte>> sent = {Counting(10, 3), Counting(5, 40)};
    const std::vector<std::byte> stream = Framed(sent);
    for (std::size_t split = 0; split <= stream.size(); ++split)
    {
      Neuron::MessageFramer framer;
      std::vector<std::vector<std::byte>> received;
      Assert::IsTrue(framer.Decode(std::span(stream).first(split), received));
      Assert::IsTrue(framer.Decode(std::span(stream).subspan(split), received));
      Assert::IsTrue(received == sent);
    }
  }

  TEST_METHOD(OneByteAtATimeHandsOutEachMessageWithItsLastByte)
  {
    const std::vector<std::vector<std::byte>> sent = {Counting(4, 1), {}, {}, Counting(2, 8)};
    const std::vector<std::byte> stream = Framed(sent);
    Neuron::MessageFramer framer;
    std::vector<std::vector<std::byte>> received;
    std::vector<std::size_t> completedAt;
    for (std::size_t index = 0; index < stream.size(); ++index)
    {
      const std::size_t before = received.size();
      Assert::IsTrue(framer.Decode(std::span(stream).subspan(index, 1), received));
      for (std::size_t count = before; count < received.size(); ++count)
      {
        completedAt.push_back(index);
      }
    }
    Assert::IsTrue(received == sent);
    // Each empty message is complete with the last byte of its header.
    Assert::IsTrue(completedAt == std::vector<std::size_t>{7, 11, 15, 21});
  }

  TEST_METHOD(AnEmptyChunkChangesNothing)
  {
    Neuron::MessageFramer framer;
    std::vector<std::vector<std::byte>> received;
    Assert::IsTrue(framer.Decode({}, received));
    Assert::IsTrue(received.empty());
    Assert::IsTrue(framer.IsBetweenFrames());
  }

  TEST_METHOD(ALengthAtTheLimitIsAcceptedAndOneOverFailsForGood)
  {
    Neuron::MessageFramer framer;
    std::vector<std::vector<std::byte>> received;
    Assert::IsTrue(framer.Decode(Framed({Counting(Neuron::MAX_MESSAGE_BYTES, 0)}), received));
    Assert::AreEqual(static_cast<std::size_t>(1), received.size());

    // 65 537 bytes claimed, after one good message in the same chunk.
    std::vector<std::byte> stream = Framed({Bytes({4})});
    const std::vector<std::byte> overLimit = Bytes({0x01, 0x00, 0x01, 0x00});
    stream.insert(stream.end(), overLimit.begin(), overLimit.end());
    Assert::IsFalse(framer.Decode(stream, received));
    Assert::AreEqual(static_cast<std::size_t>(2), received.size());
    Assert::IsTrue(received.back() == Bytes({4}));
    Assert::IsTrue(framer.HasFailed());

    // Sticky: a well-formed frame afterwards is not taken.
    Assert::IsFalse(framer.Decode(Framed({Bytes({1})}), received));
    Assert::AreEqual(static_cast<std::size_t>(2), received.size());
    Assert::IsFalse(framer.IsBetweenFrames());
  }

  TEST_METHOD(TheLargestLengthTheHeaderCanHoldFails)
  {
    Neuron::MessageFramer framer;
    std::vector<std::vector<std::byte>> received;
    Assert::IsFalse(framer.Decode(Bytes({0xFF, 0xFF, 0xFF, 0xFF}), received));
    Assert::IsTrue(received.empty());
  }

  TEST_METHOD(ATruncatedFrameIsNotAMessage)
  {
    std::vector<std::byte> stream = Framed({Counting(6, 2), Counting(6, 20)});
    stream.pop_back();
    Neuron::MessageFramer framer;
    std::vector<std::vector<std::byte>> received;
    Assert::IsTrue(framer.Decode(stream, received));
    Assert::AreEqual(static_cast<std::size_t>(1), received.size());
    Assert::IsTrue(received.front() == Counting(6, 2));
    Assert::IsFalse(framer.IsBetweenFrames());

    // A header cut short is part of a frame too.
    Neuron::MessageFramer headerOnly;
    Assert::IsTrue(headerOnly.Decode(Bytes({1, 0}), received));
    Assert::IsFalse(headerOnly.IsBetweenFrames());
  }
};

} // namespace NeuronCoreTests
