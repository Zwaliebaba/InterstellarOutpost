// The client's end of the connection to the flight server (ADR-006).
#pragma once

#include "AsteroidBelt.h"
#include "FlightProtocol.h"
#include "PlayerId.h"
#include "Transport.h"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace Game
{

/// Sends the pilot's commands and hands back the server's snapshots. It keeps every command it has sent that the server
/// has not yet applied, which is what the client replays to predict its own ship (Design/MVP-Combat.md §5).
class FlightClient
{
public:
  explicit FlightClient(std::unique_ptr<Neuron::Transport> _transport) noexcept
    : m_transport(std::move(_transport))
  {
  }

  /// Says who the player is: the first thing to send, once, before any command (Design/MVP-Mining.md §2). The server
  /// closes a connection that sends anything else first. False once the connection is closed.
  [[nodiscard]] bool SendHello(const PlayerId& _playerId);

  /// Sends _command as the next in sequence, whatever its own sequence says: the first is 1. False once the connection is
  /// closed.
  [[nodiscard]] bool SendCommand(const ShipCommand& _command);

  /// The oldest snapshot that has arrived. False when there is none. A malformed message from the server, or one a server
  /// does not send, closes the connection: the client has no way to know what else it got wrong. The commands the
  /// snapshot says were applied are forgotten, and its rock records are applied to the belt (Rocks).
  [[nodiscard]] bool Receive(WorldSnapshot& _outSnapshot);

  /// Every command sent and not yet applied by the server, as of the last snapshot received, oldest first.
  [[nodiscard]] std::span<const ShipCommand> UnappliedCommands() const noexcept
  {
    return m_unapplied;
  }

  /// The belt as the snapshots received so far have it, every rock whatever the sensors reach (ADR-023).
  [[nodiscard]] std::span<const Rock> Rocks() const noexcept
  {
    return m_rocks;
  }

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
  std::vector<ShipCommand> m_unapplied;
  std::vector<Rock> m_rocks;
  std::uint32_t m_lastSequence = 0;
};

} // namespace Game
