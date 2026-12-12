// Latency for the in-process server: wraps a Transport and holds what it receives (MVP-Combat.md §6).
#pragma once

#include "Transport.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>

namespace Neuron
{

/// Simulates one-way delay and jitter on the in-process loopback, so the game can be played the way it will feel over a
/// network. The executable wraps both ends of a LoopbackTransport pair, so each direction is delayed on its own. The
/// delay is applied where messages are received: each one is stamped with a release time when it is first seen, and
/// Receive hands it out once the clock reaches that time. Messages are never reordered, which is what a reliable
/// ordered stream does too: a message that draws a short delay waits for the one before it. Packet loss is not
/// simulated, deliberately, because the loopback it stands in for is reliable.
///
/// The jitter comes from a pinned generator written in DelayedTransport.cpp, so one seed gives one sequence on every
/// compiler and platform. A message is stamped when a Receive call finds it, so the clock is only as fine as the calls.
class DelayedTransport final : public Transport
{
public:
  /// _nowMs is the clock, in milliseconds; only differences between its readings matter. The delay and the jitter both
  /// start at zero, which makes this behave exactly like _inner.
  DelayedTransport(std::unique_ptr<Transport> _inner, std::function<std::uint64_t()> _nowMs, std::uint64_t _seed);

  /// Each message that arrives from now on is released _delayMs plus a jitter drawn evenly from 0 to _jitterMs (both
  /// ends included) after it is seen. Messages already held keep the release times they were given.
  void SetDelay(std::uint64_t _delayMs, std::uint64_t _jitterMs) noexcept;

  [[nodiscard]] std::uint64_t DelayMs() const noexcept
  {
    return m_delayMs;
  }
  [[nodiscard]] std::uint64_t JitterMs() const noexcept
  {
    return m_jitterMs;
  }

  /// Passes straight through: sends are not delayed on this end.
  [[nodiscard]] bool Send(std::span<const std::byte> _message) override;

  /// Takes the oldest message whose release time has come. False when there is none yet. Messages held when the
  /// connection closes are still delivered.
  [[nodiscard]] bool Receive(std::vector<std::byte>& _outMessage) override;

  void Close() noexcept override;
  [[nodiscard]] bool IsOpen() const noexcept override;

private:
  struct Held
  {
    std::uint64_t releaseMs;
    std::vector<std::byte> message;
  };

  [[nodiscard]] std::uint64_t NextRandom() noexcept;

  std::unique_ptr<Transport> m_inner;
  std::function<std::uint64_t()> m_nowMs;
  std::uint64_t m_randomState; // SplitMix64 state
  std::uint64_t m_delayMs = 0;
  std::uint64_t m_jitterMs = 0;
  std::deque<Held> m_held; // oldest first; release times never decrease along it
};

} // namespace Neuron
