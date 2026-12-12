#include "pch.h"

#include "FlightInput.h"

namespace Game
{

ShipCommand CommandFromKeys(const FlightKeys& _keys) noexcept
{
  ShipCommand command;
  if (_keys.speedUp != _keys.slowDown)
  {
    command.throttle = _keys.speedUp ? ThrottleInput::Raise : ThrottleInput::Lower;
  }
  if (_keys.turnLeft != _keys.turnRight)
  {
    command.turn = _keys.turnLeft ? TurnInput::Left : TurnInput::Right;
  }
  command.fire = _keys.fire;
  return command;
}

} // namespace Game
