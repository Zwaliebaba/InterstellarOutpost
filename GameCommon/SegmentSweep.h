// Where a straight path first enters a set of rectangles: what a laser shot is swept with, on the server and, for its own
// predicted shots, on the client (ADR-007, ADR-013).
#pragma once

#include "IsoProjection.h"

#include <optional>
#include <span>

namespace Game
{

/// Where the segment from _fromWorld to _toWorld first enters any of _obstaclesWorld, as a fraction of the way along it.
/// Nothing if it enters none. A segment that only grazes a face or a corner does not count as entering. A segment that
/// starts inside an obstacle enters it at 0; the ship never stands inside one, so a shot never does.
[[nodiscard]] std::optional<float> FirstEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld,
                                              std::span<const Neuron::WorldRect> _obstaclesWorld) noexcept;

} // namespace Game
