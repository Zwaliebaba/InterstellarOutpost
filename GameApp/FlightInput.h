// The flight keys (Design/MVP-Flight.md §4): what the pilot holds, turned into what the client asks the server for.
#pragma once

#include "FlightProtocol.h"

namespace Game
{

/// Which flight keys are held: W or Up, S or Down, A or Left, D or Right, and Space.
struct FlightKeys
{
  bool speedUp = false;
  bool slowDown = false;
  bool turnLeft = false;
  bool turnRight = false;
  bool fire = false;
};

/// The command the keys make. Opposite keys cancel: W with S holds the speed, A with D does not turn.
[[nodiscard]] ShipCommand CommandFromKeys(const FlightKeys& _keys) noexcept;

} // namespace Game
