// The asteroid belt's rocks and where they are (Design/MVP-Mining.md §3; ADR-023): shared by the server, which simulates the
// belt, and the client, which draws it and flies the own ship among it, so the two agree exactly.
#pragma once

#include "IsoProjection.h"
#include "MiningTuning.h"

#include <cstdint>

namespace Game
{

/// A rock, allocated in order by the belt and never reused while the server runs.
using RockId = std::uint32_t;

/// How big a rock is drawn and blocks: it shrinks through these as it is mined, and is gone below Small.
enum class RockSize : std::uint8_t
{
  Large,
  Medium,
  Small
};

/// A rock in the belt. Where it is at any tick follows from where and when it entered: it drifts with the belt and nothing
/// else moves it, so nothing but its entry is ever sent.
struct Rock
{
  RockId id = 0;
  RockSize size = RockSize::Large;
  int oreLeft = 0;                // 1 to ROCK_ORE_LARGE; the size follows from it
  std::uint32_t entryTick = 0;    // the server tick it entered the belt on
  Neuron::WorldVector entryWorld; // where its center was on that tick
};

/// A belt: a straight band of BELT_WIDTH_TILES centered on the line from its upstream point along its drift, lengthTiles long.
/// Rocks enter at the upstream end and leave when their center passes the downstream end.
struct BeltShape
{
  Neuron::WorldVector upstreamWorld;  // the middle of the upstream end
  Neuron::WorldVector driftDirection; // unit length: the way every rock moves
  float lengthTiles = BELT_LENGTH_TILES;
  float widthTiles = BELT_WIDTH_TILES;
};

/// The MVP sector's belt: beyond the station field's north-east edge (y below 0), outside the Starbase's safe zone, its
/// middle 25 tiles north of the Starbase's deck and its near edge 3 tiles beyond drone route B, drifting toward +x (down-right on screen).
/// Every point of it has a straight line to SHIP_START_WORLD that keeps clear of every station (ADR-023).
inline constexpr BeltShape MVP_BELT{{34.0f, -3.0f}, {1.0f, 0.0f}, BELT_LENGTH_TILES, BELT_WIDTH_TILES};

/// How far every rock moves in one tick: BELT_DRIFT_TILES_PER_SECOND along the MVP belt's drift.
[[nodiscard]] Neuron::WorldVector BeltDriftPerTickWorld() noexcept;

/// Where _rock's center is at _tick, which may fall between two ticks: its entry plus the drift for the ticks since. The one
/// expression for a rock's position, on the server and the client alike.
[[nodiscard]] Neuron::WorldVector RockPositionWorld(const Rock& _rock, double _tick) noexcept;

/// The point _alongTiles from _belt's upstream end along its drift and _acrossTiles to the side of its middle line.
[[nodiscard]] Neuron::WorldVector BeltPointWorld(const BeltShape& _belt, float _alongTiles, float _acrossTiles) noexcept;

/// How far along _belt's drift _pointWorld lies, from its upstream end.
[[nodiscard]] float AlongBeltTiles(const BeltShape& _belt, Neuron::WorldVector _pointWorld) noexcept;

/// True once _rock's center has passed the MVP belt's downstream end at _tick: it has left the belt, mined or not.
[[nodiscard]] bool HasLeftBelt(const Rock& _rock, std::uint32_t _tick) noexcept;

/// The size of a rock with _oreLeft: Large, then Medium below ROCK_MEDIUM_BELOW_ORE, then Small below ROCK_SMALL_BELOW_ORE.
[[nodiscard]] RockSize RockSizeForOre(int _oreLeft) noexcept;

/// The ore a rock enters with at _size: as full as a rock of that size can be.
[[nodiscard]] int RockFullOre(RockSize _size) noexcept;

/// The radius of a rock's collision circle at _size, measured from its art.
[[nodiscard]] float RockRadiusTiles(RockSize _size) noexcept;

} // namespace Game
