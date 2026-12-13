#include "pch.h"

#include "TickStatistics.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

/// The samples 1 to _count, added in a scrambled order so the statistics cannot rely on the order they arrive in.
Neuron::TickStatistics OneToCount(std::int64_t _count)
{
  Neuron::TickStatistics statistics;
  // A step coprime with every count used here visits each of 1 to _count once.
  const std::int64_t step = 7919;
  std::int64_t sample = 0;
  for (std::int64_t index = 0; index < _count; ++index)
  {
    sample = (sample + step) % _count;
    statistics.Add(sample + 1);
  }
  return statistics;
}

} // namespace

TEST_CLASS(TickStatisticsTests)
{
public:
  TEST_METHOD(EmptyGivesZeroEverywhere)
  {
    const Neuron::TickStatistics statistics;
    Assert::AreEqual<std::size_t>(0, statistics.Count());
    Assert::AreEqual(0.0, statistics.Mean());
    Assert::AreEqual(0.0, statistics.Median());
    Assert::AreEqual<std::int64_t>(0, statistics.Percentile99());
  }

  TEST_METHOD(OneSampleIsEveryFigure)
  {
    Neuron::TickStatistics statistics;
    statistics.Add(42);
    Assert::AreEqual<std::size_t>(1, statistics.Count());
    Assert::AreEqual(42.0, statistics.Mean());
    Assert::AreEqual(42.0, statistics.Median());
    Assert::AreEqual<std::int64_t>(42, statistics.Percentile99());
  }

  TEST_METHOD(MedianOfAnOddCountIsTheMiddleSample)
  {
    Neuron::TickStatistics statistics;
    for (const std::int64_t sample : {9, 1, 5, 3, 7})
    {
      statistics.Add(sample);
    }
    Assert::AreEqual(5.0, statistics.Median());
    Assert::AreEqual(5.0, statistics.Mean());
  }

  TEST_METHOD(MedianOfAnEvenCountIsTheMeanOfTheTwoMiddleSamples)
  {
    Neuron::TickStatistics statistics;
    for (const std::int64_t sample : {10, 40, 20, 30})
    {
      statistics.Add(sample);
    }
    Assert::AreEqual(25.0, statistics.Median());
  }

  TEST_METHOD(NinetyNinthPercentileOfOneHundredSamplesIsTheNinetyNinthSmallest)
  {
    const Neuron::TickStatistics statistics = OneToCount(100);
    Assert::AreEqual<std::size_t>(100, statistics.Count());
    Assert::AreEqual<std::int64_t>(99, statistics.Percentile99());
    Assert::AreEqual(50.5, statistics.Median());
  }

  TEST_METHOD(NinetyNinthPercentileOfOneThousandSamplesIsTheNineHundredNinetiethSmallest)
  {
    const Neuron::TickStatistics statistics = OneToCount(1000);
    Assert::AreEqual<std::int64_t>(990, statistics.Percentile99());
    Assert::AreEqual(500.5, statistics.Median());
    Assert::AreEqual(500.5, statistics.Mean());
  }

  TEST_METHOD(PercentileRoundsTheRankUp)
  {
    // 101 samples: ceil(0.99 * 101) = 100, so the hundredth smallest.
    const Neuron::TickStatistics statistics = OneToCount(101);
    Assert::AreEqual<std::int64_t>(100, statistics.Percentile99());
    Assert::AreEqual<std::int64_t>(101, statistics.Percentile(100));
    Assert::AreEqual<std::int64_t>(2, statistics.Percentile(1)); // ceil(1.01) = 2
  }

  TEST_METHOD(PercentileOutsideOneToOneHundredIsClamped)
  {
    const Neuron::TickStatistics statistics = OneToCount(10);
    Assert::AreEqual<std::int64_t>(1, statistics.Percentile(0));
    Assert::AreEqual<std::int64_t>(10, statistics.Percentile(250));
  }

  TEST_METHOD(ClearForgetsTheSamples)
  {
    Neuron::TickStatistics statistics = OneToCount(10);
    statistics.Clear();
    Assert::AreEqual<std::size_t>(0, statistics.Count());
    Assert::AreEqual(0.0, statistics.Mean());
  }
};

} // namespace NeuronCoreTests
