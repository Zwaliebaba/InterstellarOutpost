// What the client and the server say to each other: the pilot's commands, and the sector as the server lets a player
// sense it (ADR-006, ADR-010).
#pragma once

#include "AsteroidBelt.h"
#include "Direction.h"
#include "IsoProjection.h"
#include "MiningTuning.h"
#include "PlayerId.h"
#include "ShipFlight.h"
#include "StoryStep.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// The protocol this build speaks, sent in Hello. A server closes a connection whose Hello names another, so a client and a
/// server built from different records never misread each other. Raised by one whenever a record changes.
inline constexpr std::uint32_t FLIGHT_PROTOCOL_VERSION = 5;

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
  Destroyer,
  Miner // a player's, flown by its orders (Design/MVP-Mining.md §4); it has no gun
};

/// Half the side of a ship's collision square, by class: sized to the hull art, so a shot that touches the hull strikes it.
/// The Miner's is the Frigate's (Design.md §1).
[[nodiscard]] constexpr float ShipHalfExtentTiles(ShipClass _shipClass) noexcept
{
  return _shipClass == ShipClass::Destroyer ? DESTROYER_HALF_EXTENT_TILES : SHIP_HALF_EXTENT_TILES;
}

/// The first byte of every message: which record follows.
enum class MessageKind : std::uint8_t
{
  ShipCommand = 1,
  SectorSnapshot = 2,
  Hello = 3,
  Stockpile = 4,
  OrderRequest = 5,
  StoryStatus = 6,
  StoryRequest = 7
};

/// Client to server, the first message on a connection and only then: who the player is (Design/MVP-Mining.md §2). Until it
/// arrives the server gives the connection no ship and sends it nothing.
struct Hello
{
  std::uint32_t protocolVersion = FLIGHT_PROTOCOL_VERSION;
  PlayerId playerId;
};

/// Client to server, once a tick: what the pilot is asking for. The server owns the ship and decides what happens.
struct ShipCommand
{
  std::uint32_t sequence = 0; // counted up by the client, one a tick; the server applies them in this order
  ThrottleInput throttle = ThrottleInput::Hold;
  TurnInput turn = TurnInput::None;
  bool fire = false;          // the trigger is held; the server decides when a shot actually leaves
  std::uint32_t viewTick = 0; // the server tick the client drew the other ships at when it made this command, rounded; 0 before
                              // its first snapshot. A shot it fires is tested against them there, within REWIND_MAX_TICKS (ADR-033)
};

/// What a player can order one of their Miners to do, as the wire carries it (Design/MVP-Mining.md §5): the server's MineOrder
/// and DockOrder.
enum class OrderKind : std::uint8_t
{
  Mine, // cut ore from a rock, haul it home and go back for more
  Dock  // fly home, unload and wait
};

/// One order for one ship.
struct RequestedOrder
{
  OrderKind kind = OrderKind::Dock;
  RockId rockId = 0; // the rock, for Mine; always 0 for Dock
};

/// Client to server, whenever the player gives an order: one ship and what it is to do. The server takes it from the next
/// tick if the ship exists, is a Miner, is the sending player's, and, for Mine, the rock is in the belt; anything else it
/// drops and counts (FlightServer::DroppedOrders). The client does not predict it.
struct OrderRequest
{
  EntityId shipId = 0;
  RequestedOrder order;
};

/// Where a Miner is in its work (Design/MVP-Mining.md §4). Kept by the server as the Miner's state, not worked out from where
/// it is.
enum class MinerPhase : std::uint8_t
{
  Docked, // at its dock point: waiting for an order, or for a rock to enter an empty belt
  ToRock, // flying to the rock its order names
  Mining, // in range of the rock and facing it, cutting ore into the hold
  Hauling // flying to its dock point, to unload what it holds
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
  bool ownedByYou = false; // the receiving player owns it; set for each player, and the owner's id itself is never sent
  bool mining = false;     // a Miner cutting ore: its cutter head sparks
  // Only for a Miner the receiving player owns; 0 and Docked for every other ship.
  std::uint8_t cargoOre = 0; // in its hold, 0 to MINER_CAPACITY
  MinerPhase minerPhase = MinerPhase::Docked;
};
static_assert(MINER_CAPACITY <= 255, "a Miner's hold is sent in a byte");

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
  Expired, // it flew LASER_LIFETIME_TICKS
  Shield,  // it struck a ship, and the ship's shield took all of it
  Hull,    // it struck a ship, and some or all of it reached the hull
  Rock     // it struck a rock, short of its edge by LASER_HIT_STANDOFF_TILES; rocks take no damage (ADR-023)
};

struct ShotEnded
{
  std::uint32_t tick = 0;
  std::uint32_t shotId = 0;
  Neuron::WorldVector positionWorld; // on a station or a ship, LASER_HIT_STANDOFF_TILES short of where it struck
  ShotEndReason reason = ShotEndReason::Expired;
  EntityId targetId = 0; // the ship it struck, for Shield and Hull; 0 otherwise
};

/// What a blow did to one ship: nothing, or which of shield and hull it reached.
enum class HitKind : std::uint8_t
{
  None,   // a collision too slow to do damage, or between ships that cannot damage each other
  Shield, // the shield took all of it
  Hull    // some or all of it reached the hull
};

/// Two ships collided: both stopped, and were pushed apart until they just touch (Design/MVP-Combat.md §3).
struct ShipsCollided
{
  std::uint32_t tick = 0;
  EntityId firstId = 0;
  EntityId secondId = 0;
  Neuron::WorldVector positionWorld; // midway between the two, where they met
  HitKind firstHit = HitKind::None;
  HitKind secondHit = HitKind::None;
};

/// A ship's hull reached zero: it has left the sector, from where it was.
struct ShipDestroyed
{
  std::uint32_t tick = 0;
  EntityId shipId = 0;
  Neuron::WorldVector positionWorld;
  Neuron::WorldVector velocityTilesPerSecond; // what it was doing when it died, for the debris to carry on with
};

/// A ship entered the sector by FTL jump: a player joining or coming back, or a drone returning.
struct ShipArrived
{
  std::uint32_t tick = 0;
  EntityId shipId = 0;
  Neuron::WorldVector positionWorld;
};

/// A rock entered the belt, or the player is being sent the whole belt: everything about it, from which the client works out
/// where it is at any tick (RockPositionWorld).
struct RockEntered
{
  Rock rock;
};

/// A rock was mined down to a smaller size: what it is now, and the ore it had left then.
struct RockChanged
{
  RockId id = 0;
  RockSize size = RockSize::Large;
  int oreLeft = 0;
};

/// A rock left the belt at its downstream end, or was mined out.
struct RockGone
{
  RockId id = 0;
};

/// Server to client, to one player: the ore in their stockpile (Design/MVP-Mining.md §4). Sent once after their Hello and
/// again whenever a delivery raises it, after that tick's snapshot.
struct Stockpile
{
  std::uint32_t ore = 0;
};

/// Server to client, to one player: the goal of the tutorial story they are on (Design/Story.md §4; ADR-035), and whether
/// their Starbase is lit (Story.md §3; ADR-037). Sent once after their Hello and again whenever either changes, after that
/// tick's snapshot. A player without the tutorial is sent Done, lit.
struct StoryStatus
{
  StoryStep step = StoryStep::Done;
  bool starbaseLit = true;

  friend bool operator==(const StoryStatus&, const StoryStatus&) = default;
};

/// Client to server: the player's answer to the Steward's offer to skip the tutorial. The server takes it on Contact only and
/// ignores it on any other step.
struct StoryRequest
{
  StoryChoice choice = StoryChoice::GoOn;
};

/// One of the player's own Miners as the snapshot tells its owner, in the order the server made them, so each keeps its place in
/// the HUD's Miners panel when it is destroyed and comes back as a new ship (Design/MVP-Mining.md §6).
struct MinerSlot
{
  EntityId shipId = 0;            // the ship it flies as, in `ships`; 0 while it is destroyed and waiting to come back
  std::uint16_t respawnTicks = 0; // while destroyed, the ticks from the snapshot's until it is back at its berth; 0 otherwise
};
static_assert(MINER_RESPAWN_TICKS <= 0xFFFF, "a Miner's respawn countdown is sent in two bytes");

/// Server to client, every SNAPSHOT_INTERVAL_TICKS: the player's own ship in full, every ship their side's sensors reach,
/// and what happened within that reach since the last snapshot. The player's own ship is in `ships` too.
struct SectorSnapshot
{
  std::uint32_t tick = 0;                 // the server's tick count when this was taken
  std::uint32_t lastAppliedSequence = 0;  // the newest of this player's commands the server has applied; 0 before the first
  EntityId ownShipId = 0;                 // 0 while the player has no ship: destroyed, and waiting to come back
  ShipFlightState ownShip;                // while ownShipId is 0, only its position means anything: where the ship was lost
  std::uint8_t ownLaserCooldownTicks = 0; // until the own gun can fire again, so the client can predict its shots exactly
  std::vector<SensedShip> ships;
  std::vector<ShotFired> shotsFired;
  std::vector<ShotEnded> shotsEnded;
  std::vector<ShipsCollided> collisions;
  std::vector<ShipDestroyed> destroyed;
  std::vector<ShipArrived> arrived;
  // The belt, sent to every player whatever their sensors reach: a player knows the whole sector's map (Design.md). The
  // first snapshot a connection gets enters every rock in the belt; the rest carry what changed since the one before.
  std::vector<RockEntered> rocksEntered;
  std::vector<RockChanged> rocksChanged;
  std::vector<RockGone> rocksGone;
  // The player's own Miners, at most MINERS_PER_PLAYER, in every snapshot: a destroyed one is not among `ships`.
  std::vector<MinerSlot> minerSlots;
};

/// Where _shot is _ticksInFlight after the tick it was fired in, had nothing stopped it: the same straight line the server
/// steps it along. A negative time is held at the gun.
[[nodiscard]] Neuron::WorldVector ShotPositionWorld(const ShotFired& _shot, float _ticksInFlight) noexcept;

/// Brings _rocks, the belt as the snapshots so far have it, up to date with _snapshot's rock records: each rock entered is
/// added, or replaces the one with its id, then each change is applied and each rock gone removed. Records of a rock not in
/// _rocks are ignored.
void ApplyRockRecords(const SectorSnapshot& _snapshot, std::vector<Rock>& _rocks);

[[nodiscard]] std::vector<std::byte> Encode(const ShipCommand& _command);
[[nodiscard]] std::vector<std::byte> Encode(const Hello& _hello);
[[nodiscard]] std::vector<std::byte> Encode(const SectorSnapshot& _snapshot);
[[nodiscard]] std::vector<std::byte> Encode(const Stockpile& _stockpile);
[[nodiscard]] std::vector<std::byte> Encode(const OrderRequest& _request);
[[nodiscard]] std::vector<std::byte> Encode(const StoryStatus& _status);
[[nodiscard]] std::vector<std::byte> Encode(const StoryRequest& _request);

/// The bytes of one SensedShip as a snapshot carries it: id, faction, class, hull, shield, position, velocity, facing, thrusting,
/// owned by you, mining, cargo, phase.
inline constexpr std::size_t SENSED_SHIP_BYTES = 30;
using EncodedShip = std::array<std::byte, SENSED_SHIP_BYTES>;
[[nodiscard]] EncodedShip EncodeShip(const SensedShip& _ship);

/// The same bytes as Encode(_snapshot) when _ships is EncodeShip of each of its ships, in order; _snapshot.ships is not read.
/// For a server that sends one ship to many players, which encodes it once.
[[nodiscard]] std::vector<std::byte> Encode(const SectorSnapshot& _snapshot, std::span<const EncodedShip> _ships);

/// The kind a message says it is, without checking the rest of it. Nothing for an empty message or an unknown kind.
[[nodiscard]] std::optional<MessageKind> KindOf(std::span<const std::byte> _message) noexcept;

/// False, with the output untouched, for anything but a whole, well-formed message of that kind: the wrong kind, a
/// direction, input, class, reason, hit, rock size or Miner phase out of range, a percentage over 100, a cargo over
/// MINER_CAPACITY, a rock's ore out of range or not matching its size, more Miner slots than MINERS_PER_PLAYER, a slot counting
/// down past MINER_RESPAWN_TICKS or counting down with a ship, a short message or one with bytes left over.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept;
/// Any version and any id decode: what they must be is the server's to check.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, Hello& _outHello) noexcept;
[[nodiscard]] bool Decode(std::span<const std::byte> _message, SectorSnapshot& _outSnapshot);
[[nodiscard]] bool Decode(std::span<const std::byte> _message, Stockpile& _outStockpile) noexcept;
/// Also false for an order kind out of range, and for a Dock that names a rock. Whether the ship and the rock exist is the
/// server's to check.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, OrderRequest& _outRequest) noexcept;
/// Also false for a step or a choice out of range.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, StoryStatus& _outStatus) noexcept;
[[nodiscard]] bool Decode(std::span<const std::byte> _message, StoryRequest& _outRequest) noexcept;

} // namespace Game
