#include "pch.h"

#include "FlightServer.h"

#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "StationField.h"

namespace Game
{

FlightServer::FlightServer()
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
  m_pilots.push_back({connection, ShipFlight(SHIP_START_WORLD, SHIP_START_FACING), ShipCommand{}, 0});
  return connection;
}

void FlightServer::Tick()
{
  ReadCommands();
  RemoveDeparted();

  ++m_tick;
  const Neuron::WorldRect fieldWorld = FieldWorld();
  // Shots already in flight move first, so a shot fired this tick is seen where it left the gun.
  m_shots.Step(m_obstaclesWorld, fieldWorld);

  std::vector<ShipSnapshot> ships;
  ships.reserve(m_pilots.size());
  for (Pilot& pilot : m_pilots)
  {
    // Ships do not collide with each other in the MVP: each flies the same field of stations alone.
    pilot.ship.Step(pilot.command.throttle, pilot.command.turn, m_obstaclesWorld, fieldWorld);

    ShipSnapshot snapshot;
    pilot.laserCooldownTicks = std::max(0, pilot.laserCooldownTicks - 1);
    if (pilot.command.fire && pilot.laserCooldownTicks == 0)
    {
      m_shots.Fire(pilot.ship.PositionWorld(), pilot.ship.Facing(), m_obstaclesWorld, fieldWorld);
      pilot.laserCooldownTicks = LASER_COOLDOWN_TICKS;
      snapshot.fired = true;
    }
    snapshot.tick = m_tick;
    snapshot.positionWorld = pilot.ship.PositionWorld();
    snapshot.velocityTilesPerSecond = pilot.ship.VelocityTilesPerSecond();
    snapshot.facing = pilot.ship.Facing();
    snapshot.thrusting = pilot.ship.IsThrusting();
    ships.push_back(snapshot);
  }

  // Every pilot sees every shot. Across a real network this is where interest management goes: only what is near.
  ShotSnapshot shots;
  shots.tick = m_tick;
  shots.shots = m_shots.Shots();
  shots.hitsWorld = m_shots.HitsWorld();
  const std::vector<std::byte> shotMessage = Encode(shots);
  for (std::size_t index = 0; index < m_pilots.size(); ++index)
  {
    // A send that fails is a connection that closed this tick; the next tick removes its pilot.
    static_cast<void>(m_connections.Send(m_pilots[index].connection, Encode(ships[index])));
    static_cast<void>(m_connections.Send(m_pilots[index].connection, shotMessage));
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
    pilot->command = command;
  }
}

void FlightServer::RemoveDeparted()
{
  for (const Neuron::ConnectionId departed : m_connections.RemoveClosed())
  {
    std::erase_if(m_pilots, [departed](const Pilot& _pilot) { return _pilot.connection == departed; });
  }
}

} // namespace Game
