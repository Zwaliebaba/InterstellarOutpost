// The direction keys, read in screen terms (Design/MVP-Flight.md §4).
#pragma once

#include "Direction.h"

#include <optional>

namespace Game
{

/// Which of the four screen directions are held: W or Up, D or Right, S or Down, A or Left.
struct FlightKeys
{
  bool up = false;
  bool right = false;
  bool down = false;
  bool left = false;
};

/// The direction the keys ask for. Adjacent keys give a diagonal, opposite keys cancel, and nothing held is no thrust.
[[nodiscard]] std::optional<Neuron::Direction> DirectionFromKeys(const FlightKeys& _keys) noexcept;

} // namespace Game
