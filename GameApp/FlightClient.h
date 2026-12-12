// The client's end of the connection to the flight server (ADR-006).
#pragma once

#include "FlightProtocol.h"
#include "Transport.h"

#include <cstdint>
#include <memory>

namespace Game
{

/// Sends the pilot's commands and hands back the server's snapshots. It holds no game state of its own: what the ship
/// does is whatever the server says it did.
class FlightClient
{
public:
  explicit FlightClient(std::unique_ptr<Neuron::Transport> _transport) noexcept
    : m_transport(std::move(_transport))
  {
  }

  /// Sends _command as the next in sequence, whatever its own sequence says: the first is 1. False once the connection is
  /// closed.
  [[nodiscard]] bool SendCommand(const ShipCommand& _command);

  /// The oldest snapshot that has arrived. False when there is none. A malformed message from the server, or one a server
  /// does not send, closes the connection: the client has no way to know what else it got wrong.
  [[nodiscard]] bool Receive(WorldSnapshot& _outSnapshot);

  /// The sequence of the last command sent; 0 before the first.
  [[nodiscard]] std::uint32_t LastSequence() const noexcept
  {
    return m_lastSequence;
  }

  [[nodiscard]] bool IsConnected() const noexcept
  {
    return m_transport->IsOpen();
  }

private:
  std::unique_ptr<Neuron::Transport> m_transport;
  std::uint32_t m_lastSequence = 0;
};

} // namespace Game
