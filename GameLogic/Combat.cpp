#include "pch.h"

#include "Combat.h"

namespace Game
{

bool CanDamage(const Combatant& _attacker, const Combatant& _target, ZoneKind _zone) noexcept
{
  if (_attacker.inSafeZone || _target.inSafeZone)
  {
    return false;
  }
  if ((_attacker.newcomer || _target.newcomer) && _attacker.playerId != NO_PLAYER && _target.playerId != NO_PLAYER &&
      _attacker.playerId != _target.playerId)
  {
    return false;
  }
  if (_zone == ZoneKind::PvP && (_attacker.playerId != NO_PLAYER || _target.playerId != NO_PLAYER))
  {
    return _attacker.playerId != _target.playerId;
  }
  return _attacker.faction != _target.faction;
}

} // namespace Game
