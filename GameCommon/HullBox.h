// The box a laser shot strikes a ship by: the size of its drawn hull, turned with it (ADR-033).
#pragma once

#include "Direction.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"

#include <array>
#include <optional>

namespace Game
{

/// A rectangle round a ship's position, along and across its facing, in tiles: how far the hull reaches behind the position,
/// ahead of it, and to either side. Only shots strike it; flying, stopping and ramming use the square of ShipHalfExtentTiles.
struct HullBox
{
  float backTiles = 0.0f;
  float frontTiles = 0.0f;
  float halfWidthTiles = 0.0f;
};

// Measured from the art at all 64 facings by Tools/MeasureHulls.py: every pixel drawn at least half opaque, from the facing's
// Pivot slice (where the ship's position is drawn), along the art's axis (Gun minus Engine) and across it; the median over the
// facings, in world tiles.
inline constexpr HullBox FRIGATE_HULL_BOX{1.11f, 0.92f, 0.54f};   // back 0.96 to 1.19, front 0.87 to 1.11, sides 0.33 to 0.65
inline constexpr HullBox DESTROYER_HULL_BOX{1.36f, 1.23f, 0.53f}; // back 1.22 to 1.48, front 1.08 to 1.37, sides 0.29 to 0.81
inline constexpr HullBox MINER_HULL_BOX{0.67f, 1.09f, 0.40f};     // back 0.60 to 0.81, front 1.02 to 1.24; left 0.38, right 0.41

/// The hull box of _shipClass.
[[nodiscard]] constexpr HullBox ShipHullBox(ShipClass _shipClass) noexcept
{
  switch (_shipClass)
  {
  case ShipClass::Destroyer:
    return DESTROYER_HULL_BOX;
  case ShipClass::Miner:
    return MINER_HULL_BOX;
  case ShipClass::Frigate:
    break;
  }
  return FRIGATE_HULL_BOX;
}

/// Where a ship stands and which way it faces: all a hull box needs to be placed in the world.
struct HullPose
{
  Neuron::WorldVector positionWorld;
  Neuron::Direction facing = Neuron::Direction::D1;
};

/// Where the segment from _fromWorld to _toWorld first enters _box placed at _pose, as a fraction of the way along it; nothing
/// if it does not. FirstEntry's conventions hold: a segment that only grazes a face or a corner does not enter, and one that
/// starts inside enters at 0.
[[nodiscard]] std::optional<float> FirstHullEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld, const HullPose& _pose,
                                                  const HullBox& _box) noexcept;

/// _box's four corners at _pose, in order round it: back left, front left, front right, back right, as seen facing along it.
[[nodiscard]] std::array<Neuron::WorldVector, 4> HullCornersWorld(const HullPose& _pose, const HullBox& _box) noexcept;

/// The smallest axis-aligned rectangle holding _box at _pose: a cheap test of whether a path can come near it at all.
[[nodiscard]] Neuron::WorldRect HullBoundsWorld(const HullPose& _pose, const HullBox& _box) noexcept;

} // namespace Game
