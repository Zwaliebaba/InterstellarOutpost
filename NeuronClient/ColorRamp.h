// The engine's colour ramp swap (ADR-018): which step of a source ramp a texel is, and the same step of another ramp.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace Neuron
{

/// The number of colours in a ramp, darkest first.
inline constexpr std::uint32_t RAMP_STEPS = 4;

/// The most replacement ramps a renderer holds: rampIndex 1 to this, with 0 meaning as drawn.
inline constexpr std::uint32_t MAX_REPLACEMENT_RAMPS = 8;

/// Four colours, darkest first, each packed as 0x00RRGGBB. The top byte is ignored by every function here.
struct ColorRamp
{
  std::array<std::uint32_t, RAMP_STEPS> stepsRgb{};
};

/// The step of _source that _colorRgb is, or nothing. The match is within half an 8-bit step in each channel: a texel is
/// stored as 8-bit unorm, so two distinct colours are at least a whole step apart and only an identical one matches. The
/// pixel shader (SpritesPS.hlsl) recovers the 8-bit value with round-to-nearest and compares it the same way.
[[nodiscard]] std::optional<std::uint32_t> MatchRampStep(std::uint32_t _colorRgb, const ColorRamp& _source) noexcept;

/// _colorRgb with its step of _source replaced by the same step of _replacement; unchanged if it is on no step.
[[nodiscard]] std::uint32_t SwapRampColor(std::uint32_t _colorRgb, const ColorRamp& _source, const ColorRamp& _replacement) noexcept;

} // namespace Neuron
