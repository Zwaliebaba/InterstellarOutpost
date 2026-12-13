#include "pch.h"

#include "ColorRamp.h"

namespace Neuron
{

namespace
{

constexpr std::uint32_t RGB_MASK = 0x00FFFFFFu;

} // namespace

std::optional<std::uint32_t> MatchRampStep(std::uint32_t _colorRgb, const ColorRamp& _source) noexcept
{
  for (std::uint32_t step = 0; step < RAMP_STEPS; ++step)
  {
    if ((_source.stepsRgb[step] & RGB_MASK) == (_colorRgb & RGB_MASK))
    {
      return step;
    }
  }
  return std::nullopt;
}

std::uint32_t SwapRampColor(std::uint32_t _colorRgb, const ColorRamp& _source, const ColorRamp& _replacement) noexcept
{
  const std::optional<std::uint32_t> step = MatchRampStep(_colorRgb, _source);
  return step.has_value() ? (_replacement.stepsRgb[*step] & RGB_MASK) : (_colorRgb & RGB_MASK);
}

} // namespace Neuron
