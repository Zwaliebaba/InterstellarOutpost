#include "pch.h"

#include "TickClock.h"

namespace Neuron
{

int TickClock::Advance(double _frameSeconds) noexcept
{
  m_accumulatorSeconds += std::clamp(_frameSeconds, 0.0, m_maxFrameSeconds);
  int ticks = 0;
  while (m_accumulatorSeconds >= m_tickSeconds)
  {
    m_accumulatorSeconds -= m_tickSeconds;
    ++ticks;
  }
  return ticks;
}

} // namespace Neuron
