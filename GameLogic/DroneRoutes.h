// The drones' patrol loops in the MVP field (Design/MVP-Combat.md §4): one in each corner, clear of every station.
#pragma once

#include "IsoProjection.h"

#include <array>

namespace Game
{

/// Each loop is flown round and round from its first point. They keep three tiles or more off every station footprint and
/// more than DRONE_AGGRO_TILES from SHIP_START_WORLD, so a player who has just entered is not attacked at once. The two
/// beside the Starbase run outside its safe zone, a tile or more beyond SAFE_ZONE_TILES, so that no drone patrols where it
/// could not fire.
inline constexpr std::array<std::array<Neuron::WorldVector, 4>, 4> DRONE_ROUTES = {{
  {{{6.0f, 6.0f}, {16.0f, 6.0f}, {16.0f, 15.0f}, {6.0f, 15.0f}}},
  {{{35.0f, 3.0f}, {45.0f, 3.0f}, {45.0f, 8.0f}, {35.0f, 8.0f}}},
  {{{35.0f, 42.0f}, {45.0f, 42.0f}, {45.0f, 47.0f}, {35.0f, 47.0f}}},
  {{{6.0f, 35.0f}, {16.0f, 35.0f}, {16.0f, 43.0f}, {6.0f, 43.0f}}},
}};

} // namespace Game
