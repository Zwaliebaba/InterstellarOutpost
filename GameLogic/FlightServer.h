// The authoritative simulation of the sector: the server that owns every ship (ADR-006, ADR-010, ADR-011, ADR-012).
#pragma once

#include "BeltSimulation.h"
#include "Combat.h"
#include "CombatTuning.h"
#include "ConnectionTable.h"
#include "Durability.h"
#include "FlightProtocol.h"
#include "HullBox.h"
#include "IsoProjection.h"
#include "LaserShots.h"
#include "Mining.h"
#include "MiningTuning.h"
#include "OrderPilot.h"
#include "PlayerId.h"
#include "PoseHistory.h"
#include "SafeZones.h"
#include "SensorRange.h"
#include "ShipFlight.h"
#include "StationField.h"
#include "StoryProgress.h"
#include "Transport.h"
#include "UniverseRecord.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// A ship's hull box as a shot is tested against it, for debugging (FlightServer::DebugShotHulls).
struct ShotHull
{
  EntityId id = 0;
  std::array<Neuron::WorldVector, 4> cornersWorld; // HullCornersWorld's, in order round the box
};

/// Owns the sector: every ship in it, each an entity, and every shot. Each connection flies one ship. Its commands are
/// queued and applied one a tick, in order; every SNAPSHOT_INTERVAL_TICKS the player is sent a SectorSnapshot of what their
/// side's sensors reach. Drones are flown by orders, through the same commands. Shots and rams do damage under the zone
/// rule, and nobody inside a safe zone damages or is damaged; a ship with no hull left is destroyed and comes back after a while by FTL jump. Nothing here knows whether a
/// connection is in memory or on a network, or that a renderer exists. The sector's asteroid belt drifts past, blocking ships
/// and shots, and every player is sent all of it (ADR-023).
///
/// A player is their PlayerId, not their connection (Design/MVP-Mining.md §2). A connection says who it is with a Hello,
/// first; until then it has no ship and is sent nothing. A player who leaves keeps their state, which Capture writes and
/// a later Hello with the same id takes up again: the ship comes back where it was, as it was.
///
/// Each player also owns MINERS_PER_PLAYER Miners and a stockpile of ore (§4; ADR-024). The Miners are made docked with the
/// player, work by the orders OrderMiner gives them (MinerWork), deliver into the stockpile, leave and return with their
/// player, and come back docked after MINER_RESPAWN_TICKS when destroyed, with their order and without their cargo. A
/// player's Frigate and Miners are all their side's sensors. Each player is sent their stockpile once after their Hello and
/// again whenever it rises, and is told which of the ships they sense are their own. A player orders their Miners with
/// OrderRequests, which reach OrderMiner as their commands reach their Frigate (Design/MVP-Mining.md §5; ADR-029).
class FlightServer
{
public:
  /// The sector is _zone everywhere outside _safeZones: PvP, with the Starbase's safe zone, unless a test picks otherwise.
  explicit FlightServer(int _snapshotIntervalTicks = SNAPSHOT_INTERVAL_TICKS, ZoneKind _zone = ZoneKind::PvP,
                        SafeZones _safeZones = MvpSafeZones());

  /// A new connection, waiting for its Hello. A Hello in this build's protocol, with an id that is not nil and not already
  /// connected, admits the player; anything else first, or a Hello that is not that, closes the connection.
  /// - An id the server has never seen is a new player: a Frigate of _faction arriving at _arrivalWorld, which is also where it
  ///   comes back after the ship is destroyed. Both are kept with the player from then on.
  /// - An id the server knows takes up the state it left: its own faction and arrival point, its ship where it was (arriving
  ///   by FTL jump there), or its countdown to come back if it was destroyed. _arrivalWorld and _faction are not used.
  /// Ships of one faction share their sensors; in PvP every pilot is a target to every other.
  /// A new player starts the tutorial story when _tutorial is set, and is on Done without it; a player the server knows takes up
  /// their own story, whatever _tutorial says (ADR-035).
  /// A new player's Frigate arrives the first time at _firstArrivalWorld, facing the Starbase, when it is given (Design/Story.md
  /// §3: STORY_ARRIVAL_WORLD); every later arrival is at _arrivalWorld (ADR-037).
  Neuron::ConnectionId Connect(std::unique_ptr<Neuron::Transport> _transport, Neuron::WorldVector _arrivalWorld = SHIP_START_WORLD,
                               Faction _faction = PLAYER_FACTION, bool _tutorial = false,
                               std::optional<Neuron::WorldVector> _firstArrivalWorld = std::nullopt);

  /// A new drone: an enemy Destroyer at the first point of _patrolWorld, which it patrols round and round. It attacks the
  /// nearest player within DRONE_AGGRO_TILES and returns to its patrol when that player is DRONE_LEASH_TILES from the route.
  EntityId AddDrone(std::span<const Neuron::WorldVector> _patrolWorld);

  /// One simulation tick (FlightTuning.h): read every command that has arrived, bring back any ship whose time has come,
  /// move the shots already in flight, give each ship its next command, step it and fire its gun if asked and ready,
  /// resolve rams, recharge shields, remove what was destroyed, and pass on what happened to every player whose side
  /// senses it. On a snapshot tick, send each player theirs. A connection that sends something malformed is closed, and
  /// a closed connection's ship leaves the sector. The belt is brought to the tick first, and what happened to it goes to
  /// every player.
  void Tick();

  [[nodiscard]] std::size_t ShipCount() const noexcept
  {
    return m_ships.size();
  }

  [[nodiscard]] std::uint32_t CurrentTick() const noexcept
  {
    return m_tick;
  }

  /// For debugging only: F9's shot diagnostics draw these in a Debug build (Design/MVP-Combat.md §6). Every ship in the sector
  /// now, with the hull box shots are tested against where it stood at the end of _frameTick (PoseHistory::PoseAt): where a
  /// shot from a command made at that view tick meets it in the next tick, unless that is further back than REWIND_MAX_TICKS.
  [[nodiscard]] std::vector<ShotHull> DebugShotHulls(std::uint32_t _frameTick) const;

  /// The sector's belt: what it holds, mining it (BeltSimulation::Mine) and saving and restoring it. What is done to it
  /// between ticks goes to every player with the next tick's events.
  [[nodiscard]] BeltSimulation& Belt() noexcept
  {
    return m_belt;
  }
  [[nodiscard]] const BeltSimulation& Belt() const noexcept
  {
    return m_belt;
  }

  /// The ships of _playerId's Miners in the sector now, in the order the Miners were made: none for a player who is not
  /// connected, and none for a Miner waiting to come back.
  [[nodiscard]] std::vector<EntityId> MinerShips(const PlayerId& _playerId) const;

  /// Gives _order to the Miner flying as _shipId, for _playerId, from the next tick on (MinerWork::SetOrder). False, changing
  /// nothing, unless the ship is in the sector, is a Miner, is _playerId's, and the order is a DockOrder or a MineOrder on a
  /// rock in the belt.
  [[nodiscard]] bool OrderMiner(const PlayerId& _playerId, EntityId _shipId, const Order& _order);

  /// How many OrderRequests the server has dropped since it started: well formed, from a player, and not one OrderMiner takes
  /// (a ship that is not in the sector, not a Miner or not the sender's, or a rock not in the belt). A malformed one closes its
  /// connection instead, as any malformed message does.
  [[nodiscard]] std::uint64_t DroppedOrders() const noexcept
  {
    return m_droppedOrders;
  }

  /// The ore in _playerId's stockpile; 0 for a player the server has never seen.
  [[nodiscard]] std::uint32_t StockpileOre(const PlayerId& _playerId) const;

  /// The goal of the tutorial story _playerId is on; Done for a player the server has never seen.
  [[nodiscard]] StoryStep StoryStepOf(const PlayerId& _playerId) const;

  /// What a checkpoint keeps, between ticks: the tick, every player who has said Hello (connected or not, ordered by id) with
  /// their Frigate, their stockpile and their Miners, every drone in the order it was added, and the belt. Shots in flight,
  /// sensor state and entity ids are not kept.
  [[nodiscard]] UniverseRecord Capture() const;

  /// Takes up a universe Capture made, on a server that has its drones and no connection yet. The tick goes on from the
  /// universe's. Every player in it is known and absent until their Hello, when their Miners come back as they were and go on
  /// with their work. The first drones get the first records, as many as both have: each is back where it was, as it was, on
  /// its patrol from the point nearest it (its order is not kept), or waiting to come back. A drone with no record keeps its
  /// fresh start, and a record with no drone is dropped. A countdown is held to the respawn time it counts down from. The
  /// belt is the universe's, on the universe's tick: its rocks are where they were and it refills on the same schedule, and a
  /// player connected now is sent the whole of it in their next snapshot.
  void Restore(const UniverseRecord& _universe);

private:
  /// A player's laser struck a ship nobody controls, on this tick: what credits them with destroying it (ADR-035).
  struct Strike
  {
    PlayerId playerId;
    std::uint32_t tick = 0;
  };

  struct Ship
  {
    EntityId id = 0;
    Combatant combatant;
    ShipClass shipClass = ShipClass::Frigate;
    ShipFlight flight;
    Durability durability;
    int laserCooldownTicks = 0;  // until the gun can fire again
    int laserIntervalTicks = 0;  // between shots with the trigger held
    std::vector<Strike> strikes; // a drone's only: the last strike of each player who struck it
  };

  /// Everything that happened in the sector in one tick, before it is sorted out by who senses it.
  struct SectorEvents
  {
    std::vector<ShotFired> fired;
    std::vector<ShotEnded> ended;
    std::vector<ShipsCollided> collisions;
    std::vector<ShipDestroyed> destroyed;
    std::vector<ShipArrived> arrived;
  };

  struct Drone
  {
    EntityId shipId = 0; // 0 while destroyed
    std::vector<Neuron::WorldVector> patrolWorld;
    OrderPilot pilot;
    std::uint32_t returnTick = 0; // while destroyed, the tick it comes back on
  };

  /// What the ships of one faction reach.
  struct FactionCoverage
  {
    Faction faction = PLAYER_FACTION;
    SensorCoverage coverage;
  };

  /// One of a player's Miners.
  struct Miner
  {
    EntityId shipId = 0;           // 0 while destroyed and waiting to come back
    MinerWork work;                // its order, phase and hold, kept while it is destroyed
    Neuron::WorldVector lostWorld; // where it was destroyed
    std::uint32_t returnTick = 0;  // while destroyed, the tick it comes back on
  };

  /// A connection that has not yet said Hello, and what Connect asked for a player who turns out to be new.
  struct PendingConnection
  {
    Neuron::ConnectionId connection;
    Neuron::WorldVector arrivalWorld;
    Faction faction = PLAYER_FACTION;
    bool tutorial = false;
    std::optional<Neuron::WorldVector> firstArrivalWorld;
  };

  struct Pilot
  {
    Neuron::ConnectionId connection;
    PlayerId playerId = NO_PLAYER;
    Faction faction = PLAYER_FACTION;                    // the side of this player's ships, whose sensors this player shares
    Neuron::WorldVector arrivalWorld = SHIP_START_WORLD; // where the ship arrives, and comes back after destruction
    EntityId shipId = 0;                                 // 0 while destroyed and waiting to come back
    Neuron::WorldVector lostWorld;                       // where the ship was destroyed: the player's sensors watch from here meanwhile
    std::uint32_t returnTick = 0;                        // while destroyed, the tick the ship comes back on
    std::vector<ShipCommand> queuedCommands;             // arrived and not yet applied, oldest first, at most COMMAND_QUEUE_LIMIT
    ShipCommand command;                                 // the one applied last, repeated while the queue is empty
    std::vector<EntityId> sensed;                        // the ships in the last snapshot, for the sensors' hysteresis
    SectorEvents events;                                 // what this player's side sensed since the last snapshot
    BeltEvents beltEvents;                               // what happened to the belt since the last snapshot
    bool beltSent = false;                               // the whole belt went in a snapshot; from then on only what changes
    std::array<Miner, MINERS_PER_PLAYER> miners;
    std::uint32_t stockpileOre = 0;
    bool stockpileSent = false; // the stockpile as it is now went to the player; cleared by every delivery
    StoryProgress story;
    std::optional<StoryStatus> storySent; // the story's status last sent to the player; nothing before the first
  };

  void ReadCommands();
  /// Admits the player _hello names on _waiting's connection, as Connect describes. False, admitting nobody, for a Hello
  /// in another protocol version, the nil id, or an id that is already connected.
  [[nodiscard]] bool Admit(const PendingConnection& _waiting, const Hello& _hello);
  void RemoveDeparted();
  void ReturnShips();
  /// What _pilot's ships stand as: their side, their player, and whether their player is still a newcomer.
  [[nodiscard]] static Combatant CombatantOf(const Pilot& _pilot) noexcept;
  /// Brings the newcomer flag on _pilot's ships in the sector up to their story.
  void MarkNewcomer(const Pilot& _pilot) noexcept;
  /// Notes what each player's Frigate has done for their story this tick and moves them on through every goal now met.
  void UpdateStory();
  /// _pilot's Frigate arrives at its arrival point, facing SHIP_START_FACING; or at _firstArrivalWorld, when given, facing the
  /// Starbase.
  EntityId ArriveFrigate(Pilot& _pilot, std::optional<Neuron::WorldVector> _firstArrivalWorld = std::nullopt);
  EntityId ArriveDrone(Drone& _drone);
  /// _pilot's Frigate comes back as _kept says it was, a new entity, arriving by FTL jump where it is.
  EntityId ReturnFrigate(Pilot& _pilot, const ShipRecord& _kept);
  /// _drone takes up _kept, from Restore.
  void RestoreDrone(Drone& _drone, const ShipRecord& _kept);
  /// _pilot's Miner _minerIndex arrives at its dock point with full hull and shield, docked, a new entity.
  void ArriveMiner(Pilot& _pilot, std::size_t _minerIndex);
  /// _pilot's Miner _minerIndex takes up _kept on the player's return: its work, and its ship where it was, arriving by FTL
  /// jump there, or its countdown to come back if it was destroyed.
  void ReturnMiner(Pilot& _pilot, std::size_t _minerIndex, const MinerRecord& _kept);
  /// Every Miner in the sector works out its tick from where it stands: what it cuts and unloads, and how it flies. Deliveries
  /// go into their owner's stockpile.
  [[nodiscard]] std::vector<std::pair<EntityId, ShipCommand>> WorkMiners();
  /// What is kept of a ship in the sector now.
  [[nodiscard]] static ShipRecord RecordOf(const Ship& _ship) noexcept;
  /// What is kept of a connected player.
  [[nodiscard]] PlayerRecord RecordOf(const Pilot& _pilot) const;
  /// The connected player _playerId, if they are.
  [[nodiscard]] const Pilot* FindPilot(const PlayerId& _playerId) const noexcept;
  [[nodiscard]] Ship& ShipWithId(EntityId _id) noexcept;
  [[nodiscard]] Ship* FindShip(EntityId _id) noexcept;
  [[nodiscard]] const Ship* FindShip(EntityId _id) const noexcept;
  /// What the zone rule needs to know of _ship now: its combatant, and whether its centre is inside a safe zone.
  [[nodiscard]] Combatant Standing(const Ship& _ship) const noexcept;
  /// Every ship a shot can strike, where it stands now.
  [[nodiscard]] std::vector<ShotTarget> ShotTargets() const;
  /// Adds _ship to the sector, where its history of poses starts again: wherever it was, a shot is never tested against it there.
  void PlaceShip(const Ship& _ship);
  /// Keeps where every ship stands at the end of this tick, for the shots rewound to it.
  void RecordPoses();
  /// Applies the damage of every shot in _ended that struck a ship, and says whether its shield or hull took it.
  /// _shooters are the players who fired _ended, index for index (LaserShots::EndedShooters).
  void StrikeShips(std::span<ShotEnded> _ended, std::span<const PlayerId> _shooters);
  /// Applies _command to _ship for this tick: flight, then the gun, against _targets, rewound _rewindTicks (RewindTicks). A
  /// shot fired is added to the tick's events, and so is one that strikes something at once, inside the muzzle.
  void Fly(Ship& _ship, const ShipCommand& _command, std::span<const ShotTarget> _targets, int _rewindTicks = 0);
  /// Every pair of ships whose squares overlap after the tick's flying, and that can damage each other, collides.
  void ResolveRams();
  /// Removes every ship with no hull left, and starts the clock on its return.
  void RemoveDestroyed();
  /// A drone's choice of order for this tick: attack a player who came near, or give up on one who got away or who has
  /// entered a safe zone.
  void ChooseOrder(Drone& _drone);
  /// What every faction's ships reach, from where they stand now, built the first time it is asked in a tick.
  void RefreshCoverage();
  /// What _faction's ships reach: the same for every pilot of the side. Nothing for a faction with no ship.
  [[nodiscard]] const SensorCoverage& CoverageOf(Faction _faction) const noexcept;
  void PassOn();
  /// Hands what happened to the belt this tick to every player: the belt is the sector's map, and every player knows it.
  void PassOnBelt();
  /// The belt's rocks where they are this tick, for the ships and shots among them.
  [[nodiscard]] RockScene Rocks() const noexcept;
  void SendSnapshots();

  Neuron::ConnectionTable m_connections;
  std::vector<Ship> m_ships;
  std::vector<Pilot> m_pilots;
  std::vector<PendingConnection> m_pending;  // connections waiting for their Hello, oldest first
  std::map<PlayerId, PlayerRecord> m_absent; // players who have said Hello and are not connected now, as Capture keeps them
  std::vector<Drone> m_drones;
  std::vector<Neuron::WorldRect> m_obstaclesWorld;
  LaserShots m_shots;
  ShotBounds m_firingBounds; // the hull boxes' bounds the shots fired in a tick share: forgotten when their targets are taken
  PoseHistory m_poses;       // every ship's pose at the end of the last ticks, for the shots rewound to what their shooter saw
  SectorEvents m_events;     // this tick's, and any from between ticks (a player joining)
  SafeZones m_safeZones;
  Neuron::WorldRect m_starbaseWorld; // the Starbase's footprint, which the story's first goals are measured from
  BeltSimulation m_belt;
  std::vector<FactionCoverage> m_coverage; // valid while !m_coverageStale
  bool m_coverageStale = true;
  ZoneKind m_zone = ZoneKind::PvP;
  int m_snapshotIntervalTicks = SNAPSHOT_INTERVAL_TICKS;
  std::uint32_t m_tick = 0;
  EntityId m_nextEntityId = 1;
  std::uint64_t m_droppedOrders = 0;
};

} // namespace Game
