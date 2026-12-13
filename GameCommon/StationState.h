// A station's state: whether its power is on, and how whole it is (Design/StationStates.md). The server will hold it and
// the client draws it; today only the client has it, and it starts every station working.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Game
{

/// How whole a station is (StationStates.md §2): intact, damaged in five stages, or destroyed.
enum class StationStage : std::uint8_t
{
  Intact,
  Damaged1,
  Damaged2,
  Damaged3,
  Damaged4,
  Damaged5,
  Destroyed
};

/// What a station shows: its stage, and whether its power is on. A destroyed station shows no power, whatever this says.
struct StationState
{
  StationStage stage = StationStage::Intact;
  bool powered = true;

  friend bool operator==(const StationState&, const StationState&) = default;
};

/// The points on a station's sprite where its damage burns: slices Breach_1 to Breach_5, in the order damage spreads.
inline constexpr std::size_t STATION_BREACH_COUNT = 5;
/// How long a fresh wreck smoulders before it is cold (StationStates.md §0, 7).
inline constexpr std::uint64_t WRECK_SMOULDER_MS = 60'000;

/// The stage at _integrityPercent, in fifths: 100 intact, 80 to 99 Damaged1, down to 1 to 19 Damaged5, and 0 destroyed.
/// Values outside 0 to 100 are clamped.
[[nodiscard]] StationStage StationStageFor(int _integrityPercent) noexcept;

/// The tag of a building's sprite that shows _state: "On", "Dark", "Damaged1" to "Damaged5", or "Destroyed".
[[nodiscard]] std::string_view StationStateTag(StationState _state) noexcept;

/// The tag played once when a dark station's power comes on; a building without it changes at once.
inline constexpr std::string_view POWER_UP_TAG = "PowerUp";

/// What burns at a breach: nothing, sparks and a thin smoke trail, or fire and a thick column (Effect-StationDamage).
enum class BreachOverlay : std::uint8_t
{
  None,
  Light,
  Heavy
};

/// What burns at each breach in _stage (StationStates.md §1). A destroyed station's breaches smoulder for
/// WRECK_SMOULDER_MS, as Light, and then nothing does: _smouldering says which.
[[nodiscard]] std::array<BreachOverlay, STATION_BREACH_COUNT> BreachOverlays(StationStage _stage, bool _smouldering) noexcept;

/// The breach, 0 to 4, where the damage that brought a station into _stage strikes: an explosion plays there.
[[nodiscard]] std::size_t NewestBreach(StationStage _stage) noexcept;

} // namespace Game
