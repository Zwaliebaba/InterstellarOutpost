// The connection between a client and the server, whatever carries it (ADR-006).
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace Neuron
{

/// Carries whole messages between one client and the server, reliably and in order. LoopbackTransport carries them in
/// memory, for the server that runs inside the client today; an MsQuic stream will carry them between machines. Neither
/// side is told which it has, which is the point: the game code that talks through a Transport does not change when the
/// server moves out of the process.
class Transport
{
public:
  Transport() = default;
  virtual ~Transport() = default;
  Transport(const Transport&) = delete;
  Transport& operator=(const Transport&) = delete;
  Transport(Transport&&) = delete;
  Transport& operator=(Transport&&) = delete;

  /// Queues one message for the other end. False, and the message dropped, once the connection is closed.
  [[nodiscard]] virtual bool Send(std::span<const std::byte> _message) = 0;

  /// Takes the oldest message that has arrived. False when there is none. Messages that arrived before the connection
  /// closed are still delivered.
  [[nodiscard]] virtual bool Receive(std::vector<std::byte>& _outMessage) = 0;

  /// Closes both directions. The other end sees IsOpen() turn false.
  virtual void Close() noexcept = 0;

  [[nodiscard]] virtual bool IsOpen() const noexcept = 0;
};

} // namespace Neuron
