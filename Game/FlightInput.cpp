#include "pch.h"

#include "FlightInput.h"

namespace Game
{

std::optional<Engine::Direction> DirectionFromKeys(const FlightKeys& _keys) noexcept
{
  const int screenX = (_keys.right ? 1 : 0) - (_keys.left ? 1 : 0);
  const int screenY = (_keys.down ? 1 : 0) - (_keys.up ? 1 : 0);
  return Engine::DirectionFromScreen(screenX, screenY);
}

} // namespace Game
