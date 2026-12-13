#include "pch.h"

#include "TickStatistics.h"

namespace Neuron
{

void TickStatistics::Add(std::int64_t _sample)
{
  m_samples.push_back(_sample);
}

double TickStatistics::Mean() const noexcept
{
  if (m_samples.empty())
  {
    return 0.0;
  }
  // Summed in long double so a long run of large samples does not lose the low digits.
  long double total = 0.0L;
  for (const std::int64_t sample : m_samples)
  {
    total += static_cast<long double>(sample);
  }
  return static_cast<double>(total / static_cast<long double>(m_samples.size()));
}

double TickStatistics::Median() const
{
  if (m_samples.empty())
  {
    return 0.0;
  }
  std::vector<std::int64_t> sorted = m_samples;
  std::sort(sorted.begin(), sorted.end());
  const std::size_t middle = sorted.size() / 2;
  if (sorted.size() % 2 == 1)
  {
    return static_cast<double>(sorted[middle]);
  }
  return (static_cast<double>(sorted[middle - 1]) + static_cast<double>(sorted[middle])) / 2.0;
}

std::int64_t TickStatistics::Percentile(int _percent) const
{
  if (m_samples.empty())
  {
    return 0;
  }
  std::vector<std::int64_t> sorted = m_samples;
  std::sort(sorted.begin(), sorted.end());
  const std::size_t percent = static_cast<std::size_t>(std::clamp(_percent, 1, 100));
  // ceil(percent * count / 100) in integers, so no float rounding decides which sample is picked.
  const std::size_t rank = (percent * sorted.size() + 99) / 100;
  return sorted[rank - 1];
}

} // namespace Neuron
