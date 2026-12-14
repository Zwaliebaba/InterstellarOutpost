// The universe as the server keeps it between runs: what a checkpoint writes and a start reads back (Design/MVP-Mining.md §2,
// ADR-022).
#pragma once

#include "AsteroidBelt.h"
#include "BeltSimulation.h"
#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "MiningTuning.h"
#include "PlayerId.h"
#include "ShipFlight.h"
#include "StoryProgress.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Game
{

/// The version of the layout EncodeUniverse writes and the only one DecodeUniverse reads. Raised by one whenever the layout
/// changes; an older file is refused, never migrated (Design/MVP-Mining.md §0, 14).
inline constexpr std::uint32_t UNIVERSE_FORMAT_VERSION = 3;

/// The largest universe file DecodeUniverse is asked to read. Far above any universe this slice makes (ADR-022 measures 400 players
/// at about 25 KB), and low enough that a damaged or hostile file cannot make the server allocate much.
inline constexpr std::size_t MAX_UNIVERSE_FILE_BYTES = std::size_t{64} << 20;

/// A ship as it is kept. Its laser's cooldown, the shots it has in flight and its entity id are not: a restored ship has a
/// new id and a gun ready to fire.
struct ShipRecord
{
  ShipFlightState flight; // while destroyed, only the position means anything: where it was lost
  float hull = 0.0f;      // in points, not the snapshot's percentage, so nothing is lost by rounding
  float shield = 0.0f;
  bool destroyed = false;         // waiting to come back
  std::uint32_t respawnTicks = 0; // while destroyed, the ticks left until it comes back
};

/// A Miner as it is kept: its ship as the Frigate's is, and its work (ADR-024). How far it was through cutting its next ore
/// and its stall clock are not kept.
struct MinerRecord
{
  ShipRecord ship;  // while destroyed, its position is where it was lost; it comes back at its dock point
  int cargoOre = 0; // in its hold, 0 to MINER_CAPACITY; 0 while destroyed
  MinerPhase phase = MinerPhase::Docked;
  RockId orderRockId = 0; // the rock its MineOrder names, or 0 for a DockOrder
};

/// A player who has ever said Hello, connected or not.
struct PlayerRecord
{
  PlayerId id;
  Faction faction = PLAYER_FACTION;
  Neuron::WorldVector arrivalWorld; // where the Frigate comes back after it is destroyed
  ShipRecord frigate;
  std::uint32_t stockpileOre = 0; // delivered by their Miners, all told
  std::array<MinerRecord, MINERS_PER_PLAYER> miners;
  StoryRecord story; // the tutorial: Done for a player who never had it or has finished it
};

/// A drone. Drones are kept in the order the server added them, which is how a restored server matches each to its route:
/// the route itself is the server's, and so is the order, which is not kept either (ADR-022).
struct DroneRecord
{
  ShipRecord ship;
};

/// Everything the server keeps of the sector.
struct UniverseRecord
{
  std::uint32_t tick = 0;
  std::vector<PlayerRecord> players; // each id once, and never the nil id
  std::vector<DroneRecord> drones;
  BeltState belt; // its ticks are on the same clock as tick, so the rocks go on from where they were
};

/// The universe as a file: the magic "IOUD", UNIVERSE_FORMAT_VERSION, the payload's length, the payload, and the CRC-32 of
/// everything before it. The payload is sections, each a four-letter tag, a length and its body: TICK, PLYR, DRON and BELT
/// (EncodeBelt's bytes), in that order, in this version. A player's record in PLYR holds their stockpile and their Miners after
/// the Frigate. A later version adds a section of its own and raises the version. Little-endian; floats are their bits, so
/// every value comes back exactly.
[[nodiscard]] std::vector<std::byte> EncodeUniverse(const UniverseRecord& _universe);

/// Reads what EncodeUniverse wrote. The bytes are untrusted: every count and length is checked against what is left before
/// anything is allocated. False, with _outUniverse untouched and _outReason saying why in a sentence fit to show the player,
/// for a wrong magic, a version this build does not read, a checksum that does not match, a file or a section shorter or
/// longer than it says, a value out of range (a float that is not finite, a facing that is none, a negative hull, a Miner's
/// cargo over MINER_CAPACITY or a phase that is none), a Miner cutting or flying to a rock with a DockOrder, a player id that is
/// nil or appears twice, a belt DecodeBelt refuses, or a rock that enters after the universe's tick.
[[nodiscard]] bool DecodeUniverse(std::span<const std::byte> _bytes, UniverseRecord& _outUniverse, std::string& _outReason);

} // namespace Game
