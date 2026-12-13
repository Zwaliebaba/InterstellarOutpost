#include "pch.h"

#include "ConnectionTable.h"
#include "LoopbackTransport.h"

#include <memory>
#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronServerTests
{

namespace
{

constexpr std::array<std::byte, 1> PING{std::byte{7}};

} // namespace

TEST_CLASS(ConnectionTableTests)
{
public:
  TEST_METHOD(MessagesArriveWithTheirConnection)
  {
    Neuron::ConnectionTable table;
    Neuron::LoopbackTransport::Pair first = Neuron::LoopbackTransport::CreatePair();
    Neuron::LoopbackTransport::Pair second = Neuron::LoopbackTransport::CreatePair();
    const Neuron::ConnectionId firstId = table.Add(std::move(first.server));
    const Neuron::ConnectionId secondId = table.Add(std::move(second.server));
    Assert::IsTrue(firstId != secondId);

    Assert::IsTrue(second.client->Send(PING));
    Assert::IsTrue(first.client->Send(PING));
    const std::vector<Neuron::ReceivedMessage> messages = table.ReceiveAll();
    Assert::AreEqual(std::size_t{2}, messages.size());
    Assert::IsTrue(messages[0].connection == firstId); // connections in the order they were added
    Assert::IsTrue(messages[1].connection == secondId);
    Assert::IsTrue(table.ReceiveAll().empty());
  }

  TEST_METHOD(SendReachesOnlyThatConnection)
  {
    Neuron::ConnectionTable table;
    Neuron::LoopbackTransport::Pair first = Neuron::LoopbackTransport::CreatePair();
    Neuron::LoopbackTransport::Pair second = Neuron::LoopbackTransport::CreatePair();
    const Neuron::ConnectionId firstId = table.Add(std::move(first.server));
    table.Add(std::move(second.server));

    Assert::IsTrue(table.Send(firstId, PING));
    std::vector<std::byte> received;
    Assert::IsTrue(first.client->Receive(received));
    Assert::IsFalse(second.client->Receive(received));
    Assert::IsFalse(table.Send(static_cast<Neuron::ConnectionId>(999), PING));
  }

  TEST_METHOD(ClosedConnectionsAreRemovedAndReportedOnce)
  {
    Neuron::ConnectionTable table;
    Neuron::LoopbackTransport::Pair first = Neuron::LoopbackTransport::CreatePair();
    Neuron::LoopbackTransport::Pair second = Neuron::LoopbackTransport::CreatePair();
    const Neuron::ConnectionId firstId = table.Add(std::move(first.server));
    const Neuron::ConnectionId secondId = table.Add(std::move(second.server));

    first.client.reset();  // the client went away
    table.Close(secondId); // the server closed this one
    Assert::IsFalse(second.client->IsOpen());
    const std::vector<Neuron::ConnectionId> closed = table.RemoveClosed();
    Assert::AreEqual(std::size_t{2}, closed.size());
    Assert::IsTrue(closed[0] == firstId && closed[1] == secondId);
    Assert::AreEqual(std::size_t{0}, table.Count());
    Assert::IsTrue(table.RemoveClosed().empty());
  }

  TEST_METHOD(IdsAreNotReused)
  {
    Neuron::ConnectionTable table;
    Neuron::LoopbackTransport::Pair first = Neuron::LoopbackTransport::CreatePair();
    const Neuron::ConnectionId firstId = table.Add(std::move(first.server));
    first.client.reset();
    static_cast<void>(table.RemoveClosed());
    Neuron::LoopbackTransport::Pair second = Neuron::LoopbackTransport::CreatePair();
    Assert::IsTrue(table.Add(std::move(second.server)) != firstId);
  }
};

} // namespace NeuronServerTests
