// The client's end of the connection to the flight server (ADR-006).
#pragma once

#include "FlightProtocol.h"
#include "Transport.h"

#include <memory>
#include <variant>

namespace Game
{

/// Anything the server sends the client.
using ServerMessage = std::variant<ShipSnapshot, ShotSnapshot>;

/// Sends the pilot's commands and hands back the server's snapshots. It holds no game state of its own: what the ship
/// does is whatever the server says it did.
class FlightClient
{
public:
  explicit FlightClient(std::unique_ptr<Neuron::Transport> _transport) noexcept
    : m_transport(std::move(_transport))
  {
  }

  /// False once the connection is closed.
  [[nodiscard]] bool SendCommand(const ShipCommand& _command);

  /// The oldest message that has arrived. False when there is none. A malformed message from the server, or one a server
  /// does not send, closes the connection: the client has no way to know what else it got wrong.
  [[nodiscard]] bool Receive(ServerMessage& _outMessage);

  [[nodiscard]] bool IsConnected() const noexcept
  {
    return m_transport->IsOpen();
  }

private:
  std::unique_ptr<Neuron::Transport> m_transport;
};

} // namespace Game
