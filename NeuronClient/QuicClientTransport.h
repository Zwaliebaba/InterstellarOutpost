// The client's end of the connection to the server, over QUIC on 127.0.0.1 (Design/MVP-Network.md §3, ADR-019).
#pragma once

#include "QuicApi.h"
#include "StreamTransport.h"

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace Neuron
{

/// A connection to the server on 127.0.0.1, carrying every message on one bidirectional stream that this end opens.
///
/// The server's certificate is pinned: the client is handed, in the process, the exact DER bytes of the certificate the
/// server made, and accepts the server only if it presents those bytes. A certificate that differs in any byte, no
/// certificate, or an empty pin refuses the connection during the handshake, before any message can be sent.
///
/// Threads. MsQuic calls back on its own threads; the callbacks touch only StreamTransport's queue and flags and the
/// connection state below, under its lock. Lifetime: this object owns the connection and stream handles, and only its
/// destructor closes them. It shuts the connection down, waits for MsQuic to say the shutdown is complete, and then
/// closes the stream and the connection. MsQuic delivers no callback after those closes return, so destroying the
/// transport while callbacks are in flight is safe: the destructor waits them out.
class QuicClientTransport final : public StreamTransport
{
public:
  /// Connects to the server listening on 127.0.0.1:_port and waits until the handshake ends, then opens the stream. Null,
  /// with the reason in _outError, if the server does not present exactly _pinnedCertificate or the connection fails.
  [[nodiscard]] static std::unique_ptr<QuicClientTransport> Connect(std::shared_ptr<const QuicApi> _api, std::uint16_t _port,
                                                                    std::vector<std::byte> _pinnedCertificate, std::string& _outError);

  ~QuicClientTransport() override;
  QuicClientTransport(const QuicClientTransport&) = delete;
  QuicClientTransport& operator=(const QuicClientTransport&) = delete;
  QuicClientTransport(QuicClientTransport&&) = delete;
  QuicClientTransport& operator=(QuicClientTransport&&) = delete;

private:
  QuicClientTransport(std::shared_ptr<const QuicApi> _api, std::vector<std::byte> _pinnedCertificate) noexcept;

  [[nodiscard]] bool SendFrame(std::vector<std::byte> _frame) override;
  void CloseStream() noexcept override;

  // MsQuic's callbacks, on its threads: they pass the event to the transport named by _context.
  static QUIC_STATUS QUIC_API OnConnectionEvent(HQUIC _connection, void* _context, QUIC_CONNECTION_EVENT* _event) noexcept;
  static QUIC_STATUS QUIC_API OnStreamEvent(HQUIC _stream, void* _context, QUIC_STREAM_EVENT* _event) noexcept;
  [[nodiscard]] QUIC_STATUS HandleConnectionEvent(HQUIC _connection, QUIC_CONNECTION_EVENT& _event) noexcept;
  [[nodiscard]] QUIC_STATUS HandleStreamEvent(QUIC_STREAM_EVENT& _event) noexcept;

  std::shared_ptr<const QuicApi> m_api;
  const std::vector<std::byte> m_pinnedCertificate; // read on MsQuic's thread; never changes
  HQUIC m_connection = nullptr;                     // owned; closed by the destructor and nowhere else
  HQUIC m_stream = nullptr;                         // owned; likewise. Set and used on the game's thread only
  bool m_started = false;                           // the connection was started, so MsQuic will report its shutdown

  std::mutex m_stateMutex;
  std::condition_variable m_stateChanged;
  bool m_certificateAccepted = false;                 // guarded by m_stateMutex: the server presented the pinned certificate
  bool m_certificateRefused = false;                  // guarded by m_stateMutex
  bool m_connected = false;                           // guarded by m_stateMutex: the handshake ended, with the pinned certificate
  bool m_shutdownStarted = false;                     // guarded by m_stateMutex: either end or the transport began the shutdown
  bool m_shutdownComplete = false;                    // guarded by m_stateMutex: MsQuic has finished with the connection
  QUIC_STATUS m_shutdownStatus = QUIC_STATUS_SUCCESS; // guarded by m_stateMutex: why the transport shut it down, if it did
};

} // namespace Neuron
