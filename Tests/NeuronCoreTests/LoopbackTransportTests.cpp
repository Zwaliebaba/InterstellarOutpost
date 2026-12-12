#include "pch.h"

#include "LoopbackTransport.h"

#include <initializer_list>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

std::vector<std::byte> Message(std::initializer_list<int> _values)
{
  std::vector<std::byte> bytes;
  for (const int value : _values)
  {
    bytes.push_back(static_cast<std::byte>(value));
  }
  return bytes;
}

} // namespace

TEST_CLASS(LoopbackTransportTests)
{
public:
  TEST_METHOD(EachEndReceivesWhatTheOtherSentInOrder)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Assert::IsTrue(pair.client->Send(Message({1})));
    Assert::IsTrue(pair.client->Send(Message({2, 3})));
    Assert::IsTrue(pair.server->Send(Message({9})));

    std::vector<std::byte> received;
    Assert::IsTrue(pair.server->Receive(received));
    Assert::IsTrue(received == Message({1}));
    Assert::IsTrue(pair.server->Receive(received));
    Assert::IsTrue(received == Message({2, 3}));
    Assert::IsFalse(pair.server->Receive(received));

    Assert::IsTrue(pair.client->Receive(received));
    Assert::IsTrue(received == Message({9}));
    Assert::IsFalse(pair.client->Receive(received));
  }

  TEST_METHOD(AnEmptyMessageIsStillAMessage)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Assert::IsTrue(pair.client->Send({}));
    std::vector<std::byte> received = Message({5});
    Assert::IsTrue(pair.server->Receive(received));
    Assert::IsTrue(received.empty());
  }

  TEST_METHOD(ClosingEitherEndClosesBothButDeliversWhatWasSent)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    Assert::IsTrue(pair.client->Send(Message({1})));
    pair.client->Close();
    Assert::IsFalse(pair.server->IsOpen());
    Assert::IsFalse(pair.server->Send(Message({2})));
    std::vector<std::byte> received;
    Assert::IsTrue(pair.server->Receive(received));
    Assert::IsTrue(received == Message({1}));
  }

  TEST_METHOD(DestroyingAnEndClosesTheConnection)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    pair.client.reset();
    Assert::IsFalse(pair.server->IsOpen());
  }
};

} // namespace NeuronCoreTests
