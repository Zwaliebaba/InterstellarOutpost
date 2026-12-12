// How the laser's 8-direction art draws shots on the ship's 16 headings (Design.md, MVP weapon).
#pragma once

#include "Direction.h"

namespace Game
{

/// Effect-Laser keeps the 8-direction numbering: its Fly_D<n> is the heading Direction D(2n - 1).
inline constexpr int LASER_FLY_DIRECTIONS = 8;

/// The number n of the Fly_D<n> tag that draws a shot on _heading: the compass point the heading itself is, or, for an
/// in-between heading, whichever neighbour is nearer in angle once both are projected to the screen. The projection
/// squashes the world vertically, so the two neighbours are never equally near.
[[nodiscard]] int LaserFlyNumber(Neuron::Direction _heading) noexcept;

} // namespace Game
