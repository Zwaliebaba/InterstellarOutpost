#include "pch.h"

#include "StreamTransport.h"

#include <algorithm>
#include <initializer_list>
#include <thread>
#include <utility>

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

// Message _index of a burst: its index in two bytes, then as many bytes again as the index says, up to 40.
std::vector<std::byte> BurstMessage(int _index)
{
  std::vector<std::byte> bytes = Bytes({_index & 0xFF, (_index >> 8) & 0xFF});
  bytes.resize(2 + static_cast<std::size_t>(_index % 41), static_cast<std::byte>(_index & 0xFF));
  return bytes;
}

std::vector<std::byte> Framed(std::initializer_list<std::vector<std::byte>> _messages)
{
  std::vector<std::byte> stream;
  for (const std::vector<std::byte>& message : _messages)
  {
    Assert::IsTrue(Neuron::MessageFramer::Encode(message, stream));
  }
  return stream;
}

// A stream that keeps what is sent on it and lets the test play the stream's thread.
class RecordingStream final : public Neuron::StreamTransport
{
public:
  using StreamTransport::OnBytesReceived;
  using StreamTransport::OnStreamClosed;

  std::vector<std::vector<std::byte>> frames;
  int closeStreamCalls = 0;
  bool refuseFrames = false;

private:
  bool SendFrame(std::vector<std::byte> _frame) override
  {
    if (refuseFrames)
    {
      return false;
    }
    frames.push_back(std::move(_frame));
    return true;
  }

  void CloseStream() noexcept override
  {
    ++closeStreamCalls;
  }
};

} // namespace

TEST_CLASS(StreamTransportTests)
{
public:
  TEST_METHOD(SendHandsTheStreamOneFramePerMessage)
  {
    RecordingStream stream;
    Assert::IsTrue(stream.Send(Bytes({1, 2})));
    Assert::IsTrue(stream.Send({}));
    Assert::AreEqual(static_cast<std::size_t>(2), stream.frames.size());
    Assert::IsTrue(stream.frames[0] == Framed({Bytes({1, 2})}));
    Assert::IsTrue(stream.frames[1] == Framed({{}}));
  }

  TEST_METHOD(SplitAndJoinedFramesArriveAsWholeMessages)
  {
    RecordingStream stream;
    const std::vector<std::byte> bytes = Framed({Bytes({1}), Bytes({2, 3}), {}, Bytes({4, 5, 6})});
    // Frames joined in the first chunk, and one split across the second and third.
    Assert::IsTrue(stream.OnBytesReceived(std::span(bytes).first(11)));
    Assert::IsTrue(stream.OnBytesReceived(std::span(bytes).subspan(11, 6)));
    Assert::IsTrue(stream.OnBytesReceived(std::span(bytes).subspan(17)));

    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({1}));
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({2, 3}));
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received.empty());
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({4, 5, 6}));
    Assert::IsFalse(stream.Receive(received));
    Assert::IsTrue(stream.IsOpen());
  }

  TEST_METHOD(OneByteAtATimeIsEnough)
  {
    RecordingStream stream;
    const std::vector<std::byte> bytes = Framed({Bytes({7, 8, 9}), Bytes({10})});
    for (const std::byte value : bytes)
    {
      Assert::IsTrue(stream.OnBytesReceived(std::span(&value, 1)));
    }
    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({7, 8, 9}));
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({10}));
  }

  TEST_METHOD(ALengthOverTheLimitClosesButKeepsWhatCameBefore)
  {
    RecordingStream stream;
    std::vector<std::byte> bytes = Framed({Bytes({1})});
    const std::vector<std::byte> overLimit = Bytes({0x01, 0x00, 0x01, 0x00, 0x00});
    bytes.insert(bytes.end(), overLimit.begin(), overLimit.end());
    Assert::IsFalse(stream.OnBytesReceived(bytes));
    Assert::IsFalse(stream.IsOpen());
    Assert::IsFalse(stream.Send(Bytes({2})));
    Assert::IsTrue(stream.frames.empty());

    // What arrives afterwards is dropped quietly: the stream is already being aborted.
    Assert::IsTrue(stream.OnBytesReceived(Framed({Bytes({3})})));

    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({1}));
    Assert::IsFalse(stream.Receive(received));
  }

  TEST_METHOD(SendingAMessageOverTheLimitClosesTheConnection)
  {
    RecordingStream stream;
    Assert::IsTrue(stream.Send(std::vector<std::byte>(Neuron::MAX_MESSAGE_BYTES)));
    Assert::IsFalse(stream.Send(std::vector<std::byte>(Neuron::MAX_MESSAGE_BYTES + 1)));
    Assert::IsFalse(stream.IsOpen());
    Assert::AreEqual(1, stream.closeStreamCalls);
    Assert::AreEqual(static_cast<std::size_t>(1), stream.frames.size());
  }

  TEST_METHOD(AStreamThatRefusesAFrameClosesTheConnection)
  {
    RecordingStream stream;
    stream.refuseFrames = true;
    Assert::IsFalse(stream.Send(Bytes({1})));
    Assert::IsFalse(stream.IsOpen());
    Assert::AreEqual(1, stream.closeStreamCalls);
  }

  TEST_METHOD(ATruncatedFrameAtTheEndIsDropped)
  {
    RecordingStream stream;
    std::vector<std::byte> bytes = Framed({Bytes({1, 2}), Bytes({3, 4, 5})});
    bytes.pop_back();
    Assert::IsTrue(stream.OnBytesReceived(bytes));
    stream.OnStreamClosed();
    Assert::IsFalse(stream.IsOpen());

    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({1, 2}));
    Assert::IsFalse(stream.Receive(received));
    Assert::AreEqual(0, stream.closeStreamCalls);
  }

  TEST_METHOD(TheStreamEndingClosesButDeliversWhatArrived)
  {
    RecordingStream stream;
    Assert::IsTrue(stream.OnBytesReceived(Framed({Bytes({6})})));
    stream.OnStreamClosed();
    Assert::IsFalse(stream.IsOpen());
    Assert::IsFalse(stream.Send(Bytes({1})));
    Assert::IsTrue(stream.frames.empty());
    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({6}));
  }

  TEST_METHOD(ClosingAsksTheStreamToFinishOnce)
  {
    RecordingStream stream;
    Assert::IsTrue(stream.OnBytesReceived(Framed({Bytes({6})})));
    stream.Close();
    stream.Close();
    Assert::AreEqual(1, stream.closeStreamCalls);
    Assert::IsFalse(stream.IsOpen());
    Assert::IsFalse(stream.Send(Bytes({1})));

    // A message that arrived before the close is delivered; one that arrives after it is not.
    Assert::IsTrue(stream.OnBytesReceived(Framed({Bytes({7})})));
    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(received == Bytes({6}));
    Assert::IsFalse(stream.Receive(received));
  }

  TEST_METHOD(APeerThatOutrunsTheGameIsCutOff)
  {
    RecordingStream stream;
    const std::vector<std::byte> frame = Framed({std::vector<std::byte>(Neuron::MAX_MESSAGE_BYTES)});
    const std::size_t fitting = Neuron::MAX_QUEUED_BYTES / Neuron::MAX_MESSAGE_BYTES;
    for (std::size_t count = 0; count < fitting; ++count)
    {
      Assert::IsTrue(stream.OnBytesReceived(frame));
    }
    Assert::IsTrue(stream.IsOpen());
    Assert::IsFalse(stream.OnBytesReceived(frame));
    Assert::IsFalse(stream.IsOpen());

    // Taking messages makes room, but the connection stays closed.
    std::vector<std::byte> received;
    Assert::IsTrue(stream.Receive(received));
    Assert::IsTrue(stream.OnBytesReceived(frame));
    Assert::IsFalse(stream.IsOpen());
  }

  TEST_METHOD(ABurstFromAnotherThreadArrivesCompleteAndInOrder)
  {
    constexpr int COUNT = 1000;
    RecordingStream stream;
    std::vector<std::byte> bytes;
    for (int index = 0; index < COUNT; ++index)
    {
      Assert::IsTrue(Neuron::MessageFramer::Encode(BurstMessage(index), bytes));
    }

    // The stream's thread hands the bytes in, in chunks of 1 to 97 bytes, while this thread takes messages as they come.
    std::thread reader(
      [&stream, &bytes]
      {
        std::size_t offset = 0;
        for (std::size_t chunk = 1; offset < bytes.size(); chunk = chunk % 97 + 1)
        {
          const std::size_t length = std::min(chunk, bytes.size() - offset);
          if (!stream.OnBytesReceived(std::span(bytes).subspan(offset, length)))
          {
            return;
          }
          offset += length;
        }
        stream.OnStreamClosed();
      });

    // Closing is the reader's last act, so once this thread has seen it, one more pass takes everything.
    std::vector<std::vector<std::byte>> received;
    std::vector<std::byte> message;
    for (bool closed = false; !closed;)
    {
      closed = !stream.IsOpen();
      while (stream.Receive(message))
      {
        received.push_back(std::move(message));
        message.clear();
      }
      std::this_thread::yield();
    }
    reader.join();

    Assert::AreEqual(static_cast<std::size_t>(COUNT), received.size());
    for (int index = 0; index < COUNT; ++index)
    {
      Assert::IsTrue(received[static_cast<std::size_t>(index)] == BurstMessage(index));
    }
  }
};

} // namespace NeuronCoreTests
