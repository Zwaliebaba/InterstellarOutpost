// What the combat effects show and where (Design/MVP-Combat.md §1 and §3): damage stages, destruction's debris drift.
#pragma once

#include "FlightProtocol.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace Game
{

/// How damaged a hull looks: Effect-Damage's Light_Loop at or below DAMAGE_LIGHT_PERCENT, Heavy_Loop at or below
/// DAMAGE_HEAVY_PERCENT.
enum class DamageStage : std::uint8_t
{
  None,
  Light,
  Heavy
};

[[nodiscard]] DamageStage DamageStageFor(std::uint8_t _hullPercent) noexcept;

/// Every ship class, in ShipClass order.
inline constexpr std::array<ShipClass, 3> SHIP_CLASSES = {ShipClass::Frigate, ShipClass::Destroyer, ShipClass::Miner};

/// The size of shield, explosion and arrival a ship of _shipClass gets: the sheets' Small, Medium or Large, matched to the
/// hull art. The Frigate and the Miner are small and the Destroyer medium (ADR-015, ADR-024).
[[nodiscard]] std::string_view EffectSizeName(ShipClass _shipClass) noexcept;

/// Effect-Debris has three drifts; each destroyed ship gets one, the same on every client.
inline constexpr std::array<std::string_view, 3> DEBRIS_TAGS = {"Drift_A", "Drift_B", "Drift_C"};

[[nodiscard]] std::string_view DebrisTagFor(EntityId _shipId) noexcept;

/// Where something that left _originWorld at _velocityTilesPerSecond is _elapsedMs later: the wreck of a ship carries on
/// as the ship was flying.
[[nodiscard]] Neuron::WorldVector DriftPositionWorld(Neuron::WorldVector _originWorld, Neuron::WorldVector _velocityTilesPerSecond,
                                                     std::uint64_t _elapsedMs) noexcept;

} // namespace Game
