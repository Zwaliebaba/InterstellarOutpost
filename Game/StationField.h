// The hand-placed stations of the MVP field (Design/MVP-Flight.md §5) and how a footprint slice anchors a sprite.
#pragma once

#include "IsoProjection.h"
#include "SpriteSheet.h"

#include <array>
#include <optional>
#include <string_view>

namespace Game
{

/// A station: which sprite, which tile its footprint's top corner sits on, and the footprint size its art must have.
struct StationPlacement
{
  std::string_view spritePath; // under the baked sprites folder, without the extension
  int columnTiles = 0;         // the footprint's top corner: its least x and y
  int rowTiles = 0;
  int sizeXTiles = 0; // a in Footprint_<a>x<b>
  int sizeYTiles = 0; // b
};

/// Chosen to exercise every footprint size, with nothing overlapping and the field centre clear for the ship.
inline constexpr std::array<StationPlacement, 12> STATION_PLACEMENTS = {{
  {"Structures/Structure-PowerStation", 27, 19, 5, 5},
  {"Orbitals/Orbital-PlasmaAccelerator", 20, 27, 2, 2},
  {"Structures/Structure-Fusionreactor", 26, 28, 2, 2},
  {"Structures/Structure-PowerPlant", 18, 18, 2, 2},
  {"Orbitals/Orbital-Solarfield", 30, 30, 1, 1},
  {"Orbitals/Orbital-Biosphere", 14, 30, 1, 1},
  {"Orbitals/Orbital-City", 32, 12, 1, 1},
  {"Orbitals/Orbital-Depot", 22, 34, 1, 1},
  {"Orbitals/Orbital-Defenseplatform1", 35, 26, 1, 1},
  {"Orbitals/Orbital-Spacestation", 12, 22, 1, 1},
  {"Orbitals/Orbital-Satellite", 28, 36, 1, 1},
  {"Orbitals/Orbital-Tradeport", 20, 12, 1, 1},
}};

inline constexpr Engine::WorldVector SHIP_START_WORLD{24.0f, 24.0f};

/// The world rectangle a placement covers: [column, column + a) x [row, row + b).
[[nodiscard]] Engine::WorldRect FootprintWorld(const StationPlacement& _placement) noexcept;

/// The field the ship is held inside.
[[nodiscard]] Engine::WorldRect FieldWorld() noexcept;

/// A footprint slice read: its size in tiles and the canvas pixel of its top corner.
struct FootprintSlice
{
  int sizeXTiles = 0;
  int sizeYTiles = 0;
  Engine::PixelPoint topCornerPixels;
};

/// Reads `Footprint_<a>x<b>` from a sheet. Its rectangle is 16(a + b) x 8(a + b) px with the top corner 16b px in from
/// its left edge. Nothing if the sheet has no footprint, or the slice's name and size disagree.
[[nodiscard]] std::optional<FootprintSlice> ReadFootprint(const Engine::SpriteSheet& _sheet);

} // namespace Game
