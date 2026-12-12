#include "pch.h"

#include "TickClock.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

// Binary fractions, so the sums below are exact and the assertions do not depend on rounding.
constexpr double TICK_SECONDS = 0.015625; // 1/64
constexpr double MAX_FRAME_SECONDS = 0.25;

} // namespace

TEST_CLASS(TickClockTests)
{
public:
  TEST_METHOD(TicksFallDueAsTimeAccumulates)
  {
    Neuron::TickClock clock(TICK_SECONDS, MAX_FRAME_SECONDS);
    Assert::AreEqual(0, clock.Advance(TICK_SECONDS / 2));
    Assert::AreEqual(0.5f, clock.TickFraction());
    Assert::AreEqual(1, clock.Advance(TICK_SECONDS / 2));
    Assert::AreEqual(0.0f, clock.TickFraction());
    Assert::AreEqual(3, clock.Advance(TICK_SECONDS * 3.25));
    Assert::AreEqual(0.25f, clock.TickFraction());
  }

  TEST_METHOD(ALongFrameIsCapped)
  {
    Neuron::TickClock clock(TICK_SECONDS, MAX_FRAME_SECONDS);
    Assert::AreEqual(16, clock.Advance(10.0)); // 0.25 s of 1/64 s ticks, not 640
  }

  TEST_METHOD(TimeNeverRunsBackwards)
  {
    Neuron::TickClock clock(TICK_SECONDS, MAX_FRAME_SECONDS);
    Assert::AreEqual(0, clock.Advance(-1.0));
    Assert::AreEqual(0.0f, clock.TickFraction());
  }
};

} // namespace NeuronCoreTests
