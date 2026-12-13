#include "pch.h"

#include "DelayedTransport.h"
#include "LoopbackTransport.h"

#include <functional>
#include <memory>
#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

std::vector<std::byte> Message(int _value)
{
  return {static_cast<std::byte>(_value)};
}

// The sending end of a loopback pair, and the receiving end wrapped in a DelayedTransport that reads nowMs.
struct Rig
{
  std::uint64_t nowMs = 0;
  std::unique_ptr<Neuron::LoopbackTransport> sender;
  std::unique_ptr<Neuron::DelayedTransport> delayed;

  explicit Rig(std::uint64_t _seed)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    sender = std::move(pair.client);
    delayed = std::make_unique<Neuron::DelayedTransport>(std::move(pair.server), [this] { return nowMs; }, _seed);
  }

  Rig(const Rig&) = delete;
  Rig& operator=(const Rig&) = delete;
};

// Sends one message per millisecond with the given delay and jitter, and returns the millisecond each first became receivable.
std::vector<std::uint64_t> ReleaseTimes(std::uint64_t _seed, std::uint64_t _delayMs, std::uint64_t _jitterMs, int _count)
{
  Rig rig(_seed);
  rig.delayed->SetDelay(_delayMs, _jitterMs);
  std::vector<std::uint64_t> releases;
  std::vector<std::byte> received;
  for (rig.nowMs = 0; static_cast<int>(releases.size()) < _count; ++rig.nowMs)
  {
    if (rig.nowMs < static_cast<std::uint64_t>(_count))
    {
      Assert::IsTrue(rig.sender->Send(Message(static_cast<int>(rig.nowMs))));
    }
    while (rig.delayed->Receive(received))
    {
      releases.push_back(rig.nowMs);
    }
  }
  return releases;
}

} // namespace

TEST_CLASS(DelayedTransportTests)
{
public:
  TEST_METHOD(ZeroDelayPassesStraightThrough)
  {
    Rig rig(1);
    Assert::AreEqual(std::uint64_t{0}, rig.delayed->DelayMs());
    Assert::AreEqual(std::uint64_t{0}, rig.delayed->JitterMs());
    Assert::IsTrue(rig.sender->Send(Message(7)));
    Assert::IsTrue(rig.sender->Send(Message(8)));
    std::vector<std::byte> received;
    Assert::IsTrue(rig.delayed->Receive(received));
    Assert::IsTrue(received == Message(7));
    Assert::IsTrue(rig.delayed->Receive(received));
    Assert::IsTrue(received == Message(8));
    Assert::IsFalse(rig.delayed->Receive(received));
  }

  TEST_METHOD(AMessageIsHeldUntilExactlyItsDelayHasPassed)
  {
    Rig rig(1);
    rig.delayed->SetDelay(100, 0);
    Assert::AreEqual(std::uint64_t{100}, rig.delayed->DelayMs());
    rig.nowMs = 1000;
    Assert::IsTrue(rig.sender->Send(Message(1)));
    std::vector<std::byte> received;
    Assert::IsFalse(rig.delayed->Receive(received));
    rig.nowMs = 1099;
    Assert::IsFalse(rig.delayed->Receive(received));
    rig.nowMs = 1100;
    Assert::IsTrue(rig.delayed->Receive(received));
    Assert::IsTrue(received == Message(1));
    Assert::IsFalse(rig.delayed->Receive(received));
  }

  TEST_METHOD(OrderIsKeptUnderJitterLargerThanTheSpacing)
  {
    constexpr int COUNT = 200;
    constexpr std::uint64_t DELAY_MS = 50;
    constexpr std::uint64_t JITTER_MS = 80;
    Rig rig(12345);
    rig.delayed->SetDelay(DELAY_MS, JITTER_MS);
    Assert::AreEqual(JITTER_MS, rig.delayed->JitterMs());

    std::vector<int> order;
    std::vector<std::uint64_t> receivedAtMs;
    std::vector<std::byte> received;
    // One message per millisecond, so message i is sent at i. Step well past the last send plus delay plus jitter.
    for (rig.nowMs = 0; rig.nowMs < COUNT + DELAY_MS + JITTER_MS + 1; ++rig.nowMs)
    {
      if (rig.nowMs < COUNT)
      {
        Assert::IsTrue(rig.sender->Send(Message(static_cast<int>(rig.nowMs))));
      }
      while (rig.delayed->Receive(received))
      {
        order.push_back(std::to_integer<int>(received[0]));
        receivedAtMs.push_back(rig.nowMs);
      }
    }

    Assert::AreEqual(static_cast<std::size_t>(COUNT), order.size());
    for (int i = 0; i < COUNT; ++i)
    {
      Assert::AreEqual(i, order[static_cast<std::size_t>(i)]);
      // No sooner than its own delay, and all of them out by the last send plus the delay plus the jitter.
      Assert::IsTrue(receivedAtMs[static_cast<std::size_t>(i)] >= static_cast<std::uint64_t>(i) + DELAY_MS);
      Assert::IsTrue(receivedAtMs[static_cast<std::size_t>(i)] <= (COUNT - 1) + DELAY_MS + JITTER_MS);
    }
  }

  TEST_METHOD(TheSameSeedGivesTheSameReleaseTimes)
  {
    const std::vector<std::uint64_t> first = ReleaseTimes(99, 20, 40, 100);
    const std::vector<std::uint64_t> second = ReleaseTimes(99, 20, 40, 100);
    Assert::IsTrue(first == second);
  }

  TEST_METHOD(ADifferentSeedGivesDifferentReleaseTimes)
  {
    const std::vector<std::uint64_t> first = ReleaseTimes(1, 20, 40, 100);
    const std::vector<std::uint64_t> second = ReleaseTimes(2, 20, 40, 100);
    Assert::IsTrue(first != second);
  }

  TEST_METHOD(ChangingTheDelayLeavesHeldMessagesAlone)
  {
    Rig rig(1);
    rig.delayed->SetDelay(100, 0);
    Assert::IsTrue(rig.sender->Send(Message(1)));
    std::vector<std::byte> received;
    Assert::IsFalse(rig.delayed->Receive(received)); // seen at 0, held until 100

    rig.delayed->SetDelay(10, 0);
    rig.nowMs = 50;
    Assert::IsTrue(rig.sender->Send(Message(2)));
    Assert::IsFalse(rig.delayed->Receive(received)); // seen at 50: due at 60, but behind the first, which is due at 100
    rig.nowMs = 99;
    Assert::IsFalse(rig.delayed->Receive(received));
    rig.nowMs = 100;
    Assert::IsTrue(rig.delayed->Receive(received));
    Assert::IsTrue(received == Message(1));
    Assert::IsTrue(rig.delayed->Receive(received)); // raised to the first one's time, not delayed any further
    Assert::IsTrue(received == Message(2));

    // A longer delay set afterwards does not push back a message that is already held.
    rig.nowMs = 200;
    Assert::IsTrue(rig.sender->Send(Message(3)));
    Assert::IsFalse(rig.delayed->Receive(received)); // seen at 200, due at 210
    rig.delayed->SetDelay(1000, 0);
    rig.nowMs = 210;
    Assert::IsTrue(rig.delayed->Receive(received));
    Assert::IsTrue(received == Message(3));
  }

  TEST_METHOD(MessagesHeldAtCloseAreStillDelivered)
  {
    Rig rig(1);
    rig.delayed->SetDelay(100, 0);
    Assert::IsTrue(rig.sender->Send(Message(4)));
    std::vector<std::byte> received;
    Assert::IsFalse(rig.delayed->Receive(received));
    rig.sender->Close();
    Assert::IsFalse(rig.delayed->IsOpen());
    Assert::IsFalse(rig.delayed->Receive(received)); // still held
    rig.nowMs = 100;
    Assert::IsTrue(rig.delayed->Receive(received));
    Assert::IsTrue(received == Message(4));
    Assert::IsFalse(rig.delayed->Receive(received));
  }

  TEST_METHOD(CloseAndIsOpenPassThrough)
  {
    Rig rig(1);
    Assert::IsTrue(rig.delayed->IsOpen());
    rig.delayed->Close();
    Assert::IsFalse(rig.delayed->IsOpen());
    Assert::IsFalse(rig.sender->IsOpen());
    Assert::IsFalse(rig.delayed->Send(Message(1)));
  }

  TEST_METHOD(SendIsNotDelayed)
  {
    Rig rig(1);
    rig.delayed->SetDelay(500, 100);
    Assert::IsTrue(rig.delayed->Send(Message(6)));
    std::vector<std::byte> received;
    Assert::IsTrue(rig.sender->Receive(received));
    Assert::IsTrue(received == Message(6));
  }
};

} // namespace NeuronCoreTests
