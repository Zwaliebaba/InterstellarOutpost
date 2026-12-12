#include "pch.h"

#include "DelayedTransport.h"

#include <limits>

namespace Neuron
{

DelayedTransport::DelayedTransport(std::unique_ptr<Transport> _inner, std::function<std::uint64_t()> _nowMs, std::uint64_t _seed)
  : m_inner(std::move(_inner)),
    m_nowMs(std::move(_nowMs)),
    m_randomState(_seed)
{
}

void DelayedTransport::SetDelay(std::uint64_t _delayMs, std::uint64_t _jitterMs) noexcept
{
  m_delayMs = _delayMs;
  m_jitterMs = _jitterMs;
}

bool DelayedTransport::Send(std::span<const std::byte> _message)
{
  return m_inner->Send(_message);
}

bool DelayedTransport::Receive(std::vector<std::byte>& _outMessage)
{
  const std::uint64_t nowMs = m_nowMs();

  std::vector<std::byte> arrived;
  while (m_inner->Receive(arrived))
  {
    // Integer arithmetic only, so every standard library agrees. The remainder is slightly biased towards the low end
    // of the range, by at most jitter / 2^64, which a latency simulation cannot see.
    const std::uint64_t jitterMs =
      (m_jitterMs == std::numeric_limits<std::uint64_t>::max()) ? NextRandom() : NextRandom() % (m_jitterMs + 1);
    std::uint64_t releaseMs = nowMs + m_delayMs + jitterMs;
    if (!m_held.empty() && releaseMs < m_held.back().releaseMs)
    {
      releaseMs = m_held.back().releaseMs; // never overtake the message before
    }
    m_held.push_back({releaseMs, std::move(arrived)});
    arrived.clear();
  }

  if (m_held.empty() || m_held.front().releaseMs > nowMs)
  {
    return false;
  }
  _outMessage = std::move(m_held.front().message);
  m_held.pop_front();
  return true;
}

void DelayedTransport::Close() noexcept
{
  m_inner->Close();
}

bool DelayedTransport::IsOpen() const noexcept
{
  return m_inner->IsOpen();
}

std::uint64_t DelayedTransport::NextRandom() noexcept
{
  // SplitMix64: a fixed, portable sequence for a given seed.
  m_randomState += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = m_randomState;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

} // namespace Neuron
