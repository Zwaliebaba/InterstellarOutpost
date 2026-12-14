#include "pch.h"

#include "FlightServer.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "OrderPilot.h"
#include "SensorRange.h"
#include "SpatialGrid.h"
#include "StationField.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace Game
{

namespace
{

/// How far _pointWorld is from a closed patrol loop: the nearest point on any of its legs, the last back to the first.
/// The leash is measured from here rather than from the drone, which flies as fast as a player and would otherwise
/// follow one fleeing at full speed for ever, holding ATTACK_RANGE_TILES off.
[[nodiscard]] float DistanceToRouteTiles(Neuron::WorldVector _pointWorld, std::span<const Neuron::WorldVector> _routeWorld) noexcept
{
  float nearestTiles = std::numeric_limits<float>::infinity();
  for (std::size_t index = 0; index < _routeWorld.size(); ++index)
  {
    const Neuron::WorldVector fromWorld = _routeWorld[index];
    const Neuron::WorldVector legWorld = _routeWorld[(index + 1) % _routeWorld.size()] - fromWorld;
    const Neuron::WorldVector offsetWorld = _pointWorld - fromWorld;
    const float legSquared = legWorld.x * legWorld.x + legWorld.y * legWorld.y;
    const float along =
      legSquared > 0.0f ? std::clamp((offsetWorld.x * legWorld.x + offsetWorld.y * legWorld.y) / legSquared, 0.0f, 1.0f) : 0.0f;
    nearestTiles = std::min(nearestTiles, Neuron::Length(offsetWorld - legWorld * along));
  }
  return nearestTiles;
}

/// The point of a patrol route nearest _pointWorld: where a drone taken off its patrol picks it up again.
[[nodiscard]] std::size_t NearestPatrolPoint(std::span<const Neuron::WorldVector> _routeWorld, Neuron::WorldVector _pointWorld) noexcept
{
  std::size_t nearest = 0;
  for (std::size_t index = 1; index < _routeWorld.size(); ++index)
  {
    if (Neuron::Length(_routeWorld[index] - _pointWorld) < Neuron::Length(_routeWorld[nearest] - _pointWorld))
    {
      nearest = index;
    }
  }
  return nearest;
}

/// A little more than touching, so two ships just pushed apart are not still overlapping by float rounding.
constexpr float SEPARATION_MARGIN_TILES = 1.0e-3f;

/// What the ship's durability starts at, by class.
[[nodiscard]] Durability FullDurability(ShipClass _shipClass) noexcept
{
  switch (_shipClass)
  {
  case ShipClass::Destroyer:
    return {DRONE_HULL, DRONE_SHIELD};
  case ShipClass::Miner:
    return {MINER_HULL, MINER_SHIELD};
  case ShipClass::Frigate:
    break;
  }
  return {FRIGATE_HULL, FRIGATE_SHIELD};
}

/// _ore added to _stockpileOre, held at the most a stockpile can count rather than wrapping round.
[[nodiscard]] std::uint32_t AddOre(std::uint32_t _stockpileOre, int _ore) noexcept
{
  const auto ore = static_cast<std::uint32_t>(std::max(_ore, 0));
  return ore > std::numeric_limits<std::uint32_t>::max() - _stockpileOre ? std::numeric_limits<std::uint32_t>::max() : _stockpileOre + ore;
}

/// The order a Miner's record keeps: a MineOrder on its rock, or a DockOrder for none.
[[nodiscard]] Order MinerOrderOf(RockId _orderRockId) noexcept
{
  return _orderRockId != 0 ? Order(MineOrder{_orderRockId}) : Order(DockOrder{});
}

/// The order an OrderRequest asks for.
[[nodiscard]] Order OrderOf(const RequestedOrder& _requested) noexcept
{
  return _requested.kind == OrderKind::Mine ? Order(MineOrder{_requested.rockId}) : Order(DockOrder{});
}

[[nodiscard]] float Dot(Neuron::WorldVector _a, Neuron::WorldVector _b) noexcept
{
  return _a.x * _b.x + _a.y * _b.y;
}

/// The facing that looks from the first point of a route to its second: where a drone on it starts out pointing.
[[nodiscard]] Neuron::Direction RouteFacing(std::span<const Neuron::WorldVector> _routeWorld) noexcept
{
  return _routeWorld.size() > 1 ? FacingToward(_routeWorld[1] - _routeWorld[0], SHIP_START_FACING) : SHIP_START_FACING;
}

/// Where a ship in _flight stands and faces, for its hull box.
[[nodiscard]] HullPose PoseOf(const ShipFlight& _flight) noexcept
{
  return {_flight.PositionWorld(), _flight.Facing()};
}

/// How far _pointWorld is from _rectWorld: 0 inside it or on its edge.
[[nodiscard]] float DistanceToRectTiles(const Neuron::WorldRect& _rectWorld, Neuron::WorldVector _pointWorld) noexcept
{
  const float offsetX = std::max({_rectWorld.minX - _pointWorld.x, 0.0f, _pointWorld.x - _rectWorld.maxX});
  const float offsetY = std::max({_rectWorld.minY - _pointWorld.y, 0.0f, _pointWorld.y - _rectWorld.maxY});
  return std::sqrt(offsetX * offsetX + offsetY * offsetY);
}

template <typename T> void Append(std::vector<T>& _to, const std::vector<T>& _from)
{
  _to.insert(_to.end(), _from.begin(), _from.end());
}

} // namespace

FlightServer::FlightServer(int _snapshotIntervalTicks, ZoneKind _zone, SafeZones _safeZones)
  : m_safeZones(std::move(_safeZones)),
    m_zone(_zone),
    m_snapshotIntervalTicks(std::max(1, _snapshotIntervalTicks))
{
  m_obstaclesWorld.reserve(STATION_PLACEMENTS.size());
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    m_obstaclesWorld.push_back(FootprintWorld(placement));
    if (placement.spritePath == STARBASE_SPRITE_PATH)
    {
      m_starbaseWorld = FootprintWorld(placement);
    }
  }
}

Neuron::ConnectionId FlightServer::Connect(std::unique_ptr<Neuron::Transport> _transport, Neuron::WorldVector _arrivalWorld,
                                           Faction _faction, bool _tutorial, std::optional<Neuron::WorldVector> _firstArrivalWorld)
{
  const Neuron::ConnectionId connection = m_connections.Add(std::move(_transport));
  m_pending.push_back({connection, _arrivalWorld, _faction, _tutorial, _firstArrivalWorld});
  return connection;
}

bool FlightServer::Admit(const PendingConnection& _waiting, const Hello& _hello)
{
  if (_hello.protocolVersion != FLIGHT_PROTOCOL_VERSION || _hello.playerId.IsNil() ||
      std::ranges::find(m_pilots, _hello.playerId, &Pilot::playerId) != m_pilots.end())
  {
    return false;
  }
  Pilot pilot;
  pilot.connection = _waiting.connection;
  pilot.playerId = _hello.playerId;
  if (const auto absent = m_absent.find(_hello.playerId); absent != m_absent.end())
  {
    const PlayerRecord& kept = absent->second;
    pilot.faction = kept.faction;
    pilot.arrivalWorld = kept.arrivalWorld;
    pilot.story = StoryProgress(kept.story); // before the ships, which stand as newcomers by it
    if (kept.frigate.destroyed)
    {
      pilot.lostWorld = kept.frigate.flight.positionWorld;
      pilot.returnTick = m_tick + std::min(kept.frigate.respawnTicks, static_cast<std::uint32_t>(RESPAWN_TICKS));
    }
    else
    {
      ReturnFrigate(pilot, kept.frigate);
    }
    pilot.stockpileOre = kept.stockpileOre;
    for (std::size_t index = 0; index < pilot.miners.size(); ++index)
    {
      ReturnMiner(pilot, index, kept.miners[index]);
    }
    m_absent.erase(absent);
  }
  else
  {
    pilot.faction = _waiting.faction;
    pilot.arrivalWorld = _waiting.arrivalWorld;
    pilot.story = _waiting.tutorial ? StoryProgress::Tutorial() : StoryProgress();
    ArriveFrigate(pilot, _waiting.firstArrivalWorld);
    for (std::size_t index = 0; index < pilot.miners.size(); ++index)
    {
      ArriveMiner(pilot, index);
    }
  }
  m_pilots.push_back(std::move(pilot));
  return true;
}

void FlightServer::ArriveMiner(Pilot& _pilot, std::size_t _minerIndex)
{
  const EntityId shipId = m_nextEntityId++;
  const Neuron::WorldVector dockWorld = MinerDockWorld(_minerIndex);
  PlaceShip({shipId,
             CombatantOf(_pilot),
             ShipClass::Miner,
             ShipFlight(dockWorld, SHIP_START_FACING, ShipHalfExtentTiles(ShipClass::Miner)),
             FullDurability(ShipClass::Miner),
             0,
             LASER_COOLDOWN_TICKS,
             {}});
  _pilot.miners[_minerIndex].shipId = shipId;
  m_events.arrived.push_back({0, shipId, dockWorld});
}

void FlightServer::ReturnMiner(Pilot& _pilot, std::size_t _minerIndex, const MinerRecord& _kept)
{
  Miner& miner = _pilot.miners[_minerIndex];
  miner.work = MinerWork(MinerOrderOf(_kept.orderRockId), _kept.phase, _kept.cargoOre);
  if (_kept.ship.destroyed)
  {
    miner.shipId = 0;
    miner.lostWorld = _kept.ship.flight.positionWorld;
    miner.returnTick = m_tick + std::min(_kept.ship.respawnTicks, static_cast<std::uint32_t>(MINER_RESPAWN_TICKS));
    return;
  }
  const EntityId shipId = m_nextEntityId++;
  Ship ship{shipId,
            CombatantOf(_pilot),
            ShipClass::Miner,
            ShipFlight(_kept.ship.flight, ShipHalfExtentTiles(ShipClass::Miner)),
            FullDurability(ShipClass::Miner),
            0,
            LASER_COOLDOWN_TICKS,
            {}};
  ship.durability.Restore(_kept.ship.hull, _kept.ship.shield);
  PlaceShip(ship);
  miner.shipId = shipId;
  m_events.arrived.push_back({0, shipId, _kept.ship.flight.positionWorld});
}

EntityId FlightServer::AddDrone(std::span<const Neuron::WorldVector> _patrolWorld)
{
  std::vector<Neuron::WorldVector> patrolWorld(_patrolWorld.begin(), _patrolWorld.end());
  if (patrolWorld.empty())
  {
    patrolWorld.push_back(SHIP_START_WORLD);
  }
  m_drones.push_back({0, patrolWorld, OrderPilot(PatrolOrder{patrolWorld, 1}), 0});
  return ArriveDrone(m_drones.back());
}

EntityId FlightServer::ArriveFrigate(Pilot& _pilot, std::optional<Neuron::WorldVector> _firstArrivalWorld)
{
  const EntityId shipId = m_nextEntityId++;
  const Neuron::WorldVector arrivalWorld = _firstArrivalWorld.value_or(_pilot.arrivalWorld);
  const Neuron::WorldVector starbaseCenterWorld{(m_starbaseWorld.minX + m_starbaseWorld.maxX) / 2.0f,
                                                (m_starbaseWorld.minY + m_starbaseWorld.maxY) / 2.0f};
  const Neuron::Direction facing =
    _firstArrivalWorld.has_value() ? FacingToward(starbaseCenterWorld - arrivalWorld, SHIP_START_FACING) : SHIP_START_FACING;
  PlaceShip({shipId,
             CombatantOf(_pilot),
             ShipClass::Frigate,
             ShipFlight(arrivalWorld, facing, ShipHalfExtentTiles(ShipClass::Frigate)),
             FullDurability(ShipClass::Frigate),
             0,
             LASER_COOLDOWN_TICKS,
             {}});
  _pilot.shipId = shipId;
  m_events.arrived.push_back({0, shipId, arrivalWorld});
  return shipId;
}

EntityId FlightServer::ReturnFrigate(Pilot& _pilot, const ShipRecord& _kept)
{
  const EntityId shipId = m_nextEntityId++;
  Ship ship{shipId,
            CombatantOf(_pilot),
            ShipClass::Frigate,
            ShipFlight(_kept.flight, ShipHalfExtentTiles(ShipClass::Frigate)),
            FullDurability(ShipClass::Frigate),
            0,
            LASER_COOLDOWN_TICKS,
            {}};
  ship.durability.Restore(_kept.hull, _kept.shield);
  PlaceShip(ship);
  _pilot.shipId = shipId;
  m_events.arrived.push_back({0, shipId, _kept.flight.positionWorld});
  return shipId;
}

EntityId FlightServer::ArriveDrone(Drone& _drone)
{
  // A returning drone is a new entity: whatever was attacking the old one has lost it.
  const EntityId shipId = m_nextEntityId++;
  const Neuron::WorldVector startWorld = _drone.patrolWorld.front();
  // It starts facing the second point, so it sets off on its patrol without first turning round.
  PlaceShip({shipId,
             {ENEMY_FACTION, NO_PLAYER},
             ShipClass::Destroyer,
             ShipFlight(startWorld, RouteFacing(_drone.patrolWorld), ShipHalfExtentTiles(ShipClass::Destroyer)),
             FullDurability(ShipClass::Destroyer),
             0,
             DRONE_LASER_COOLDOWN_TICKS,
             {}});
  _drone.shipId = shipId;
  _drone.pilot.SetOrder(PatrolOrder{_drone.patrolWorld, 1});
  m_events.arrived.push_back({0, shipId, startWorld});
  return shipId;
}

void FlightServer::Tick()
{
  ReadCommands();
  RemoveDeparted();

  ++m_tick;
  // The rocks are where the tick has them for everything that follows; those that have drifted out are gone.
  m_belt.Step(m_tick);
  ReturnShips();

  // Shots already in flight move first, against the ships where they stand, so a shot fired this tick is seen where it
  // left the gun. A ship they destroy is gone before it can fly or fire.
  std::vector<ShotTarget> targets = ShotTargets();
  m_shots.Step({m_obstaclesWorld, targets, m_zone, Rocks(), &m_poses, m_tick});
  std::vector<ShotEnded> ended = m_shots.Ended();
  StrikeShips(ended, m_shots.EndedShooters());
  Append(m_events.ended, ended);
  RemoveDestroyed();

  // Every ship's command is chosen from the sector as it stands now, and guns fire at ships where they stand now.
  targets = ShotTargets();
  m_firingBounds.Forget();
  for (Pilot& pilot : m_pilots)
  {
    // One command a tick, in the order they were sent. With none waiting, the last one holds. A player with no ship still
    // uses theirs up, so the queue doesn't back up while they wait.
    if (!pilot.queuedCommands.empty())
    {
      pilot.command = pilot.queuedCommands.front();
      pilot.queuedCommands.erase(pilot.queuedCommands.begin());
    }
    if (pilot.shipId != 0)
    {
      // The player's shots meet the other ships where their client drew them; a drone's and a Miner's, where they stand.
      Fly(ShipWithId(pilot.shipId), pilot.command, targets, RewindTicks(m_tick, pilot.command.viewTick));
    }
  }

  // Each drone reads the sector as it stood at the start of the tick's flying, as its player opponents' commands did.
  std::vector<ShipCommand> droneCommands(m_drones.size());
  const ShipLookup findShip = [this](EntityId _id) -> std::optional<ShipSighting>
  {
    const Ship* ship = FindShip(_id);
    return ship != nullptr ? std::optional(ShipSighting{ship->flight.PositionWorld(), ship->flight.Facing()}) : std::nullopt;
  };
  for (std::size_t index = 0; index < m_drones.size(); ++index)
  {
    Drone& drone = m_drones[index];
    if (drone.shipId != 0)
    {
      ChooseOrder(drone);
      droneCommands[index] = drone.pilot.NextCommand(ShipWithId(drone.shipId).flight.State(), findShip);
    }
  }
  const std::vector<std::pair<EntityId, ShipCommand>> minerCommands = WorkMiners();
  for (std::size_t index = 0; index < m_drones.size(); ++index)
  {
    if (m_drones[index].shipId != 0)
    {
      Fly(ShipWithId(m_drones[index].shipId), droneCommands[index], targets);
    }
  }
  for (const auto& [shipId, command] : minerCommands)
  {
    Fly(ShipWithId(shipId), command, targets);
  }

  ResolveRams();
  for (Ship& ship : m_ships)
  {
    ship.durability.Tick(SHIELD_RECHARGE_PER_SECOND);
  }
  RemoveDestroyed();
  UpdateStory();

  // From here to the end of the tick no ship moves, so what the sides reach is worked out once, if it is asked at all. Where
  // they stand is what this tick's snapshot carries, and what a shot rewound to this tick meets.
  RecordPoses();
  m_coverageStale = true;
  PassOn();
  PassOnBelt();
  if (m_tick % static_cast<std::uint32_t>(m_snapshotIntervalTicks) == 0)
  {
    SendSnapshots();
  }
}

std::vector<std::pair<EntityId, ShipCommand>> FlightServer::WorkMiners()
{
  // Like the drones, each Miner reads the sector as it stood at the start of the tick's flying. What one cuts is gone from
  // the belt for the next.
  std::vector<std::pair<EntityId, ShipCommand>> commands;
  for (Pilot& pilot : m_pilots)
  {
    for (std::size_t index = 0; index < pilot.miners.size(); ++index)
    {
      Miner& miner = pilot.miners[index];
      if (miner.shipId == 0)
      {
        continue;
      }
      const MinerStep step = miner.work.Step(ShipWithId(miner.shipId).flight.State(), MinerDockWorld(index), m_belt, m_tick);
      if (step.deliveredOre > 0)
      {
        pilot.stockpileOre = AddOre(pilot.stockpileOre, step.deliveredOre);
        pilot.stockpileSent = false;
        pilot.story.NoteDelivery();
      }
      commands.emplace_back(miner.shipId, step.command);
    }
  }
  return commands;
}

void FlightServer::ReturnShips()
{
  for (Pilot& pilot : m_pilots)
  {
    if (pilot.shipId == 0 && pilot.returnTick <= m_tick)
    {
      ArriveFrigate(pilot);
    }
    for (std::size_t index = 0; index < pilot.miners.size(); ++index)
    {
      if (pilot.miners[index].shipId == 0 && pilot.miners[index].returnTick <= m_tick)
      {
        ArriveMiner(pilot, index);
      }
    }
  }
  for (Drone& drone : m_drones)
  {
    if (drone.shipId == 0 && drone.returnTick <= m_tick)
    {
      ArriveDrone(drone);
    }
  }
}

Combatant FlightServer::CombatantOf(const Pilot& _pilot) noexcept
{
  return {_pilot.faction, _pilot.playerId, false, _pilot.story.IsNewcomer()};
}

void FlightServer::MarkNewcomer(const Pilot& _pilot) noexcept
{
  const bool newcomer = _pilot.story.IsNewcomer();
  if (_pilot.shipId != 0)
  {
    ShipWithId(_pilot.shipId).combatant.newcomer = newcomer;
  }
  for (const Miner& miner : _pilot.miners)
  {
    if (miner.shipId != 0)
    {
      ShipWithId(miner.shipId).combatant.newcomer = newcomer;
    }
  }
}

void FlightServer::UpdateStory()
{
  for (Pilot& pilot : m_pilots)
  {
    StoryView view;
    if (pilot.shipId != 0)
    {
      const ShipFlight& frigate = ShipWithId(pilot.shipId).flight;
      const Neuron::WorldVector frigateWorld = frigate.PositionWorld();
      if (!m_safeZones.InSafeZone(frigateWorld))
      {
        pilot.story.NoteOutsideSafeZone();
      }
      view = {true, DistanceToRectTiles(m_starbaseWorld, frigateWorld), frigate.SpeedTilesPerSecond()};
    }
    pilot.story.Advance(view);
    // A delivery this tick, or the last goal met, ends the protection on every ship the player has.
    MarkNewcomer(pilot);
  }
}

Combatant FlightServer::Standing(const Ship& _ship) const noexcept
{
  Combatant combatant = _ship.combatant;
  combatant.inSafeZone = m_safeZones.InSafeZone(_ship.flight.PositionWorld());
  return combatant;
}

std::vector<ShotTarget> FlightServer::ShotTargets() const
{
  std::vector<ShotTarget> targets;
  targets.reserve(m_ships.size());
  for (const Ship& ship : m_ships)
  {
    targets.push_back({ship.id, Standing(ship), ShipHullBox(ship.shipClass), PoseOf(ship.flight)});
  }
  return targets;
}

void FlightServer::PlaceShip(const Ship& _ship)
{
  m_ships.push_back(_ship);
  m_poses.Appear(_ship.id, PoseOf(_ship.flight));
}

void FlightServer::RecordPoses()
{
  std::vector<ShipPose> poses;
  poses.reserve(m_ships.size());
  for (const Ship& ship : m_ships)
  {
    poses.push_back({ship.id, PoseOf(ship.flight)});
  }
  m_poses.Record(m_tick, poses);
}

std::vector<ShotHull> FlightServer::DebugShotHulls(std::uint32_t _frameTick) const
{
  std::vector<ShotHull> hulls;
  hulls.reserve(m_ships.size());
  for (const Ship& ship : m_ships)
  {
    const std::optional<HullPose> pose = m_poses.PoseAt(ship.id, _frameTick);
    hulls.push_back({ship.id, HullCornersWorld(pose.value_or(PoseOf(ship.flight)), ShipHullBox(ship.shipClass))});
  }
  return hulls;
}

void FlightServer::StrikeShips(std::span<ShotEnded> _ended, std::span<const PlayerId> _shooters)
{
  for (std::size_t index = 0; index < _ended.size(); ++index)
  {
    ShotEnded& shot = _ended[index];
    Ship* target = shot.targetId != 0 ? FindShip(shot.targetId) : nullptr;
    if (target == nullptr)
    {
      continue;
    }
    shot.reason = target->durability.TakeDamage(LASER_DAMAGE) == HitKind::Shield ? ShotEndReason::Shield : ShotEndReason::Hull;
    // A player's strike on a drone is kept, for the credit when it is destroyed. Only lasers count: a ram is no way to take one.
    const PlayerId shooter = index < _shooters.size() ? _shooters[index] : NO_PLAYER;
    if (target->combatant.playerId == NO_PLAYER && shooter != NO_PLAYER)
    {
      const auto strike = std::ranges::find(target->strikes, shooter, &Strike::playerId);
      if (strike != target->strikes.end())
      {
        strike->tick = m_tick;
      }
      else
      {
        target->strikes.push_back({shooter, m_tick});
      }
    }
  }
}

void FlightServer::Fly(Ship& _ship, const ShipCommand& _command, std::span<const ShotTarget> _targets, int _rewindTicks)
{
  _ship.flight.Step(_command.throttle, _command.turn, m_obstaclesWorld, Rocks());

  _ship.laserCooldownTicks = std::max(0, _ship.laserCooldownTicks - 1);
  // A ship in a safe zone holds fire (ADR-038): its cooldown has counted down, and it fires the first tick it is out, if ready.
  if (!_command.fire || _ship.laserCooldownTicks > 0 || m_safeZones.InSafeZone(_ship.flight.PositionWorld()))
  {
    return;
  }
  const Neuron::WorldVector shipWorld = _ship.flight.PositionWorld();
  const Neuron::Direction heading = _ship.flight.Facing();
  const std::size_t endedBefore = m_shots.Ended().size();
  // The shooter stands where it has just flown to, which _targets, taken before the tick's flying, may not show; the shot
  // is kept up to date as it flies (LaserShots::Step).
  const std::uint32_t shotId =
    m_shots.Fire(shipWorld, heading, {m_obstaclesWorld, _targets, m_zone, Rocks(), &m_poses, m_tick, &m_firingBounds}, _ship.id,
                 Standing(_ship), _rewindTicks);
  m_events.fired.push_back(
    {0, shotId, _ship.id, _command.sequence, shipWorld + Neuron::DirectionVector(heading) * LASER_MUZZLE_TILES, heading});
  // A station or a ship inside the muzzle ends the shot in the tick it was fired.
  std::vector<ShotEnded> ended(m_shots.Ended().begin() + static_cast<std::ptrdiff_t>(endedBefore), m_shots.Ended().end());
  StrikeShips(ended, std::span(m_shots.EndedShooters()).subspan(endedBefore));
  Append(m_events.ended, ended);
  _ship.laserCooldownTicks = _ship.laserIntervalTicks;
}

void FlightServer::ResolveRams()
{
  const std::size_t shipCount = m_ships.size();
  if (shipCount < 2)
  {
    return;
  }

  // Each ship's collision square and standing are worked out once, and again for a ship a push moves, so a pair is judged on
  // where its ships stand when it comes up in the order, as it always was.
  std::vector<Neuron::WorldRect> boundsWorld(shipCount);
  std::vector<Combatant> standing(shipCount);
  std::vector<Neuron::WorldVector> startWorld(shipCount);
  float largestHalfTiles = 0.0f;
  for (std::size_t index = 0; index < shipCount; ++index)
  {
    boundsWorld[index] = m_ships[index].flight.BoundsWorld();
    standing[index] = Standing(m_ships[index]);
    startWorld[index] = m_ships[index].flight.PositionWorld();
    largestHalfTiles = std::max(largestHalfTiles, (boundsWorld[index].maxX - boundsWorld[index].minX) * 0.5f);
  }

  // Two squares overlap only when their centers are less than the sum of their half sides apart along both axes, so the ships
  // that can overlap one are in the cells round it. The pairs are still taken in the order of the full double loop (first ship by
  // index, then second), which matters because a push moves ships and the next pair sees where they went. A ship that has been
  // pushed is no longer where the grid has it, so it is tried against every other ship, and tried by every ship, from then on.
  // The grid leaves out the pairs the loop would turn down without changing anything (ADR-032). A ship that starts inside a safe
  // zone damages nobody and is damaged by nobody (CanDamage), so every pair it is in is skipped, it is never pushed and its
  // standing never changes: it is not in the grid and looks for no pairs. Two Miners never ram each other (ADR-031), so a Miner
  // looks only among the ships that are not Miners. Every player's Miners wait at the same two berths in the Starbase's safe
  // zone, where they found one another by the hundred for nothing.
  std::vector<Neuron::WorldVector> rammableWorld;
  std::vector<std::size_t> rammableShips; // the ship of each point of rammableWorld
  std::vector<Neuron::WorldVector> rammableNotMinersWorld;
  std::vector<std::size_t> rammableNotMiners;
  for (std::size_t index = 0; index < shipCount; ++index)
  {
    if (standing[index].inSafeZone)
    {
      continue;
    }
    rammableWorld.push_back(startWorld[index]);
    rammableShips.push_back(index);
    if (m_ships[index].shipClass != ShipClass::Miner)
    {
      rammableNotMinersWorld.push_back(startWorld[index]);
      rammableNotMiners.push_back(index);
    }
  }
  const SpatialGrid grid(largestHalfTiles * 2.0f, rammableWorld);
  const SpatialGrid notMinersGrid(largestHalfTiles * 2.0f, rammableNotMinersWorld);
  std::vector<bool> moved(shipCount, false);
  std::vector<std::size_t> movedShips;
  const auto markMoved = [&](std::size_t _index)
  {
    const Ship& ship = m_ships[_index];
    boundsWorld[_index] = ship.flight.BoundsWorld();
    standing[_index] = Standing(ship);
    if (!moved[_index] && (ship.flight.PositionWorld().x != startWorld[_index].x || ship.flight.PositionWorld().y != startWorld[_index].y))
    {
      moved[_index] = true;
      movedShips.push_back(_index);
    }
  };

  std::vector<std::size_t> seconds;
  for (std::size_t firstIndex = 0; firstIndex < shipCount; ++firstIndex)
  {
    seconds.clear();
    if (!moved[firstIndex])
    {
      // A ship that has not moved stands where it started, so one that started in a safe zone is still there.
      if (standing[firstIndex].inSafeZone)
      {
        continue;
      }
      const bool firstIsMiner = m_ships[firstIndex].shipClass == ShipClass::Miner;
      const SpatialGrid& candidates = firstIsMiner ? notMinersGrid : grid;
      const std::vector<std::size_t>& candidateShips = firstIsMiner ? rammableNotMiners : rammableShips;
      const float reachTiles = (boundsWorld[firstIndex].maxX - boundsWorld[firstIndex].minX) * 0.5f + largestHalfTiles;
      candidates.VisitNear(startWorld[firstIndex], reachTiles,
                           [&seconds, &candidateShips, firstIndex](std::uint32_t _point, Neuron::WorldVector)
                           {
                             const std::size_t index = candidateShips[_point];
                             if (index > firstIndex)
                             {
                               seconds.push_back(index);
                             }
                             return false;
                           });
      for (const std::size_t movedIndex : movedShips)
      {
        if (movedIndex > firstIndex)
        {
          seconds.push_back(movedIndex);
        }
      }
      std::ranges::sort(seconds);
      seconds.erase(std::unique(seconds.begin(), seconds.end()), seconds.end());
    }

    // The ships to try, in order: those found above, or every later ship once the first one has been moved.
    bool everyShip = moved[firstIndex];
    std::size_t nextSlot = 0;
    std::size_t nextEvery = firstIndex + 1;
    while (true)
    {
      std::size_t secondIndex = 0;
      if (everyShip)
      {
        if (nextEvery >= shipCount)
        {
          break;
        }
        secondIndex = nextEvery++;
      }
      else
      {
        if (nextSlot >= seconds.size())
        {
          break;
        }
        secondIndex = seconds[nextSlot++];
      }

      Ship& first = m_ships[firstIndex];
      Ship& second = m_ships[secondIndex];
      const Combatant firstStanding = standing[firstIndex];
      const Combatant secondStanding = standing[secondIndex];
      const Neuron::WorldRect firstBounds = boundsWorld[firstIndex];
      const Neuron::WorldRect secondBounds = boundsWorld[secondIndex];
      // Ships that can't damage each other pass through each other, and so do two players' Miners (ADR-031).
      if (!Neuron::Overlaps(firstBounds, secondBounds) || !CanDamage(firstStanding, secondStanding, m_zone) ||
          !CanDamage(secondStanding, firstStanding, m_zone) ||
          (first.shipClass == ShipClass::Miner && second.shipClass == ShipClass::Miner))
      {
        continue;
      }

      // The closing speed: the part of their relative velocity along the line between their centers, before the stop.
      const Neuron::WorldVector betweenWorld = second.flight.PositionWorld() - first.flight.PositionWorld();
      const float betweenTiles = Neuron::Length(betweenWorld);
      const Neuron::WorldVector lineWorld = betweenTiles > 0.0f ? betweenWorld * (1.0f / betweenTiles) : Neuron::WorldVector{1.0f, 0.0f};
      const float closingTilesPerSecond = Dot(first.flight.VelocityTilesPerSecond() - second.flight.VelocityTilesPerSecond(), lineWorld);

      // Pushed apart along the axis of least overlap until they just touch, each by half. A push a station blocks is
      // cut short there, and the two are still overlapping next tick.
      const float overlapXTiles = std::min(firstBounds.maxX, secondBounds.maxX) - std::max(firstBounds.minX, secondBounds.minX);
      const float overlapYTiles = std::min(firstBounds.maxY, secondBounds.maxY) - std::max(firstBounds.minY, secondBounds.minY);
      Neuron::WorldVector pushWorld;
      if (overlapXTiles < overlapYTiles)
      {
        pushWorld.x = (overlapXTiles / 2.0f + SEPARATION_MARGIN_TILES) * (betweenWorld.x < 0.0f ? -1.0f : 1.0f);
      }
      else
      {
        pushWorld.y = (overlapYTiles / 2.0f + SEPARATION_MARGIN_TILES) * (betweenWorld.y < 0.0f ? -1.0f : 1.0f);
      }
      first.flight.Displace(pushWorld * -1.0f, m_obstaclesWorld);
      second.flight.Displace(pushWorld, m_obstaclesWorld);
      markMoved(firstIndex);
      markMoved(secondIndex);
      if (!everyShip && moved[firstIndex])
      {
        everyShip = true;
        nextEvery = secondIndex + 1;
      }

      // Two that overlap but are already moving apart, because a station held one of them, are only separated: stopping
      // them as well would hold them together, every tick, until the overlap had gone.
      if (closingTilesPerSecond <= 0.0f)
      {
        continue;
      }
      first.flight.Stop();
      second.flight.Stop();
      ShipsCollided collision{
        0, first.id, second.id, (first.flight.PositionWorld() + second.flight.PositionWorld()) * 0.5f, HitKind::None, HitKind::None};
      if (closingTilesPerSecond >= RAM_MIN_CLOSING_TILES_PER_SECOND)
      {
        const float damage = RAM_DAMAGE_PER_TILE_PER_SECOND * closingTilesPerSecond;
        collision.firstHit = first.durability.TakeDamage(damage);
        collision.secondHit = second.durability.TakeDamage(damage);
      }
      m_events.collisions.push_back(collision);
    }
  }
}

void FlightServer::RemoveDestroyed()
{
  for (const Ship& ship : m_ships)
  {
    if (!ship.durability.IsDestroyed())
    {
      continue;
    }
    m_events.destroyed.push_back({0, ship.id, ship.flight.PositionWorld(), ship.flight.VelocityTilesPerSecond()});
    if (const auto pilot = std::ranges::find(m_pilots, ship.id, &Pilot::shipId); pilot != m_pilots.end())
    {
      pilot->shipId = 0;
      pilot->lostWorld = ship.flight.PositionWorld();
      pilot->returnTick = m_tick + RESPAWN_TICKS;
    }
    if (ship.shipClass == ShipClass::Miner)
    {
      // Its cargo is lost with it; its order is kept, and it comes back docked.
      for (Pilot& pilot : m_pilots)
      {
        const auto miner = std::ranges::find(pilot.miners, ship.id, &Miner::shipId);
        if (miner != pilot.miners.end())
        {
          miner->shipId = 0;
          miner->lostWorld = ship.flight.PositionWorld();
          miner->returnTick = m_tick + MINER_RESPAWN_TICKS;
          miner->work.Lose();
        }
      }
    }
    if (const auto drone = std::ranges::find(m_drones, ship.id, &Drone::shipId); drone != m_drones.end())
    {
      drone->shipId = 0;
      drone->returnTick = m_tick + DRONE_RESPAWN_TICKS;
      // Every player who struck it lately destroyed it, for their story, whoever struck last.
      for (const Strike& strike : ship.strikes)
      {
        const auto striker = std::ranges::find(m_pilots, strike.playerId, &Pilot::playerId);
        if (striker != m_pilots.end() && m_tick - strike.tick <= STORY_KILL_CREDIT_TICKS)
        {
          striker->story.NoteSentryDestroyed();
        }
      }
    }
  }
  std::erase_if(m_ships, [](const Ship& _ship) { return _ship.durability.IsDestroyed(); });
}

void FlightServer::ChooseOrder(Drone& _drone)
{
  const Ship& drone = ShipWithId(_drone.shipId);
  const Neuron::WorldVector droneWorld = drone.flight.PositionWorld();

  if (const auto* attack = std::get_if<AttackOrder>(&_drone.pilot.CurrentOrder()))
  {
    // It breaks off at the edge of a safe zone, where the target can no longer be hurt, as it does at the leash.
    const Ship* target = FindShip(attack->targetId);
    if (target != nullptr && !m_safeZones.InSafeZone(target->flight.PositionWorld()) &&
        DistanceToRouteTiles(target->flight.PositionWorld(), _drone.patrolWorld) <= DRONE_LEASH_TILES)
    {
      return;
    }
    // Back to the patrol, at the point nearest where the chase ended.
    _drone.pilot.SetOrder(PatrolOrder{_drone.patrolWorld, NearestPatrolPoint(_drone.patrolWorld, droneWorld)});
    return;
  }

  // On patrol: the nearest ship of another side within reach is attacked, unless it is already past the leash, which
  // would only turn the drone straight back.
  // A player inside a safe zone cannot be hurt, so CanDamage turns them down.
  const Combatant droneStanding = Standing(drone);
  const Ship* nearestEnemy = nullptr;
  float nearestTiles = DRONE_AGGRO_TILES;
  for (const Ship& ship : m_ships)
  {
    const float distanceTiles = Neuron::Length(ship.flight.PositionWorld() - droneWorld);
    if (CanDamage(droneStanding, Standing(ship), m_zone) && distanceTiles <= nearestTiles &&
        DistanceToRouteTiles(ship.flight.PositionWorld(), _drone.patrolWorld) <= DRONE_LEASH_TILES)
    {
      nearestEnemy = &ship;
      nearestTiles = distanceTiles;
    }
  }
  if (nearestEnemy != nullptr)
  {
    _drone.pilot.SetOrder(AttackOrder{nearestEnemy->id});
  }
}

const FlightServer::Pilot* FlightServer::FindPilot(const PlayerId& _playerId) const noexcept
{
  const auto pilot = std::ranges::find(m_pilots, _playerId, &Pilot::playerId);
  return pilot != m_pilots.end() ? &*pilot : nullptr;
}

// Ships are added with ever larger ids and never reordered, so they are sorted by id and found by halving: every Miner looks
// its ship up every tick, which a straight search would make grow with the square of the players.
FlightServer::Ship& FlightServer::ShipWithId(EntityId _id) noexcept
{
  // Only called for a ship known to be in the sector: a pilot's, a Miner's or a drone's, whose id is cleared when it leaves.
  return *std::ranges::lower_bound(m_ships, _id, {}, &Ship::id);
}

FlightServer::Ship* FlightServer::FindShip(EntityId _id) noexcept
{
  const auto ship = std::ranges::lower_bound(m_ships, _id, {}, &Ship::id);
  return ship != m_ships.end() && ship->id == _id ? &*ship : nullptr;
}

const FlightServer::Ship* FlightServer::FindShip(EntityId _id) const noexcept
{
  const auto ship = std::ranges::lower_bound(m_ships, _id, {}, &Ship::id);
  return ship != m_ships.end() && ship->id == _id ? &*ship : nullptr;
}

std::vector<EntityId> FlightServer::MinerShips(const PlayerId& _playerId) const
{
  std::vector<EntityId> ships;
  if (const Pilot* pilot = FindPilot(_playerId); pilot != nullptr)
  {
    for (const Miner& miner : pilot->miners)
    {
      if (miner.shipId != 0)
      {
        ships.push_back(miner.shipId);
      }
    }
  }
  return ships;
}

bool FlightServer::OrderMiner(const PlayerId& _playerId, EntityId _shipId, const Order& _order)
{
  const auto pilot = std::ranges::find(m_pilots, _playerId, &Pilot::playerId);
  if (_shipId == 0 || pilot == m_pilots.end())
  {
    return false;
  }
  // A Miner of this player's, in the sector: the player's Miners are their only ships of that class.
  const auto miner = std::ranges::find(pilot->miners, _shipId, &Miner::shipId);
  if (miner == pilot->miners.end())
  {
    return false;
  }
  const auto* mine = std::get_if<MineOrder>(&_order);
  if (mine != nullptr && m_belt.FindRock(mine->rockId) == nullptr)
  {
    return false;
  }
  if (!miner->work.SetOrder(_order))
  {
    return false;
  }
  if (mine != nullptr)
  {
    pilot->story.NoteMinerSent(static_cast<std::size_t>(miner - pilot->miners.begin()));
  }
  return true;
}

std::uint32_t FlightServer::StockpileOre(const PlayerId& _playerId) const
{
  if (const Pilot* pilot = FindPilot(_playerId); pilot != nullptr)
  {
    return pilot->stockpileOre;
  }
  const auto absent = m_absent.find(_playerId);
  return absent != m_absent.end() ? absent->second.stockpileOre : 0;
}

StoryStep FlightServer::StoryStepOf(const PlayerId& _playerId) const
{
  if (const Pilot* pilot = FindPilot(_playerId); pilot != nullptr)
  {
    return pilot->story.Step();
  }
  const auto absent = m_absent.find(_playerId);
  return absent != m_absent.end() ? absent->second.story.step : StoryStep::Done;
}

void FlightServer::RefreshCoverage()
{
  if (!m_coverageStale)
  {
    return;
  }
  m_coverage.clear();
  std::vector<std::pair<Faction, std::vector<Neuron::WorldVector>>> observersByFaction;
  for (const Ship& ship : m_ships)
  {
    auto side = std::ranges::find(observersByFaction, ship.combatant.faction, &std::pair<Faction, std::vector<Neuron::WorldVector>>::first);
    if (side == observersByFaction.end())
    {
      side = observersByFaction.insert(observersByFaction.end(), {ship.combatant.faction, {}});
    }
    side->second.push_back(ship.flight.PositionWorld());
  }
  for (const auto& [faction, observersWorld] : observersByFaction)
  {
    m_coverage.push_back({faction, SensorCoverage(observersWorld)});
  }
  m_coverageStale = false;
}

const SensorCoverage& FlightServer::CoverageOf(Faction _faction) const noexcept
{
  static const SensorCoverage NONE;
  const auto side = std::ranges::find(m_coverage, _faction, &FactionCoverage::faction);
  return side != m_coverage.end() ? side->coverage : NONE;
}

void FlightServer::PassOn()
{
  for (ShotFired& event : m_events.fired)
  {
    event.tick = m_tick;
  }
  for (ShotEnded& event : m_events.ended)
  {
    event.tick = m_tick;
  }
  for (ShipsCollided& event : m_events.collisions)
  {
    event.tick = m_tick;
  }
  for (ShipDestroyed& event : m_events.destroyed)
  {
    event.tick = m_tick;
  }
  for (ShipArrived& event : m_events.arrived)
  {
    event.tick = m_tick;
  }

  // Each event goes to every player whose side senses where it happened. A destruction is sensed from where the ship was
  // lost too, so a player sees their own ship go. A side senses from every ship of its faction, and a player with no ship from
  // the place theirs was lost as well.
  const SectorEvents& events = m_events;
  if (events.fired.empty() && events.ended.empty() && events.collisions.empty() && events.destroyed.empty() && events.arrived.empty())
  {
    return;
  }
  RefreshCoverage();

  // Whether each faction's ships sense each event, worked out once for the side and not for each of its players.
  struct FactionSenses
  {
    Faction faction = PLAYER_FACTION;
    std::vector<bool> fired, ended, collisions, destroyed, arrived;
  };
  std::vector<FactionSenses> senses;
  const auto firedWhere = [](const ShotFired& _event) { return _event.originWorld; };
  const auto endedWhere = [](const ShotEnded& _event) { return _event.positionWorld; };
  const auto collidedWhere = [](const ShipsCollided& _event) { return _event.positionWorld; };
  const auto destroyedWhere = [](const ShipDestroyed& _event) { return _event.positionWorld; };
  const auto arrivedWhere = [](const ShipArrived& _event) { return _event.positionWorld; };
  const auto sensedBy = [](const SensorCoverage& _coverage, const auto& _events, auto _where)
  {
    std::vector<bool> sensed;
    sensed.reserve(_events.size());
    for (const auto& event : _events)
    {
      sensed.push_back(_coverage.InRange(_where(event), SENSOR_RANGE_TILES));
    }
    return sensed;
  };
  for (Pilot& pilot : m_pilots)
  {
    auto side = std::ranges::find(senses, pilot.faction, &FactionSenses::faction);
    if (side == senses.end())
    {
      const SensorCoverage& coverage = CoverageOf(pilot.faction);
      side = senses.insert(senses.end(),
                           {pilot.faction, sensedBy(coverage, events.fired, firedWhere), sensedBy(coverage, events.ended, endedWhere),
                            sensedBy(coverage, events.collisions, collidedWhere), sensedBy(coverage, events.destroyed, destroyedWhere),
                            sensedBy(coverage, events.arrived, arrivedWhere)});
    }
    const std::span<const Neuron::WorldVector> lostObservers =
      pilot.shipId == 0 ? std::span(&pilot.lostWorld, 1) : std::span<const Neuron::WorldVector>();
    const auto pass = [lostObservers](const auto& _events, const std::vector<bool>& _sensedBySide, auto& _into, auto _where)
    {
      for (std::size_t index = 0; index < _events.size(); ++index)
      {
        if (_sensedBySide[index] || InSensorRange(_where(_events[index]), lostObservers, SENSOR_RANGE_TILES))
        {
          _into.push_back(_events[index]);
        }
      }
    };
    pass(events.fired, side->fired, pilot.events.fired, firedWhere);
    pass(events.ended, side->ended, pilot.events.ended, endedWhere);
    pass(events.collisions, side->collisions, pilot.events.collisions, collidedWhere);
    pass(events.destroyed, side->destroyed, pilot.events.destroyed, destroyedWhere);
    pass(events.arrived, side->arrived, pilot.events.arrived, arrivedWhere);
  }
  m_events = {};
}

void FlightServer::PassOnBelt()
{
  const BeltEvents events = m_belt.TakeEvents();
  if (events.entered.empty() && events.changed.empty() && events.gone.empty())
  {
    return;
  }
  for (Pilot& pilot : m_pilots)
  {
    Append(pilot.beltEvents.entered, events.entered);
    Append(pilot.beltEvents.changed, events.changed);
    Append(pilot.beltEvents.gone, events.gone);
  }
}

RockScene FlightServer::Rocks() const noexcept
{
  return {m_belt.Rocks(), m_tick};
}

void FlightServer::SendSnapshots()
{
  RefreshCoverage();

  // What a ship looks like to anyone who senses it, as it is sent, worked out once for the tick; and, for a ship a player owns,
  // what it looks like to that player, who is told it is theirs and, for a Miner, what it holds and what it is doing.
  std::vector<SensedShip> sensedShips;
  sensedShips.reserve(m_ships.size());
  for (const Ship& ship : m_ships)
  {
    SensedShip& sensed = sensedShips.emplace_back();
    sensed.id = ship.id;
    sensed.faction = ship.combatant.faction;
    sensed.shipClass = ship.shipClass;
    sensed.hullPercent = ship.durability.HullPercent();
    sensed.shieldPercent = ship.durability.ShieldPercent();
    sensed.positionWorld = ship.flight.PositionWorld();
    sensed.velocityTilesPerSecond = ship.flight.VelocityTilesPerSecond();
    sensed.facing = ship.flight.Facing();
    sensed.thrusting = ship.flight.IsThrusting();
  }
  std::vector<SensedShip> ownersView(sensedShips);
  // A Miner at its berth is sensed by its owner alone (ADR-031): every player's Miners dock at the same two berths, so sending
  // them to everyone cost more than all the rest of the snapshot.
  std::vector<bool> dockedMiner(m_ships.size(), false);
  const auto indexOf = [this](EntityId _id)
  { return static_cast<std::size_t>(std::ranges::lower_bound(m_ships, _id, {}, &Ship::id) - m_ships.begin()); };
  for (const Pilot& pilot : m_pilots)
  {
    for (const Miner& miner : pilot.miners)
    {
      if (miner.shipId != 0)
      {
        const std::size_t index = indexOf(miner.shipId);
        sensedShips[index].mining = miner.work.IsMining();
        ownersView[index].mining = miner.work.IsMining();
        ownersView[index].cargoOre = static_cast<std::uint8_t>(miner.work.CargoOre());
        ownersView[index].minerPhase = miner.work.Phase();
        dockedMiner[index] = miner.work.Phase() == MinerPhase::Docked;
      }
    }
  }
  std::vector<EncodedShip> records;
  std::vector<EncodedShip> ownerRecords; // only for ships a player owns; unused for the drones
  records.reserve(m_ships.size());
  ownerRecords.resize(m_ships.size());
  for (std::size_t index = 0; index < m_ships.size(); ++index)
  {
    records.push_back(EncodeShip(sensedShips[index]));
    if (!m_ships[index].combatant.playerId.IsNil())
    {
      ownersView[index].ownedByYou = true;
      ownerRecords[index] = EncodeShip(ownersView[index]);
    }
  }

  // The ships any player may sense: all but the docked Miners, which only their owner senses and which are sensed apart, per
  // player, below. Another player's docked Miner is never in what a player senses, and so is not "sensed before" when it
  // undocks: it appears once it is in range, as a ship coming into range does. The sensors decide on each ship by itself, so
  // a player's ships are the same as when every ship went through them and the docked Miners were dropped after (ADR-032).
  std::vector<SensorContact> contacts;
  contacts.reserve(m_ships.size());
  for (std::size_t index = 0; index < m_ships.size(); ++index)
  {
    if (!dockedMiner[index])
    {
      contacts.push_back({m_ships[index].id, m_ships[index].flight.PositionWorld()});
    }
  }

  // How near each of those ships is to each side's observers, worked out once for the side and not for each of its players.
  std::vector<std::pair<Faction, std::vector<SensorReach>>> reachByFaction;
  std::vector<SensorContact> ownDocked;
  std::vector<EncodedShip> ships;
  for (Pilot& pilot : m_pilots)
  {
    auto side = std::ranges::find(reachByFaction, pilot.faction, &std::pair<Faction, std::vector<SensorReach>>::first);
    if (side == reachByFaction.end())
    {
      side = reachByFaction.insert(reachByFaction.end(), {pilot.faction, ReachOfContacts(CoverageOf(pilot.faction), contacts)});
    }
    const std::span<const Neuron::WorldVector> lostObservers =
      pilot.shipId == 0 ? std::span(&pilot.lostWorld, 1) : std::span<const Neuron::WorldVector>();
    ownDocked.clear();
    for (const Miner& miner : pilot.miners)
    {
      if (miner.shipId != 0 && dockedMiner[indexOf(miner.shipId)])
      {
        ownDocked.push_back({miner.shipId, ShipWithId(miner.shipId).flight.PositionWorld()});
      }
    }
    std::ranges::sort(ownDocked, {}, &SensorContact::id);
    const std::vector<EntityId> sensedShown = UpdateSensed(pilot.sensed, contacts, side->second, lostObservers);
    const std::vector<EntityId> sensedDocked =
      ownDocked.empty() ? std::vector<EntityId>()
                        : UpdateSensed(pilot.sensed, ownDocked, ReachOfContacts(CoverageOf(pilot.faction), ownDocked), lostObservers);
    pilot.sensed.clear();
    std::ranges::merge(sensedShown, sensedDocked, std::back_inserter(pilot.sensed));

    SectorSnapshot snapshot;
    snapshot.tick = m_tick;
    snapshot.lastAppliedSequence = pilot.command.sequence;
    snapshot.ownShipId = pilot.shipId;
    if (pilot.shipId != 0)
    {
      const Ship& own = ShipWithId(pilot.shipId);
      snapshot.ownShip = own.flight.State();
      snapshot.ownLaserCooldownTicks = static_cast<std::uint8_t>(std::clamp(own.laserCooldownTicks, 0, 255));
    }
    else
    {
      // Nothing to fly: where it was lost, so the client's view can stay there.
      snapshot.ownShip.positionWorld = pilot.lostWorld;
    }
    // What the player senses is some of the ships, in their order, so one pass along them finds every record.
    ships.clear();
    std::size_t next = 0;
    for (const EntityId id : pilot.sensed)
    {
      while (m_ships[next].id != id)
      {
        ++next;
      }
      ships.push_back(m_ships[next].combatant.playerId == pilot.playerId ? ownerRecords[next] : records[next]);
      ++next;
    }
    snapshot.shotsFired = std::move(pilot.events.fired);
    snapshot.shotsEnded = std::move(pilot.events.ended);
    snapshot.collisions = std::move(pilot.events.collisions);
    snapshot.destroyed = std::move(pilot.events.destroyed);
    snapshot.arrived = std::move(pilot.events.arrived);
    pilot.events = {};
    // A player's first snapshot enters the whole belt as it is now, which already holds everything that happened to it.
    if (!pilot.beltSent)
    {
      snapshot.rocksEntered.reserve(m_belt.Rocks().size());
      for (const Rock& rock : m_belt.Rocks())
      {
        snapshot.rocksEntered.push_back({rock});
      }
      pilot.beltSent = true;
    }
    else
    {
      snapshot.rocksEntered = std::move(pilot.beltEvents.entered);
      snapshot.rocksChanged = std::move(pilot.beltEvents.changed);
      snapshot.rocksGone = std::move(pilot.beltEvents.gone);
    }
    pilot.beltEvents = {};
    // The player's own Miners in their order, each one's ship or, while it is destroyed, how long until it is back.
    snapshot.minerSlots.reserve(pilot.miners.size());
    for (const Miner& miner : pilot.miners)
    {
      const std::uint32_t waitTicks = miner.shipId == 0 && miner.returnTick > m_tick
                                        ? std::min(miner.returnTick - m_tick, static_cast<std::uint32_t>(MINER_RESPAWN_TICKS))
                                        : 0;
      snapshot.minerSlots.push_back({miner.shipId, static_cast<std::uint16_t>(waitTicks)});
    }
    // A send that fails is a connection that closed this tick; the next tick removes its pilot.
    static_cast<void>(m_connections.Send(pilot.connection, Encode(snapshot, ships)));
    // The stockpile follows the snapshot of the tick it rose in, and the first after the player's Hello.
    if (!pilot.stockpileSent)
    {
      static_cast<void>(m_connections.Send(pilot.connection, Encode(Stockpile{pilot.stockpileOre})));
      pilot.stockpileSent = true;
    }
    // So does the story's status, after the player's Hello and on the tick it changed: a step moved on, or the Starbase lit by
    // a delivery ahead of chapter 3.
    if (const StoryStatus status{pilot.story.Step(), pilot.story.StarbaseLit()}; pilot.storySent != status)
    {
      static_cast<void>(m_connections.Send(pilot.connection, Encode(status)));
      pilot.storySent = status;
    }
  }
}

void FlightServer::ReadCommands()
{
  // Nothing a connection sends after a malformed message counts, even within the same batch.
  std::vector<Neuron::ConnectionId> rejected;
  for (const Neuron::ReceivedMessage& message : m_connections.ReceiveAll())
  {
    if (std::ranges::find(rejected, message.connection) != rejected.end())
    {
      continue;
    }
    // A connection's first message is its Hello, and only that. Commands after it in the same batch find its pilot below.
    if (const auto pending = std::ranges::find(m_pending, message.connection, &PendingConnection::connection); pending != m_pending.end())
    {
      const PendingConnection waiting = *pending;
      m_pending.erase(pending);
      Hello hello;
      if (!Decode(message.bytes, hello) || !Admit(waiting, hello))
      {
        m_connections.Close(message.connection);
        rejected.push_back(message.connection);
      }
      continue;
    }
    const auto pilot = std::ranges::find(m_pilots, message.connection, &Pilot::connection);
    if (pilot == m_pilots.end())
    {
      continue;
    }
    // An order for one of the player's Miners takes effect in this tick, the one after it was sent. One the player may not give
    // is dropped and counted, not trusted: a client is never trusted with another player's ships (ADR-029).
    if (KindOf(message.bytes) == MessageKind::OrderRequest)
    {
      OrderRequest request;
      if (!Decode(message.bytes, request))
      {
        m_connections.Close(message.connection);
        rejected.push_back(message.connection);
      }
      else if (!OrderMiner(pilot->playerId, request.shipId, OrderOf(request.order)))
      {
        ++m_droppedOrders;
      }
      continue;
    }
    // The answer to the offer to skip: taken on Contact, and ignored on any other step, where the offer is no longer made.
    if (KindOf(message.bytes) == MessageKind::StoryRequest)
    {
      StoryRequest request;
      if (!Decode(message.bytes, request))
      {
        m_connections.Close(message.connection);
        rejected.push_back(message.connection);
      }
      else if (pilot->story.Choose(request.choice))
      {
        MarkNewcomer(*pilot);
      }
      continue;
    }
    // A second Hello is not a command, so it closes the connection like anything else malformed.
    ShipCommand command;
    if (!Decode(message.bytes, command))
    {
      m_connections.Close(message.connection);
      rejected.push_back(message.connection);
      continue;
    }
    pilot->queuedCommands.push_back(command);
    if (pilot->queuedCommands.size() > static_cast<std::size_t>(COMMAND_QUEUE_LIMIT))
    {
      pilot->queuedCommands.erase(pilot->queuedCommands.begin()); // too far behind: the oldest is the least worth applying
    }
  }
}

void FlightServer::RemoveDeparted()
{
  for (const Neuron::ConnectionId departed : m_connections.RemoveClosed())
  {
    std::erase_if(m_pending, [departed](const PendingConnection& _waiting) { return _waiting.connection == departed; });
    const auto pilot = std::ranges::find(m_pilots, departed, &Pilot::connection);
    if (pilot == m_pilots.end())
    {
      continue;
    }
    // The player is kept as they were, to take up again on their next Hello; their ships leave the sector meanwhile.
    m_absent.insert_or_assign(pilot->playerId, RecordOf(*pilot));
    std::erase_if(m_ships,
                  [&pilot](const Ship& _ship) {
                    return _ship.id == pilot->shipId || std::ranges::find(pilot->miners, _ship.id, &Miner::shipId) != pilot->miners.end();
                  });
    m_pilots.erase(pilot);
  }
}

ShipRecord FlightServer::RecordOf(const Ship& _ship) noexcept
{
  ShipRecord record;
  record.flight = _ship.flight.State();
  record.hull = _ship.durability.Hull();
  record.shield = _ship.durability.Shield();
  return record;
}

PlayerRecord FlightServer::RecordOf(const Pilot& _pilot) const
{
  PlayerRecord record{_pilot.playerId, _pilot.faction, _pilot.arrivalWorld, {}, _pilot.stockpileOre, {}, _pilot.story.Record()};
  if (_pilot.shipId != 0)
  {
    // Ships are added with ever larger ids and never reordered, so they are sorted by id.
    const auto ship = std::ranges::lower_bound(m_ships, _pilot.shipId, {}, &Ship::id);
    record.frigate = RecordOf(*ship);
  }
  else
  {
    record.frigate.flight.positionWorld = _pilot.lostWorld;
    record.frigate.destroyed = true;
    record.frigate.respawnTicks = _pilot.returnTick > m_tick ? _pilot.returnTick - m_tick : 0;
  }
  for (std::size_t index = 0; index < _pilot.miners.size(); ++index)
  {
    const Miner& miner = _pilot.miners[index];
    MinerRecord& kept = record.miners[index];
    if (miner.shipId != 0)
    {
      kept.ship = RecordOf(*std::ranges::lower_bound(m_ships, miner.shipId, {}, &Ship::id));
    }
    else
    {
      kept.ship.flight.positionWorld = miner.lostWorld;
      kept.ship.destroyed = true;
      kept.ship.respawnTicks = miner.returnTick > m_tick ? miner.returnTick - m_tick : 0;
    }
    kept.cargoOre = miner.work.CargoOre();
    kept.phase = miner.work.Phase();
    kept.orderRockId = miner.work.OrderRockId();
  }
  return record;
}

UniverseRecord FlightServer::Capture() const
{
  UniverseRecord universe;
  universe.tick = m_tick;
  universe.players.reserve(m_pilots.size() + m_absent.size());
  for (const Pilot& pilot : m_pilots)
  {
    universe.players.push_back(RecordOf(pilot));
  }
  for (const auto& [id, kept] : m_absent)
  {
    universe.players.push_back(kept);
  }
  std::ranges::sort(universe.players, {}, &PlayerRecord::id);

  universe.drones.reserve(m_drones.size());
  for (const Drone& drone : m_drones)
  {
    DroneRecord& record = universe.drones.emplace_back();
    if (drone.shipId != 0)
    {
      record.ship = RecordOf(*std::ranges::lower_bound(m_ships, drone.shipId, {}, &Ship::id));
    }
    else
    {
      // A drone keeps no wreck position: it comes back at the start of its route, so that is where it is kept.
      record.ship.flight.positionWorld = drone.patrolWorld.front();
      record.ship.destroyed = true;
      record.ship.respawnTicks = drone.returnTick > m_tick ? drone.returnTick - m_tick : 0;
    }
  }
  universe.belt = m_belt.Capture();
  return universe;
}

void FlightServer::Restore(const UniverseRecord& _universe)
{
  m_tick = _universe.tick;
  for (const PlayerRecord& player : _universe.players)
  {
    if (std::ranges::find(m_pilots, player.id, &Pilot::playerId) == m_pilots.end())
    {
      m_absent.insert_or_assign(player.id, player);
    }
  }
  const std::size_t restored = std::min(m_drones.size(), _universe.drones.size());
  for (std::size_t index = 0; index < restored; ++index)
  {
    RestoreDrone(m_drones[index], _universe.drones[index].ship);
  }

  // The belt's ticks are on the restored tick's clock, so it goes on from there. Whoever is connected is sent all of it again,
  // since what they were sent belongs to another belt.
  m_belt.Restore(_universe.belt);
  for (Pilot& pilot : m_pilots)
  {
    pilot.beltSent = false;
    pilot.beltEvents = {};
  }

  // The frames kept were on the old clock: every ship's history starts again where it stands.
  m_poses.Clear();
  for (const Ship& ship : m_ships)
  {
    m_poses.Appear(ship.id, PoseOf(ship.flight));
  }
}

void FlightServer::RestoreDrone(Drone& _drone, const ShipRecord& _kept)
{
  // The drone's fresh start is undone: its ship, and the arrival nobody has been sent yet.
  if (_drone.shipId != 0)
  {
    const EntityId freshId = _drone.shipId;
    std::erase_if(m_events.arrived, [freshId](const ShipArrived& _arrived) { return _arrived.shipId == freshId; });
    std::erase_if(m_ships, [freshId](const Ship& _ship) { return _ship.id == freshId; });
    _drone.shipId = 0;
  }
  if (_kept.destroyed)
  {
    _drone.returnTick = m_tick + std::min(_kept.respawnTicks, static_cast<std::uint32_t>(DRONE_RESPAWN_TICKS));
    return;
  }
  const EntityId shipId = m_nextEntityId++;
  Ship ship{shipId,
            {ENEMY_FACTION, NO_PLAYER},
            ShipClass::Destroyer,
            ShipFlight(_kept.flight, ShipHalfExtentTiles(ShipClass::Destroyer)),
            FullDurability(ShipClass::Destroyer),
            0,
            DRONE_LASER_COOLDOWN_TICKS,
            {}};
  ship.durability.Restore(_kept.hull, _kept.shield);
  PlaceShip(ship);
  _drone.shipId = shipId;
  _drone.pilot.SetOrder(PatrolOrder{_drone.patrolWorld, NearestPatrolPoint(_drone.patrolWorld, _kept.flight.positionWorld)});
  m_events.arrived.push_back({0, shipId, _kept.flight.positionWorld});
}

} // namespace Game
