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
inline constexpr Neuron::ColorRamp HULL_RAMP{{0x555555u, 0x55AAAAu, 0xAAAAAAu, 0xAAFFFFu}};

/// Every ramp by FactionRamp, so entry N is what rampIndex N draws. Entry 0, Gray, is the hull itself.
inline constexpr std::array<Neuron::ColorRamp, FACTION_RAMP_COUNT> FACTION_RAMPS{{
  {{0x555555u, 0x55AAAAu, 0xAAAAAAu, 0xAAFFFFu}}, // Gray
  {{0x000055u, 0x0000AAu, 0x0055AAu, 0x0055FFu}}, // Navy
  {{0x0055AAu, 0x0055FFu, 0x55AAFFu, 0x55FFFFu}}, // Cyan
  {{0x005500u, 0x00AA00u, 0x55AA55u, 0x55FF55u}}, // Green
  {{0x550055u, 0x550000u, 0xAA5500u, 0xFFAA55u}}, // Brown
  {{0x550000u, 0xAA0000u, 0xFF0000u, 0xFF5555u}}, // Red
  {{0x000055u, 0x550055u, 0xAA00AAu, 0xAA55AAu}}, // Purple
  {{0xAA00AAu, 0xAA55AAu, 0xFF55AAu, 0xFFAAFFu}}  // Pink
}};

/// What SpriteRenderer::SetColorRamps takes as replacements: every ramp but Gray, so that replacement N - 1 is rampIndex N.
[[nodiscard]] std::span<const Neuron::ColorRamp> ReplacementRamps() noexcept;

/// The rampIndex a ship of _faction is drawn with: the player's side Navy, the enemy Red, anything else as drawn.
[[nodiscard]] std::uint8_t RampIndexFor(Faction _faction) noexcept;

} // namespace Game
