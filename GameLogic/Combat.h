// Who can hurt whom (Design/MVP-Combat.md §3): the zone rule, in one place.
#pragma once

#include "FlightProtocol.h"
#include "PlayerId.h"

#include <cstdint>

namespace Game
{

/// A zone of the sector: in PvE only the other side can be hurt, in PvP anyone but your own ships (Design.md).
enum class ZoneKind : std::uint8_t
{
  PvE,
  PvP
};

/// What the zone rule needs to know of a ship.
struct Combatant
{
  Faction faction = PLAYER_FACTION;
  PlayerId playerId = NO_PLAYER; // the player who controls the ship; NO_PLAYER for one nobody controls, such as a drone
  bool inSafeZone = false;       // its centre is inside a safe zone now (SafeZones.h)
  bool newcomer = false;         // its player is still protected from other players (StoryProgress::IsNewcomer)
};

/// True when _attacker's shots and rams can damage _target in a zone of _zone. Nobody inside a safe zone damages or is damaged:
/// it is false when either is in one, and otherwise:
/// - in PvE, when they are on different sides;
/// - in PvP, unless one player controls both. Two ships nobody controls fall back to the PvE rule, so drones of one side
///   do not fight each other.
/// Before either, two ships of different players never damage each other while either player is a newcomer (Design.md,
/// Newcomer protection); a drone, which no player controls, still can.
/// A ship never damages itself: its own shots are skipped by id before this is asked, and a ship cannot ram itself.
[[nodiscard]] bool CanDamage(const Combatant& _attacker, const Combatant& _target, ZoneKind _zone) noexcept;

} // namespace Game
