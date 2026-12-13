// The count, mean, median and 99th percentile of a run of timings (Design/MVP-Network.md §2).
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace Neuron
{

/// Collects samples and reports on them. A sample is a whole number of whatever unit the caller times in: the measurement
/// run adds nanoseconds, and names the unit where it reports. Every figure of an empty collection is 0.
class TickStatistics
{
public:
  void Add(std::int64_t _sample);

  /// Forgets every sample.
  void Clear() noexcept
  {
    m_samples.clear();
  }

  [[nodiscard]] std::size_t Count() const noexcept
  {
    return m_samples.size();
  }

  [[nodiscard]] double Mean() const noexcept;

  /// The middle sample, or the mean of the two middle ones when the count is even.
  [[nodiscard]] double Median() const;

  /// The nearest-rank percentile: the smallest sample such that _percent of the samples are no greater, which is the
  /// ceil(_percent / 100 * count)-th smallest. A _percent above 100 is 100, and one below 1 is the smallest sample.
  [[nodiscard]] std::int64_t Percentile(int _percent) const;

  [[nodiscard]] std::int64_t Percentile99() const
  {
    return Percentile(99);
  }

  /// Every sample, in the order added.
  [[nodiscard]] std::span<const std::int64_t> Samples() const noexcept
  {
    return m_samples;
  }

private:
  std::vector<std::int64_t> m_samples;
};

} // namespace Neuron
