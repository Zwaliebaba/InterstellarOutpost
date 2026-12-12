// Turns wall time into simulation ticks, at one seam (AGENTS.md R16, ADR-006).
#pragma once

namespace Neuron
{

/// The one place where wall time becomes ticks. Each frame adds its duration and runs the ticks that fall due; whatever is
/// left over is how far the world is towards the next tick, which the renderer interpolates by. A frame longer than the
/// cap, such as one that ends a debugger break, is not caught up tick by tick.
class TickClock
{
public:
  TickClock(double _tickSeconds, double _maxFrameSeconds) noexcept
    : m_tickSeconds(_tickSeconds),
      m_maxFrameSeconds(_maxFrameSeconds)
  {
  }

  /// Adds one frame's wall time and returns how many ticks are now due.
  [[nodiscard]] int Advance(double _frameSeconds) noexcept;

  /// How far, from 0 up to 1, the clock is from the last tick that fell due towards the next.
  [[nodiscard]] float TickFraction() const noexcept
  {
    return static_cast<float>(m_accumulatorSeconds / m_tickSeconds);
  }

private:
  double m_tickSeconds;
  double m_maxFrameSeconds;
  double m_accumulatorSeconds = 0.0;
};

} // namespace Neuron
