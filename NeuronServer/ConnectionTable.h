// The server's side of every client connection (ADR-006).
#pragma once

#include "Transport.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace Neuron
{

/// Names one connection for as long as the server holds it. Ids are not reused, so a stale id names nothing rather than a
/// newer client.
enum class ConnectionId : std::uint32_t
{
};

/// A message as it arrived, with the connection it came from.
struct ReceivedMessage
{
  ConnectionId connection;
  std::vector<std::byte> bytes;
};

/// Every connection the server holds, whatever carries it. The server polls this once a tick rather than being called
/// back, so a message is only ever handled between ticks, on the thread that runs the simulation.
class ConnectionTable
{
public:
  /// Takes a connection that is already open and returns the id it is known by from now on.
  ConnectionId Add(std::unique_ptr<Transport> _transport);

  /// Every message that has arrived on every connection: each connection's in the order they were sent, connections in
  /// the order they were added.
  [[nodiscard]] std::vector<ReceivedMessage> ReceiveAll();

  /// False if the connection is closed or the id names none.
  [[nodiscard]] bool Send(ConnectionId _connection, std::span<const std::byte> _message);

  /// Closes a connection from the server's side, as for a client that sent something malformed.
  void Close(ConnectionId _connection) noexcept;

  /// Forgets every connection that has closed, from either side, and returns their ids.
  [[nodiscard]] std::vector<ConnectionId> RemoveClosed();

  [[nodiscard]] std::size_t Count() const noexcept
  {
    return m_entries.size();
  }

private:
  struct Entry
  {
    ConnectionId id;
    std::unique_ptr<Transport> transport;
  };

  [[nodiscard]] Entry* Find(ConnectionId _connection) noexcept;

  std::vector<Entry> m_entries;
  std::uint32_t m_nextId = 1;
};

} // namespace Neuron
