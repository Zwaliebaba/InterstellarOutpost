// The server's door: accepts QUIC connections on 127.0.0.1 and hands them to the game (Design/MVP-Network.md §3, ADR-019).
#pragma once

#include "QuicServerApi.h"
#include "Transport.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace Neuron
{

/// Listens on the loopback interface only, so no other machine can connect and Windows Firewall has nothing to ask.
/// Connections arrive on MsQuic's threads and wait here until the game takes them with Accept, between ticks, as
/// Transports. A connection is handed over once its client has completed the handshake and opened its stream; one that
/// fails or leaves before that never reaches the game.
///
/// Each accepted connection carries every message on the one bidirectional stream the client opened. Its lifetime rule
/// is the client's (QuicClientTransport): it owns its handles, and only its destructor closes them, after MsQuic has
/// finished with the connection, so destroying it while callbacks are in flight is safe.
class QuicListener
{
public:
  /// Starts listening on 127.0.0.1:_port, or on a port the system chooses if _port is 0. Null, with the reason in
  /// _outError, if the listener cannot start.
  [[nodiscard]] static std::unique_ptr<QuicListener> Start(std::shared_ptr<const QuicServerApi> _api, std::uint16_t _port,
                                                           std::string& _outError);

  /// Stops listening, then closes every connection the game has not taken.
  ~QuicListener();
  QuicListener(const QuicListener&) = delete;
  QuicListener& operator=(const QuicListener&) = delete;
  QuicListener(QuicListener&&) = delete;
  QuicListener& operator=(QuicListener&&) = delete;

  /// The port the listener is bound to, as the system chose it.
  [[nodiscard]] std::uint16_t Port() const noexcept
  {
    return m_port;
  }

  /// Takes the oldest connection that is ready for the game. False when there is none. Called on the game's thread; it
  /// also closes connections that ended before they were ready.
  [[nodiscard]] bool Accept(std::unique_ptr<Transport>& _outTransport);

private:
  class Connection;

  explicit QuicListener(std::shared_ptr<const QuicServerApi> _api) noexcept;

  // MsQuic's callback, on its threads: it passes the event to the listener named by _context.
  static QUIC_STATUS QUIC_API OnListenerEvent(HQUIC _listener, void* _context, QUIC_LISTENER_EVENT* _event) noexcept;
  [[nodiscard]] QUIC_STATUS HandleListenerEvent(QUIC_LISTENER_EVENT& _event) noexcept;

  std::shared_ptr<const QuicServerApi> m_api;
  HQUIC m_listener = nullptr; // owned; closed by the destructor
  std::uint16_t m_port = 0;

  std::mutex m_mutex; // never held while calling into MsQuic from the game's thread, nor while a connection is destroyed
  std::vector<std::unique_ptr<Connection>> m_pending; // guarded by m_mutex; oldest first
};

} // namespace Neuron
