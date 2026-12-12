#include "pch.h"

#include "FlightServer.h"

#include "FlightProtocol.h"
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
  m_pilots.push_back({connection, ShipFlight(SHIP_START_WORLD, SHIP_START_FACING), std::nullopt});
  return connection;
}

void FlightServer::Tick()
{
  ReadCommands();
  RemoveDeparted();

  ++m_tick;
  for (Pilot& pilot : m_pilots)
  {
    // Ships do not collide with each other in the MVP: each flies the same field of stations alone.
    pilot.ship.Step(pilot.thrust, m_obstaclesWorld, FieldWorld());
    ShipSnapshot snapshot;
    snapshot.tick = m_tick;
    snapshot.positionWorld = pilot.ship.PositionWorld();
    snapshot.velocityTilesPerSecond = pilot.ship.VelocityTilesPerSecond();
    snapshot.facing = pilot.ship.Facing();
    snapshot.thrusting = pilot.ship.IsThrusting();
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
    pilot->thrust = command.thrust;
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
