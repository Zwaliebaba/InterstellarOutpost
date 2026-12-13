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
inline constexpr Neuron::ColorRamp HULL_RAMP{{0x454545u, 0x929292u, 0xB6B6B6u, 0xCACACAu}};

/// Every ramp by FactionRamp, so entry N is what rampIndex N draws. Entry 0, Gray, is the hull itself.
inline constexpr std::array<Neuron::ColorRamp, FACTION_RAMP_COUNT> FACTION_RAMPS{{
  {{0x454545u, 0x929292u, 0xB6B6B6u, 0xCACACAu}}, // Gray
  {{0x002041u, 0x003971u, 0x005571u, 0x007DFFu}}, // Navy
  {{0x005571u, 0x007DFFu, 0x00BEFFu, 0x7DDFFFu}}, // Cyan
  {{0x204128u, 0x00711Cu, 0x00AA00u, 0x55FF55u}}, // Green
  {{0x412028u, 0x412D35u, 0x714539u, 0xAA5500u}}, // Brown
  {{0x412031u, 0x71001Cu, 0xAA0000u, 0xFF0000u}}, // Red
  {{0x202041u, 0x412041u, 0x713971u, 0xAA00AAu}}, // Purple
  {{0x713971u, 0xAA00AAu, 0xFF00BEu, 0xFF7DBEu}}  // Pink
}};

/// What SpriteRenderer::SetColorRamps takes as replacements: every ramp but Gray, so that replacement N - 1 is rampIndex N.
[[nodiscard]] std::span<const Neuron::ColorRamp> ReplacementRamps() noexcept;

/// The rampIndex a ship of _faction is drawn with: the player's side Navy, the enemy Red, anything else as drawn.
[[nodiscard]] std::uint8_t RampIndexFor(Faction _faction) noexcept;

} // namespace Game
