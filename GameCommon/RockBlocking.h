// How rocks block what moves among them (Design/MVP-Mining.md §3; ADR-023): a ship's square against a rock's circle, a rock
// drifting into a ship, and a shot's path through the belt. Shared by the server and the client's prediction.
#pragma once

#include "AsteroidBelt.h"
#include "IsoProjection.h"

#include <cstdint>
#include <optional>
#include <span>

namespace Game
{

/// The rocks something moves among in one tick, and that tick: each rock is a circle of its size's radius round where
/// RockPositionWorld has it then. Empty, the scene of a test or of a sector with no belt.
struct RockScene
{
  std::span<const Rock> rocks;
  std::uint32_t tick = 0;
};

/// True when _squareWorld and the circle of _radiusTiles round _centerWorld overlap by more than float rounding: a square
/// that only touches the circle, as a ship stopped against a rock does, does not overlap it.
[[nodiscard]] bool SquareOverlapsCircle(const Neuron::WorldRect& _squareWorld, Neuron::WorldVector _centerWorld,
                                        float _radiusTiles) noexcept;

/// What a circle is to a ship whose square is _shipWorld, for a move along one axis (_alongX, or along y): a rectangle the
/// ship meets at exactly the point it would meet the circle. Across the move it spans the circle's diameter; along it, the
/// circle's chord at the line of the ship's square nearest the center, which is where the ship's leading face touches first.
[[nodiscard]] Neuron::WorldRect CircleAsRectAlongAxis(const Neuron::WorldRect& _shipWorld, Neuron::WorldVector _centerWorld,
                                                      float _radiusTiles, bool _alongX) noexcept;

/// How far _shipWorld must move along _directionWorld, a unit vector, to clear the circle of _radiusTiles round _centerWorld;
/// 0 when it does not overlap the circle. A rock that drifts into a ship pushes it this far along its drift.
[[nodiscard]] float PushOutTiles(const Neuron::WorldRect& _shipWorld, Neuron::WorldVector _centerWorld, float _radiusTiles,
                                 Neuron::WorldVector _directionWorld) noexcept;

/// Where the segment from _fromWorld to _toWorld first enters any rock of _rocks, as a fraction of the way along it, as
/// FirstEntry does for rectangles: nothing if it enters none, a graze does not count, and one that starts inside enters at 0.
[[nodiscard]] std::optional<float> FirstRockEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld,
                                                  const RockScene& _rocks) noexcept;

} // namespace Game
