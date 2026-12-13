// The eight faction colour ramps and which faction draws in which (Design/Design.md, ADR-018).
#pragma once

#include "ColorRamp.h"
#include "FlightProtocol.h"

#include <array>
#include <cstdint>
#include <span>

namespace Game
{

/// The approved ramps, in Design.md's order. The value is also the rampIndex a sprite is drawn with.
enum class FactionRamp : std::uint8_t
{
  Gray, // as drawn: the hull's own steps, so index 0 is no swap
  Navy,
  Cyan,
  Green,
  Brown,
  Red,
  Purple,
  Pink
};

inline constexpr std::size_t FACTION_RAMP_COUNT = 8;

/// The four hull steps every ship is drawn in, darkest first: the colours the ramp swap looks for.
inline constexpr Neuron::ColorRamp HULL_RAMP{{0x394A50u, 0x819796u, 0xA8B5B2u, 0xC7CFCCu}};

/// Every ramp by FactionRamp, so entry N is what rampIndex N draws. Entry 0, Gray, is the hull itself.
inline constexpr std::array<Neuron::ColorRamp, FACTION_RAMP_COUNT> FACTION_RAMPS{{
  {{0x394A50u, 0x819796u, 0xA8B5B2u, 0xC7CFCCu}}, // Gray
  {{0x172038u, 0x253A5Eu, 0x3C5E8Bu, 0x4F8FBAu}}, // Navy
  {{0x3C5E8Bu, 0x4F8FBAu, 0x73BED3u, 0xA4DDDBu}}, // Cyan
  {{0x19332Du, 0x25562Eu, 0x468232u, 0x75A743u}}, // Green
  {{0x341C27u, 0x4D2B32u, 0x7A4841u, 0xAD7757u}}, // Brown
  {{0x411D31u, 0x752438u, 0xA53030u, 0xCF573Cu}}, // Red
  {{0x1E1D39u, 0x402751u, 0x7A367Bu, 0xA23E8Cu}}, // Purple
  {{0x7A367Bu, 0xA23E8Cu, 0xC65197u, 0xDF84A5u}}  // Pink
}};

/// What SpriteRenderer::SetColorRamps takes as replacements: every ramp but Gray, so that replacement N - 1 is rampIndex N.
[[nodiscard]] std::span<const Neuron::ColorRamp> ReplacementRamps() noexcept;

/// The rampIndex a ship of _faction is drawn with: the player's side Navy, the enemy Red, anything else as drawn.
[[nodiscard]] std::uint8_t RampIndexFor(Faction _faction) noexcept;

} // namespace Game
