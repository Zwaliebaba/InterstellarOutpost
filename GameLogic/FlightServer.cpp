#include "pch.h"

#include "FlightServer.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "OrderPilot.h"
#include "SensorRange.h"
#include "StationField.h"

#include <limits>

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

} // namespace

FlightServer::FlightServer(int _snapshotIntervalTicks)
  : m_snapshotIntervalTicks(std::max(1, _snapshotIntervalTicks))
{
  m_obstaclesWorld.reserve(STATION_PLACEMENTS.size());
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    m_obstaclesWorld.push_back(FootprintWorld(placement));
  }
}

Neuron::ConnectionId FlightServer::Connect(std::unique_ptr<Neuron::Transport> _transport)
{
  const Neuron::ConnectionId connection = m_connections.Add(std::move(_transport));
  const EntityId shipId = m_nextEntityId++;
  m_ships.push_back({shipId, PLAYER_FACTION, ShipClass::Frigate, ShipFlight(SHIP_START_WORLD, SHIP_START_FACING), 0, LASER_COOLDOWN_TICKS});
  Pilot pilot;
  pilot.connection = connection;
  pilot.shipId = shipId;
  m_pilots.push_back(std::move(pilot));
  return connection;
}

EntityId FlightServer::AddDrone(std::span<const Neuron::WorldVector> _patrolWorld)
{
  const EntityId shipId = m_nextEntityId++;
  const Neuron::WorldVector startWorld = _patrolWorld.empty() ? SHIP_START_WORLD : _patrolWorld.front();
  // It starts facing the second point, so it sets off on its patrol without first turning round.
  const Neuron::Direction facing =
    _patrolWorld.size() > 1 ? FacingToward(_patrolWorld[1] - _patrolWorld[0], SHIP_START_FACING) : SHIP_START_FACING;
  m_ships.push_back({shipId, ENEMY_FACTION, ShipClass::Destroyer, ShipFlight(startWorld, facing), 0, DRONE_LASER_COOLDOWN_TICKS});
  std::vector<Neuron::WorldVector> patrolWorld(_patrolWorld.begin(), _patrolWorld.end());
  m_drones.push_back({shipId, patrolWorld, OrderPilot(PatrolOrder{patrolWorld, 1})});
  return shipId;
}

void FlightServer::Tick()
{
  ReadCommands();
  RemoveDeparted();

  ++m_tick;
  // Shots already in flight move first, so a shot fired this tick is seen where it left the gun.
  m_shots.Step(m_obstaclesWorld);
  std::vector<ShotEnded> ended = m_shots.Ended();
  std::vector<ShotFired> fired;

  for (Pilot& pilot : m_pilots)
  {
    // One command a tick, in the order they were sent. With none waiting, the last one holds.
    if (!pilot.queuedCommands.empty())
    {
      pilot.command = pilot.queuedCommands.front();
      pilot.queuedCommands.erase(pilot.queuedCommands.begin());
    }
    Fly(ShipWithId(pilot.shipId), pilot.command, fired, ended);
  }

  // Each drone reads the sector as it stood at the start of the tick's flying, as its player opponents' commands did.
  std::vector<ShipCommand> droneCommands;
  droneCommands.reserve(m_drones.size());
  const ShipLookup findShip = [this](EntityId _id) -> std::optional<ShipSighting>
  {
    const Ship* ship = FindShip(_id);
    return ship != nullptr ? std::optional(ShipSighting{ship->flight.PositionWorld(), ship->flight.Facing()}) : std::nullopt;
  };
  for (Drone& drone : m_drones)
  {
    ChooseOrder(drone);
    droneCommands.push_back(drone.pilot.NextCommand(ShipWithId(drone.shipId).flight.State(), findShip));
  }
  for (std::size_t index = 0; index < m_drones.size(); ++index)
  {
    Fly(ShipWithId(m_drones[index].shipId), droneCommands[index], fired, ended);
  }

  for (ShotFired& shot : fired)
  {
    shot.tick = m_tick;
  }
  for (ShotEnded& shot : ended)
  {
    shot.tick = m_tick;
  }
  PassOn(fired, ended);

  if (m_tick % static_cast<std::uint32_t>(m_snapshotIntervalTicks) == 0)
  {
    SendSnapshots();
  }
}

void FlightServer::Fly(Ship& _ship, const ShipCommand& _command, std::vector<ShotFired>& _outFired, std::vector<ShotEnded>& _outEnded)
{
  // Ships do not collide with each other yet: each flies the same field of stations alone.
  _ship.flight.Step(_command.throttle, _command.turn, m_obstaclesWorld);

  _ship.laserCooldownTicks = std::max(0, _ship.laserCooldownTicks - 1);
  if (!_command.fire || _ship.laserCooldownTicks > 0)
  {
    return;
  }
  const Neuron::WorldVector shipWorld = _ship.flight.PositionWorld();
  const Neuron::Direction heading = _ship.flight.Facing();
  const std::size_t endedBefore = m_shots.Ended().size();
  const std::uint32_t shotId = m_shots.Fire(shipWorld, heading, m_obstaclesWorld);
  _outFired.push_back({0, shotId, _ship.id, _command.sequence, shipWorld + Neuron::DirectionVector(heading) * LASER_MUZZLE_TILES, heading});
  // A station inside the muzzle ends the shot in the tick it was fired.
  _outEnded.insert(_outEnded.end(), m_shots.Ended().begin() + static_cast<std::ptrdiff_t>(endedBefore), m_shots.Ended().end());
  _ship.laserCooldownTicks = _ship.laserIntervalTicks;
}

void FlightServer::ChooseOrder(Drone& _drone)
{
  const Ship& drone = ShipWithId(_drone.shipId);
  const Neuron::WorldVector droneWorld = drone.flight.PositionWorld();

  if (const auto* attack = std::get_if<AttackOrder>(&_drone.pilot.CurrentOrder()))
  {
    const Ship* target = FindShip(attack->targetId);
    if (target != nullptr && DistanceToRouteTiles(target->flight.PositionWorld(), _drone.patrolWorld) <= DRONE_LEASH_TILES)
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
  const Ship* nearestEnemy = nullptr;
  float nearestTiles = DRONE_AGGRO_TILES;
  for (const Ship& ship : m_ships)
  {
    const float distanceTiles = Neuron::Length(ship.flight.PositionWorld() - droneWorld);
    if (ship.faction != drone.faction && distanceTiles <= nearestTiles &&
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
  // Only called for a ship known to be in the sector: a pilot's or a drone's, which are added and removed with it.
  return *std::ranges::find(m_ships, _id, &Ship::id);
}

const FlightServer::Ship* FlightServer::FindShip(EntityId _id) const noexcept
{
  const auto ship = std::ranges::find(m_ships, _id, &Ship::id);
  return ship != m_ships.end() ? &*ship : nullptr;
}

std::vector<Neuron::WorldVector> FlightServer::ObserversWorld(Faction _faction) const
{
  std::vector<Neuron::WorldVector> observersWorld;
  for (const Ship& ship : m_ships)
  {
    if (ship.faction == _faction)
    {
      observersWorld.push_back(ship.flight.PositionWorld());
    }
  }
  return observersWorld;
}

void FlightServer::PassOn(std::span<const ShotFired> _fired, std::span<const ShotEnded> _ended)
{
  if (_fired.empty() && _ended.empty())
  {
    return;
  }
  for (Pilot& pilot : m_pilots)
  {
    const std::vector<Neuron::WorldVector> observersWorld = ObserversWorld(ShipWithId(pilot.shipId).faction);
    for (const ShotFired& shot : _fired)
    {
      if (InSensorRange(shot.originWorld, observersWorld, SENSOR_RANGE_TILES))
      {
        pilot.shotsFired.push_back(shot);
      }
    }
    for (const ShotEnded& shot : _ended)
    {
      if (InSensorRange(shot.positionWorld, observersWorld, SENSOR_RANGE_TILES))
      {
        pilot.shotsEnded.push_back(shot);
      }
    }
  }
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
    const Ship& own = ShipWithId(pilot.shipId);
    pilot.sensed = UpdateSensed(pilot.sensed, contacts, ObserversWorld(own.faction));

    WorldSnapshot snapshot;
    snapshot.tick = m_tick;
    snapshot.lastAppliedSequence = pilot.command.sequence;
    snapshot.ownShipId = own.id;
    snapshot.ownShip = own.flight.State();
    snapshot.ships.reserve(pilot.sensed.size());
    for (const EntityId id : pilot.sensed)
    {
      const Ship& ship = *std::ranges::find(m_ships, id, &Ship::id);
      SensedShip sensed;
      sensed.id = ship.id;
      sensed.faction = ship.faction;
      sensed.shipClass = ship.shipClass;
      sensed.positionWorld = ship.flight.PositionWorld();
      sensed.velocityTilesPerSecond = ship.flight.VelocityTilesPerSecond();
      sensed.facing = ship.flight.Facing();
      sensed.thrusting = ship.flight.IsThrusting();
      snapshot.ships.push_back(sensed);
    }
    snapshot.shotsFired = std::move(pilot.shotsFired);
    snapshot.shotsEnded = std::move(pilot.shotsEnded);
    pilot.shotsFired.clear();
    pilot.shotsEnded.clear();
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
    std::erase_if(m_ships, [shipId = pilot->shipId](const Ship& _ship) { return _ship.id == shipId; });
    m_pilots.erase(pilot);
  }
}

} // namespace Game
