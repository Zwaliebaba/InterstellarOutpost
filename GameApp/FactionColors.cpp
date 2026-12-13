#include "pch.h"

#include "FactionColors.h"

namespace Game
{

std::span<const Neuron::ColorRamp> ReplacementRamps() noexcept
{
  return std::span<const Neuron::ColorRamp>(FACTION_RAMPS).subspan(1);
}

std::uint8_t RampIndexFor(Faction _faction) noexcept
{
  switch (_faction)
  {
  case PLAYER_FACTION:
    return static_cast<std::uint8_t>(FactionRamp::Navy);
  case ENEMY_FACTION:
    return static_cast<std::uint8_t>(FactionRamp::Red);
  default:
    return static_cast<std::uint8_t>(FactionRamp::Gray);
  }
}

} // namespace Game
