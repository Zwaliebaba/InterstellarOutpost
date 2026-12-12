#include "pch.h"

#include "FlightServer.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "SensorRange.h"
#include "StationField.h"

namespace Game
{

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
  m_ships.push_back({shipId, PLAYER_FACTION, ShipClass::Frigate, ShipFlight(SHIP_START_WORLD, SHIP_START_FACING), 0});
  Pilot pilot;
  pilot.connection = connection;
  pilot.shipId = shipId;
  m_pilots.push_back(std::move(pilot));
  return connection;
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
    Ship& ship = ShipOf(pilot);
    // Ships do not collide with each other yet: each flies the same field of stations alone.
    ship.flight.Step(pilot.command.throttle, pilot.command.turn, m_obstaclesWorld);

    ship.laserCooldownTicks = std::max(0, ship.laserCooldownTicks - 1);
    if (pilot.command.fire && ship.laserCooldownTicks == 0)
    {
      const Neuron::WorldVector shipWorld = ship.flight.PositionWorld();
      const Neuron::Direction heading = ship.flight.Facing();
      const std::size_t endedBefore = m_shots.Ended().size();
      const std::uint32_t shotId = m_shots.Fire(shipWorld, heading, m_obstaclesWorld);
      fired.push_back(
        {0, shotId, ship.id, pilot.command.sequence, shipWorld + Neuron::DirectionVector(heading) * LASER_MUZZLE_TILES, heading});
      // A station inside the muzzle ends the shot in the tick it was fired.
      ended.insert(ended.end(), m_shots.Ended().begin() + static_cast<std::ptrdiff_t>(endedBefore), m_shots.Ended().end());
      ship.laserCooldownTicks = LASER_COOLDOWN_TICKS;
    }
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

FlightServer::Ship& FlightServer::ShipOf(const Pilot& _pilot) noexcept
{
  // Every pilot has a ship: they are added and removed together.
  return *std::ranges::find(m_ships, _pilot.shipId, &Ship::id);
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
    const std::vector<Neuron::WorldVector> observersWorld = ObserversWorld(ShipOf(pilot).faction);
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
    const Ship& own = ShipOf(pilot);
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
