// The authoritative flight simulation: the server that owns every ship (ADR-006).
#pragma once

#include "ConnectionTable.h"
#include "Direction.h"
#include "IsoProjection.h"
#include "ShipFlight.h"
#include "Transport.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace Game
{

/// Owns the world and every ship in it. Each connection flies one ship: the client sends commands, the server applies
/// the latest one each tick and answers with the ship as it now stands. Nothing here knows whether a connection is in
/// memory or on a network, or that a renderer exists.
class FlightServer
{
public:
  FlightServer();

  /// A new pilot: a ship at the start of the field, flown from this connection.
  Neuron::ConnectionId Connect(std::unique_ptr<Neuron::Transport> _transport);

  /// One simulation tick (FlightTuning.h): read every command that has arrived, step every ship, send each pilot a
  /// snapshot. A connection that sends something malformed is closed, and a closed connection's ship leaves the field.
  void Tick();

  [[nodiscard]] std::size_t ShipCount() const noexcept
  {
    return m_pilots.size();
  }

  [[nodiscard]] std::uint32_t CurrentTick() const noexcept
  {
    return m_tick;
  }

private:
  struct Pilot
  {
    Neuron::ConnectionId connection;
    ShipFlight ship;
    std::optional<Neuron::Direction> thrust; // the latest command, held until the next one arrives
  };

  void ReadCommands();
  void RemoveDeparted();

  Neuron::ConnectionTable m_connections;
  std::vector<Pilot> m_pilots;
  std::vector<Neuron::WorldRect> m_obstaclesWorld;
  std::uint32_t m_tick = 0;
};

} // namespace Game
