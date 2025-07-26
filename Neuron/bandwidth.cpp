#include "pch.h"
#include "bandwidth.h"
#include "hi_res_time.h"

BandwidthCounter::BandwidthCounter()
  : m_since(0),
    m_count(0),
    m_rate(0) {}

void BandwidthCounter::Count(unsigned _numBytes)
{
  constexpr float interval = 5.0;
  float now = GetHighResTime();
  float period = now - m_since;

  if (period > interval)
  {
    m_rate = m_count / period;
    m_count = 0;
    m_since = now;
  }

  m_count += _numBytes;
}
