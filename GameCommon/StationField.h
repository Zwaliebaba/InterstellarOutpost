// The hand-placed stations of the MVP field (Design/MVP-Flight.md §5): where they stand and what they block.
#pragma once

#include "Direction.h"
#include "IsoProjection.h"
#include "StationState.h"

#include <array>
#include <string_view>

namespace Game
{

/// A station of the claim's ruins (Design/Story.md §3): intact, with its power off for thirty-one years.
inline constexpr StationState RUIN_DARK{StationStage::Intact, false};
/// One of the claim's two wrecks: its own building's Destroyed state, cold long ago.
inline constexpr StationState RUIN_WRECK{StationStage::Destroyed, false};

/// A station: which sprite, which tile its footprint's top corner sits on, the footprint size its art must have, and the state
/// it is in when the game starts. The Starbase starts dark like the ruins, until its player lights it (Story.md §3).
struct StationPlacement
{
  std::string_view spritePath; // under the baked sprites folder, without the extension
  int columnTiles = 0;         // the footprint's top corner: its least x and y
  int rowTiles = 0;
  int sizeXTiles = 0; // a in Footprint_<a>x<b>
  int sizeYTiles = 0; // b
  StationState startState = RUIN_DARK;
};

/// The Starbase's sprite, which also names it: the MVP's safe zone is built round the placement that uses it.
inline constexpr std::string_view STARBASE_SPRITE_PATH = "Orbitals/Orbital-Starbase";

/// Chosen to exercise every footprint size, with nothing overlapping and the field centre clear for the ship.
inline constexpr std::array<StationPlacement, 14> STATION_PLACEMENTS = {{
  {"Structures/Structure-PowerStation", 27, 19, 5, 5},
  {"Orbitals/Orbital-PlasmaAccelerator", 20, 27, 2, 2},
  {"Structures/Structure-Fusionreactor", 26, 28, 2, 2},
  {"Structures/Structure-PowerPlant", 18, 18, 2, 2},
  {"Orbitals/Orbital-Solarfield", 30, 30, 1, 1},
  {"Orbitals/Orbital-Biosphere", 14, 30, 2, 2},
  {"Orbitals/Orbital-City", 32, 12, 2, 2},
  {"Orbitals/Orbital-Depot", 22, 34, 2, 2, RUIN_WRECK},
  {"Orbitals/Orbital-Defenseplatform1", 35, 26, 1, 1},
  {"Orbitals/Orbital-Spacestation", 12, 22, 2, 2, RUIN_WRECK},
  {"Orbitals/Orbital-Satellite", 28, 36, 1, 1},
  {"Orbitals/Orbital-Tradeport", 20, 12, 1, 1},
  {STARBASE_SPRITE_PATH, 37, 22, 6, 6},
  {"Orbitals/Orbital-MiningRig", 22, 39, 2, 2},
}};

/// Where a ship enters the field, and which way it faces: beside the Starbase's deck, inside its safe zone, four tiles from the
/// deck's east face and clear of every other footprint by more.
inline constexpr Neuron::WorldVector SHIP_START_WORLD{47.0f, 25.0f};
inline constexpr Neuron::Direction SHIP_START_FACING = Neuron::Direction::D1;

/// Where a new commander's Frigate jumps in, the first time only (Design/Story.md §3): eleven tiles east of the Starbase's deck,
/// just inside its safe zone, so the dark Starbase is on screen with room to fly to it. It faces the Starbase.
inline constexpr Neuron::WorldVector STORY_ARRIVAL_WORLD{54.0f, 25.0f};

/// The world rectangle a placement covers: [column, column + a) x [row, row + b).
[[nodiscard]] Neuron::WorldRect FootprintWorld(const StationPlacement& _placement) noexcept;

/// The square the stations are placed in. Nothing holds a ship inside it: space has no edge.
[[nodiscard]] Neuron::WorldRect FieldWorld() noexcept;

} // namespace Game
