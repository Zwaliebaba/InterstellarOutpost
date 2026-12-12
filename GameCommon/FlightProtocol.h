// What the client and the server say to each other: the pilot's commands, and the world as the server lets a player
// sense it (ADR-006, ADR-010).
#pragma once

#include "Direction.h"
#include "IsoProjection.h"
#include "ShipFlight.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// A ship, or anything else the server simulates. Allocated in order and never reused while the server runs.
using EntityId = std::uint32_t;

/// Which side a ship is on. Ships of one faction are allies: they share what their sensors reach. This slice has two.
using Faction = std::uint8_t;
inline constexpr Faction PLAYER_FACTION = 0;
inline constexpr Faction ENEMY_FACTION = 1;

/// Which hull a ship is: what the client draws it with.
enum class ShipClass : std::uint8_t
{
  Frigate,
  Destroyer
};

/// The first byte of every message: which record follows.
enum class MessageKind : std::uint8_t
{
  ShipCommand = 1,
  WorldSnapshot = 2
};

/// Client to server, once a tick: what the pilot is asking for. The server owns the ship and decides what happens.
struct ShipCommand
{
  std::uint32_t sequence = 0; // counted up by the client, one a tick; the server applies them in this order
  ThrottleInput throttle = ThrottleInput::Hold;
  TurnInput turn = TurnInput::None;
  bool fire = false; // the trigger is held; the server decides when a shot actually leaves
};

/// A ship as another player senses it.
struct SensedShip
{
  EntityId id = 0;
  Faction faction = PLAYER_FACTION;
  ShipClass shipClass = ShipClass::Frigate;
  std::uint8_t hullPercent = 100;   // of the ship's full hull, rounded down, 0 to 100
  std::uint8_t shieldPercent = 100; // of its full shield; 0 for a ship that has none
  Neuron::WorldVector positionWorld;
  Neuron::WorldVector velocityTilesPerSecond;
  Neuron::Direction facing = Neuron::Direction::D1;
  bool thrusting = false;
};

/// A shot left a gun. A shot flies straight at LASER_SPEED_TILES_PER_SECOND, so this is all the client needs to draw it
/// until its ShotEnded: one tick after `tick` it is one tick's flight from `originWorld`, and so on.
struct ShotFired
{
  std::uint32_t tick = 0;
  std::uint32_t shotId = 0;
  EntityId shooterId = 0;
  std::uint32_t shooterSequence = 0; // the command that fired it, so a client can match it to a shot it predicted
  Neuron::WorldVector originWorld;   // where it was in the tick it was fired: LASER_MUZZLE_TILES ahead of the ship
  Neuron::Direction heading = Neuron::Direction::D1;
};

/// Why a shot ended.
enum class ShotEndReason : std::uint8_t
{
  Station, // it struck a station, short of the face by LASER_HIT_STANDOFF_TILES
  Expired  // it flew LASER_LIFETIME_TICKS
};

struct ShotEnded
{
  std::uint32_t tick = 0;
  std::uint32_t shotId = 0;
  Neuron::WorldVector positionWorld;
  ShotEndReason reason = ShotEndReason::Expired;
};

/// Server to client, every SNAPSHOT_INTERVAL_TICKS: the player's own ship in full, every ship their side's sensors reach,
/// and what happened within that reach since the last snapshot. The player's own ship is in `ships` too.
struct WorldSnapshot
{
  std::uint32_t tick = 0;                // the server's tick count when this was taken
  std::uint32_t lastAppliedSequence = 0; // the newest of this player's commands the server has applied; 0 before the first
  EntityId ownShipId = 0;
  ShipFlightState ownShip;
  std::vector<SensedShip> ships;
  std::vector<ShotFired> shotsFired;
  std::vector<ShotEnded> shotsEnded;
};

/// Where _shot is _ticksInFlight after the tick it was fired in, had nothing stopped it: the same straight line the server
/// steps it along. A negative time is held at the gun.
[[nodiscard]] Neuron::WorldVector ShotPositionWorld(const ShotFired& _shot, float _ticksInFlight) noexcept;

[[nodiscard]] std::vector<std::byte> Encode(const ShipCommand& _command);
[[nodiscard]] std::vector<std::byte> Encode(const WorldSnapshot& _snapshot);

/// The kind a message says it is, without checking the rest of it. Nothing for an empty message or an unknown kind.
[[nodiscard]] std::optional<MessageKind> KindOf(std::span<const std::byte> _message) noexcept;

/// False, with the output untouched, for anything but a whole, well-formed message of that kind: the wrong kind, a
/// direction, input, class or reason out of range, a percentage over 100, a short message or one with bytes left over.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept;
[[nodiscard]] bool Decode(std::span<const std::byte> _message, WorldSnapshot& _outSnapshot);

} // namespace Game
