// The drones' patrol loops in the MVP field (Design/MVP-Combat.md §4): one in each corner, clear of every station.
#pragma once

#include "IsoProjection.h"

#include <array>

namespace Game
{

/// Each loop is flown round and round from its first point. They keep three tiles or more off every station footprint and
/// more than DRONE_AGGRO_TILES from SHIP_START_WORLD, so a player who has just entered is not attacked at once.
inline constexpr std::array<std::array<Neuron::WorldVector, 4>, 4> DRONE_ROUTES = {{
  {{{6.0f, 6.0f}, {16.0f, 6.0f}, {16.0f, 15.0f}, {6.0f, 15.0f}}},
  {{{36.0f, 6.0f}, {44.0f, 6.0f}, {44.0f, 18.0f}, {36.0f, 18.0f}}},
  {{{36.0f, 32.0f}, {44.0f, 32.0f}, {44.0f, 42.0f}, {36.0f, 42.0f}}},
  {{{6.0f, 34.0f}, {16.0f, 34.0f}, {16.0f, 42.0f}, {6.0f, 42.0f}}},
}};

} // namespace Game
