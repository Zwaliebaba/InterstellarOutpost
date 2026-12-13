#include "pch.h"

#include "CountingTransport.h"
#include "LoopbackTransport.h"

#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

std::vector<std::byte> Bytes(std::size_t _count)
{
  return std::vector<std::byte>(_count, std::byte{7});
}

} // namespace

TEST_CLASS(CountingTransportTests)
{
public:
  TEST_METHOD(CountsStartAtZero)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    const Neuron::CountingTransport counting(std::move(pair.server));
    Assert::AreEqual<std::uint64_t>(0, counting.BytesSent());
    Assert::AreEqual<std::uint64_t>(0, counting.MessagesSent());
    Assert::AreEqual<std::uint64_t>(0, counting.BytesReceived());
    Assert::AreEqual<std::uint64_t>(0, counting.MessagesReceived());
  }

  TEST_METHOD(ForwardsAndCountsWhatItSends)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Neuron::CountingTransport counting(std::move(pair.server));
    Assert::IsTrue(counting.Send(Bytes(10)));
    Assert::IsTrue(counting.Send(Bytes(25)));
    Assert::AreEqual<std::uint64_t>(35, counting.BytesSent());
    Assert::AreEqual<std::uint64_t>(2, counting.MessagesSent());

    std::vector<std::byte> message;
    Assert::IsTrue(pair.client->Receive(message));
    Assert::AreEqual<std::size_t>(10, message.size());
    Assert::IsTrue(pair.client->Receive(message));
    Assert::AreEqual<std::size_t>(25, message.size());
    Assert::AreEqual<std::uint64_t>(0, counting.BytesReceived());
  }

  TEST_METHOD(ForwardsAndCountsWhatItReceives)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Neuron::CountingTransport counting(std::move(pair.server));
    Assert::IsTrue(pair.client->Send(Bytes(4)));
    Assert::IsTrue(pair.client->Send(Bytes(6)));

    std::vector<std::byte> message;
    Assert::IsTrue(counting.Receive(message));
    Assert::AreEqual<std::size_t>(4, message.size());
    Assert::IsTrue(counting.Receive(message));
    Assert::AreEqual<std::size_t>(6, message.size());
    Assert::AreEqual<std::uint64_t>(10, counting.BytesReceived());
    Assert::AreEqual<std::uint64_t>(2, counting.MessagesReceived());
    Assert::AreEqual<std::uint64_t>(0, counting.BytesSent());
  }

  TEST_METHOD(AReceiveThatFindsNothingCountsNothing)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Neuron::CountingTransport counting(std::move(pair.server));
    std::vector<std::byte> message;
    Assert::IsFalse(counting.Receive(message));
    Assert::AreEqual<std::uint64_t>(0, counting.MessagesReceived());
  }

  TEST_METHOD(AFailedSendIsNotCounted)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Neuron::CountingTransport counting(std::move(pair.server));
    Assert::IsTrue(counting.Send(Bytes(3)));
    pair.client->Close();
    Assert::IsFalse(counting.IsOpen());
    Assert::IsFalse(counting.Send(Bytes(100)));
    Assert::AreEqual<std::uint64_t>(3, counting.BytesSent());
    Assert::AreEqual<std::uint64_t>(1, counting.MessagesSent());
  }

  TEST_METHOD(CloseAndIsOpenReachTheInnerTransport)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Neuron::CountingTransport counting(std::move(pair.server));
    Assert::IsTrue(counting.IsOpen());
    Assert::IsTrue(pair.client->IsOpen());
    counting.Close();
    Assert::IsFalse(counting.IsOpen());
    Assert::IsFalse(pair.client->IsOpen());
  }
};

} // namespace NeuronCoreTests
