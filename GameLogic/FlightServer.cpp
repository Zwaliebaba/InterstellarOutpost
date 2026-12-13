#include "pch.h"

#include "FlightServer.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "OrderPilot.h"
#include "SensorRange.h"
#include "StationField.h"

#include <algorithm>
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

/// A little more than touching, so two ships just pushed apart are not still overlapping by float rounding.
constexpr float SEPARATION_MARGIN_TILES = 1.0e-3f;

/// What the ship's durability starts at, by class.
[[nodiscard]] Durability FullDurability(ShipClass _shipClass) noexcept
{
  return _shipClass == ShipClass::Destroyer ? Durability(DRONE_HULL, DRONE_SHIELD) : Durability(FRIGATE_HULL, FRIGATE_SHIELD);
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
  }
}

Neuron::ConnectionId FlightServer::Connect(std::unique_ptr<Neuron::Transport> _transport, Neuron::WorldVector _arrivalWorld,
                                           Faction _faction)
{
  const Neuron::ConnectionId connection = m_connections.Add(std::move(_transport));
  Pilot pilot;
  pilot.connection = connection;
  pilot.playerId = m_nextPlayerId++;
  pilot.arrivalWorld = _arrivalWorld;
  pilot.faction = _faction;
  ArriveFrigate(pilot);
  m_pilots.push_back(std::move(pilot));
  return connection;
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

EntityId FlightServer::ArriveFrigate(Pilot& _pilot)
{
  const EntityId shipId = m_nextEntityId++;
  m_ships.push_back({shipId,
                     {_pilot.faction, _pilot.playerId},
                     ShipClass::Frigate,
                     ShipFlight(_pilot.arrivalWorld, SHIP_START_FACING, ShipHalfExtentTiles(ShipClass::Frigate)),
                     FullDurability(ShipClass::Frigate),
                     0,
                     LASER_COOLDOWN_TICKS});
  _pilot.shipId = shipId;
  m_events.arrived.push_back({0, shipId, _pilot.arrivalWorld});
  return shipId;
}

EntityId FlightServer::ArriveDrone(Drone& _drone)
{
  // A returning drone is a new entity: whatever was attacking the old one has lost it.
  const EntityId shipId = m_nextEntityId++;
  const Neuron::WorldVector startWorld = _drone.patrolWorld.front();
  // It starts facing the second point, so it sets off on its patrol without first turning round.
  m_ships.push_back({shipId,
                     {ENEMY_FACTION, NO_PLAYER},
                     ShipClass::Destroyer,
                     ShipFlight(startWorld, RouteFacing(_drone.patrolWorld), ShipHalfExtentTiles(ShipClass::Destroyer)),
                     FullDurability(ShipClass::Destroyer),
                     0,
                     DRONE_LASER_COOLDOWN_TICKS});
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
  ReturnShips();

  // Shots already in flight move first, against the ships where they stand, so a shot fired this tick is seen where it
  // left the gun. A ship they destroy is gone before it can fly or fire.
  std::vector<ShotTarget> targets = ShotTargets();
  m_shots.Step({m_obstaclesWorld, targets, m_zone});
  std::vector<ShotEnded> ended = m_shots.Ended();
  StrikeShips(ended);
  Append(m_events.ended, ended);
  RemoveDestroyed();

  // Every ship's command is chosen from the sector as it stands now, and guns fire at ships where they stand now.
  targets = ShotTargets();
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
      Fly(ShipWithId(pilot.shipId), pilot.command, targets);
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
  for (std::size_t index = 0; index < m_drones.size(); ++index)
  {
    if (m_drones[index].shipId != 0)
    {
      Fly(ShipWithId(m_drones[index].shipId), droneCommands[index], targets);
    }
  }

  ResolveRams();
  for (Ship& ship : m_ships)
  {
    ship.durability.Tick(SHIELD_RECHARGE_PER_SECOND);
  }
  RemoveDestroyed();

  PassOn();
  if (m_tick % static_cast<std::uint32_t>(m_snapshotIntervalTicks) == 0)
  {
    SendSnapshots();
  }
}

void FlightServer::ReturnShips()
{
  for (Pilot& pilot : m_pilots)
  {
    if (pilot.shipId == 0 && pilot.returnTick <= m_tick)
    {
      ArriveFrigate(pilot);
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
    targets.push_back({ship.id, Standing(ship), ship.flight.BoundsWorld()});
  }
  return targets;
}

void FlightServer::StrikeShips(std::span<ShotEnded> _ended)
{
  for (ShotEnded& shot : _ended)
  {
    Ship* target = shot.targetId != 0 ? FindShip(shot.targetId) : nullptr;
    if (target != nullptr)
    {
      shot.reason = target->durability.TakeDamage(LASER_DAMAGE) == HitKind::Shield ? ShotEndReason::Shield : ShotEndReason::Hull;
    }
  }
}

void FlightServer::Fly(Ship& _ship, const ShipCommand& _command, std::span<const ShotTarget> _targets)
{
  _ship.flight.Step(_command.throttle, _command.turn, m_obstaclesWorld);

  _ship.laserCooldownTicks = std::max(0, _ship.laserCooldownTicks - 1);
  if (!_command.fire || _ship.laserCooldownTicks > 0)
  {
    return;
  }
  const Neuron::WorldVector shipWorld = _ship.flight.PositionWorld();
  const Neuron::Direction heading = _ship.flight.Facing();
  const std::size_t endedBefore = m_shots.Ended().size();
  // The shooter stands where it has just flown to, which _targets, taken before the tick's flying, may not show; the shot
  // is kept up to date as it flies (LaserShots::Step).
  const std::uint32_t shotId = m_shots.Fire(shipWorld, heading, {m_obstaclesWorld, _targets, m_zone}, _ship.id, Standing(_ship));
  m_events.fired.push_back(
    {0, shotId, _ship.id, _command.sequence, shipWorld + Neuron::DirectionVector(heading) * LASER_MUZZLE_TILES, heading});
  // A station or a ship inside the muzzle ends the shot in the tick it was fired.
  std::vector<ShotEnded> ended(m_shots.Ended().begin() + static_cast<std::ptrdiff_t>(endedBefore), m_shots.Ended().end());
  StrikeShips(ended);
  Append(m_events.ended, ended);
  _ship.laserCooldownTicks = _ship.laserIntervalTicks;
}

void FlightServer::ResolveRams()
{
  for (std::size_t firstIndex = 0; firstIndex < m_ships.size(); ++firstIndex)
  {
    for (std::size_t secondIndex = firstIndex + 1; secondIndex < m_ships.size(); ++secondIndex)
    {
      Ship& first = m_ships[firstIndex];
      Ship& second = m_ships[secondIndex];
      const Combatant firstStanding = Standing(first);
      const Combatant secondStanding = Standing(second);
      const Neuron::WorldRect firstBounds = first.flight.BoundsWorld();
      const Neuron::WorldRect secondBounds = second.flight.BoundsWorld();
      // Ships that can't damage each other pass through each other.
      if (!Neuron::Overlaps(firstBounds, secondBounds) || !CanDamage(firstStanding, secondStanding, m_zone) ||
          !CanDamage(secondStanding, firstStanding, m_zone))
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
    if (const auto drone = std::ranges::find(m_drones, ship.id, &Drone::shipId); drone != m_drones.end())
    {
      drone->shipId = 0;
      drone->returnTick = m_tick + DRONE_RESPAWN_TICKS;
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
    std::size_t nearest = 0;
    for (std::size_t index = 1; index < _drone.patrolWorld.size(); ++index)
    {
      if (Neuron::Length(_drone.patrolWorld[index] - droneWorld) < Neuron::Length(_drone.patrolWorld[nearest] - droneWorld))
      {
        nearest = index;
      }
    }
    _drone.pilot.SetOrder(PatrolOrder{_drone.patrolWorld, nearest});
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

FlightServer::Ship& FlightServer::ShipWithId(EntityId _id) noexcept
{
  // Only called for a ship known to be in the sector: a pilot's or a drone's, whose id is cleared when it leaves.
  return *std::ranges::find(m_ships, _id, &Ship::id);
}

FlightServer::Ship* FlightServer::FindShip(EntityId _id) noexcept
{
  const auto ship = std::ranges::find(m_ships, _id, &Ship::id);
  return ship != m_ships.end() ? &*ship : nullptr;
}

const FlightServer::Ship* FlightServer::FindShip(EntityId _id) const noexcept
{
  const auto ship = std::ranges::find(m_ships, _id, &Ship::id);
  return ship != m_ships.end() ? &*ship : nullptr;
}

std::vector<Neuron::WorldVector> FlightServer::ObserversWorld(const Pilot& _pilot) const
{
  std::vector<Neuron::WorldVector> observersWorld;
  for (const Ship& ship : m_ships)
  {
    if (ship.combatant.faction == _pilot.faction)
    {
      observersWorld.push_back(ship.flight.PositionWorld());
    }
  }
  if (_pilot.shipId == 0)
  {
    observersWorld.push_back(_pilot.lostWorld);
  }
  return observersWorld;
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
  // lost too, so a player sees their own ship go.
  for (Pilot& pilot : m_pilots)
  {
    const std::vector<Neuron::WorldVector> observersWorld = ObserversWorld(pilot);
    const auto sensed = [&observersWorld](Neuron::WorldVector _whereWorld)
    { return InSensorRange(_whereWorld, observersWorld, SENSOR_RANGE_TILES); };
    std::ranges::copy_if(m_events.fired, std::back_inserter(pilot.events.fired),
                         [&sensed](const ShotFired& _event) { return sensed(_event.originWorld); });
    std::ranges::copy_if(m_events.ended, std::back_inserter(pilot.events.ended),
                         [&sensed](const ShotEnded& _event) { return sensed(_event.positionWorld); });
    std::ranges::copy_if(m_events.collisions, std::back_inserter(pilot.events.collisions),
                         [&sensed](const ShipsCollided& _event) { return sensed(_event.positionWorld); });
    std::ranges::copy_if(m_events.destroyed, std::back_inserter(pilot.events.destroyed),
                         [&sensed](const ShipDestroyed& _event) { return sensed(_event.positionWorld); });
    std::ranges::copy_if(m_events.arrived, std::back_inserter(pilot.events.arrived),
                         [&sensed](const ShipArrived& _event) { return sensed(_event.positionWorld); });
  }
  m_events = {};
}

void FlightServer::SendSnapshots()
{
  std::vector<SensorContact> contacts;
  contacts.reserve(m_ships.size());
  for (const Ship& ship : m_ships)
  {
    contacts.push_back({ship.id, ship.flight.PositionWorld()});
  }

  for (Pilot& pilot : m_pilots)
  {
    pilot.sensed = UpdateSensed(pilot.sensed, contacts, ObserversWorld(pilot));

    WorldSnapshot snapshot;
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
    snapshot.ships.reserve(pilot.sensed.size());
    for (const EntityId id : pilot.sensed)
    {
      const Ship& ship = ShipWithId(id);
      SensedShip sensed;
      sensed.id = ship.id;
      sensed.faction = ship.combatant.faction;
      sensed.shipClass = ship.shipClass;
      sensed.hullPercent = ship.durability.HullPercent();
      sensed.shieldPercent = ship.durability.ShieldPercent();
      sensed.positionWorld = ship.flight.PositionWorld();
      sensed.velocityTilesPerSecond = ship.flight.VelocityTilesPerSecond();
      sensed.facing = ship.flight.Facing();
      sensed.thrusting = ship.flight.IsThrusting();
      snapshot.ships.push_back(sensed);
    }
    snapshot.shotsFired = std::move(pilot.events.fired);
    snapshot.shotsEnded = std::move(pilot.events.ended);
    snapshot.collisions = std::move(pilot.events.collisions);
    snapshot.destroyed = std::move(pilot.events.destroyed);
    snapshot.arrived = std::move(pilot.events.arrived);
    pilot.events = {};
    // A send that fails is a connection that closed this tick; the next tick removes its pilot.
    static_cast<void>(m_connections.Send(pilot.connection, Encode(snapshot)));
  }
}

void FlightServer::ReadCommands()
{
  // Nothing a connection sends after a malformed message counts, even within the same batch.
  std::vector<Neuron::ConnectionId> rejected;
  for (const Neuron::ReceivedMessage& message : m_connections.ReceiveAll())
  {
    const auto pilot = std::ranges::find(m_pilots, message.connection, &Pilot::connection);
    if (pilot == m_pilots.end() || std::ranges::find(rejected, message.connection) != rejected.end())
    {
      continue;
    }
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
    const auto pilot = std::ranges::find(m_pilots, departed, &Pilot::connection);
    if (pilot == m_pilots.end())
    {
      continue;
    }
    if (pilot->shipId != 0)
    {
      std::erase_if(m_ships, [shipId = pilot->shipId](const Ship& _ship) { return _ship.id == shipId; });
    }
    m_pilots.erase(pilot);
  }
}

} // namespace Game
