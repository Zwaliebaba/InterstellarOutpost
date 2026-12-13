// The minimap's geometry (Design/HUD.md §4): the sector round the ship, projected as the view is and shrunk by a whole
// number, so the view's rectangle is a rectangle on it too.
#pragma once

#include "AsteroidBelt.h"
#include "IsoProjection.h"

#include <cstdint>
#include <span>
#include <vector>

namespace Game
{

/// The map, in cells; a cell is one art pixel of the HUD.
inline constexpr int MINIMAP_WIDTH_CELLS = 96;
inline constexpr int MINIMAP_HEIGHT_CELLS = 48;

/// Projected pixels to a cell, each way. 96 x 48 cells then cover 1536 x 768 projected pixels: the station field's
/// projected size, which is the area the furthest zoom shows round the ship (ADR-009).
inline constexpr int MINIMAP_PIXELS_PER_CELL = 16;

/// What a cell of the map shows under the ships.
enum class MinimapGround : std::uint8_t
{
  Space,
  SafeZone,
  SafeZoneEdge, // a safe-zone cell beside one outside the zone
  Station
};

/// A safe zone as the client draws it: a footprint grown by a distance, so its corners are rounded. Who is safe is the
/// server's to decide (GameCommon, SafeZones); this only says where to draw it.
struct ZoneOutline
{
  Neuron::WorldRect footprintWorld;
  float growTiles = 0.0f;
};

/// True when _pointWorld is within _zone's distance of its footprint, edge included.
[[nodiscard]] bool IsInside(const ZoneOutline& _zone, Neuron::WorldVector _pointWorld) noexcept;

/// The map's top-left corner in projected pixels, with _centerWorld in the middle cell. The centre is first snapped to the
/// cell grid, so the ground moves a whole cell at a time instead of flickering as the ship moves.
[[nodiscard]] Neuron::PixelPoint MinimapOriginPixels(Neuron::WorldVector _centerWorld) noexcept;

/// The cell a projected point lies in, which may be off the map.
[[nodiscard]] Neuron::PixelPoint MinimapCell(Neuron::PixelVector _projected, Neuron::PixelPoint _originPixels) noexcept;

/// A rectangle of projected pixels in cells: every cell it touches, which may reach past the map.
[[nodiscard]] Neuron::PixelRect MinimapRect(const Neuron::PixelRect& _projectedRect, Neuron::PixelPoint _originPixels) noexcept;

/// What lies under each cell, row by row from the top, judged at the cell's centre: a station over a zone's edge over its
/// inside over space.
[[nodiscard]] std::vector<MinimapGround> ComputeMinimapGround(Neuron::PixelPoint _originPixels,
                                                              std::span<const Neuron::WorldRect> _stationsWorld,
                                                              std::span<const ZoneOutline> _zones);

/// Cells of one ground side by side in a row: what the HUD draws as one rectangle.
struct MinimapRun
{
  int rowCells = 0;
  int firstColumnCells = 0;
  int lengthCells = 0;
  MinimapGround ground = MinimapGround::Space;
};

/// _ground, as ComputeMinimapGround lays it out, in runs.
[[nodiscard]] std::vector<MinimapRun> MinimapRuns(std::span<const MinimapGround> _ground);

/// The side of a rock's square dot on the map, in cells: its sprite's size at MINIMAP_PIXELS_PER_CELL, rounded down. Asteroid-Large
/// is 57 x 54 pixels, Medium 39 x 33 and Small 18 x 17, so 3, 2 and 1.
[[nodiscard]] int RockDotCells(RockSize _size) noexcept;

/// The part of _cells, a rectangle of cells, that is on the map; zero-sized when none of it is.
[[nodiscard]] Neuron::PixelRect ClipToMinimap(const Neuron::PixelRect& _cells) noexcept;

} // namespace Game
