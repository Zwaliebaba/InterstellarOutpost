#include "pch.h"

#include "QuicClientTransport.h"

#include <chrono>
#include <format>

namespace Neuron
{

namespace
{

// The server listens on the loopback interface only, over IPv4 (QuicListener).
constexpr char SERVER_ADDRESS[] = "127.0.0.1";

// Application error codes this end closes the connection with.
constexpr std::uint64_t CLOSE_NORMAL = 0;
constexpr std::uint64_t CLOSE_BROKEN_STREAM = 1; // the server broke the framing or flooded the client
constexpr std::uint64_t CLOSE_REFUSED = 2;       // the handshake ended without the pinned certificate

// MsQuic gives up on a handshake after its own idle timeout, 10 s by default. This bound only keeps a fault in MsQuic
// from hanging the game.
constexpr std::int64_t CONNECT_WAIT_MS = 20'000;

// On 127.0.0.1 the server answers a shutdown at once. The bound keeps a server that never answers from holding up the
// game; after it, the close ends the connection without waiting.
constexpr std::int64_t SHUTDOWN_WAIT_MS = 1'000;

// One frame on its way out. MsQuic owns it from StreamSend until it hands it back with QUIC_STREAM_EVENT_SEND_COMPLETE,
// which it does for every send it accepted, sent or canceled.
struct SendBuffer
{
  std::vector<std::byte> bytes;
  QUIC_BUFFER quicBuffer;
};

std::string StatusText(QUIC_STATUS _status)
{
  return std::format("0x{:08X}", static_cast<std::uint32_t>(_status));
}

// True only for a certificate whose DER bytes are exactly the pinned ones. No certificate, and an empty pin, match nothing.
bool MatchesPin(const QUIC_BUFFER* _presented, std::span<const std::byte> _pin) noexcept
{
  if (_presented == nullptr || _presented->Buffer == nullptr || _pin.empty() || _presented->Length != _pin.size())
  {
    return false;
  }
  return std::ranges::equal(std::span(reinterpret_cast<const std::byte*>(_presented->Buffer), _presented->Length), _pin);
}

} // namespace

std::unique_ptr<QuicClientTransport> QuicClientTransport::Connect(std::shared_ptr<const QuicApi> _api, std::uint16_t _port,
                                                                  std::vector<std::byte> _pinnedCertificate, std::string& _outError)
{
  const QUIC_API_TABLE& table = _api->Table();
  const HQUIC registration = _api->Registration();
  const HQUIC configuration = _api->m_configuration;
  // The constructor is private, so make_unique cannot reach it.
  std::unique_ptr<QuicClientTransport> transport(new QuicClientTransport(std::move(_api), std::move(_pinnedCertificate)));

  QUIC_STATUS status = table.ConnectionOpen(registration, OnConnectionEvent, transport.get(), &transport->m_connection);
  if (QUIC_FAILED(status))
  {
    transport->m_connection = nullptr;
    _outError = "The connection to the server could not be opened (" + StatusText(status) + ").";
    return nullptr;
  }
  status = table.ConnectionStart(transport->m_connection, configuration, QUIC_ADDRESS_FAMILY_INET, SERVER_ADDRESS, _port);
  if (QUIC_FAILED(status))
  {
    _outError = "The connection to the server could not be started (" + StatusText(status) + ").";
    return nullptr;
  }
  transport->m_started = true;

  {
    std::unique_lock lock(transport->m_stateMutex);
    const bool decided = transport->m_stateChanged.wait_for(lock, std::chrono::milliseconds(CONNECT_WAIT_MS),
                                                            [&state = *transport] { return state.m_connected || state.m_shutdownStarted; });
    if (!decided || !transport->m_connected)
    {
      if (transport->m_certificateRefused)
      {
        _outError = "The server did not present the certificate this client was given, so the connection was refused.";
      }
      else if (!decided)
      {
        _outError = "The server did not answer.";
      }
      else
      {
        _outError = "The connection to the server failed (" + StatusText(transport->m_shutdownStatus) + ").";
      }
      return nullptr;
    }
  }

  // Only now, with the server proven, is there a stream to send on. IMMEDIATE tells the server at once, so that it can
  // hand the connection to the game before the first message.
  status = table.StreamOpen(transport->m_connection, QUIC_STREAM_OPEN_FLAG_NONE, OnStreamEvent, transport.get(), &transport->m_stream);
  if (QUIC_FAILED(status))
  {
    transport->m_stream = nullptr;
    _outError = "The stream to the server could not be opened (" + StatusText(status) + ").";
    return nullptr;
  }
  status = table.StreamStart(transport->m_stream, QUIC_STREAM_START_FLAG_IMMEDIATE);
  if (QUIC_FAILED(status))
  {
    _outError = "The stream to the server could not be started (" + StatusText(status) + ").";
    return nullptr;
  }
  return transport;
}

QuicClientTransport::QuicClientTransport(std::shared_ptr<const QuicApi> _api, std::vector<std::byte> _pinnedCertificate) noexcept
  : m_api(std::move(_api)),
    m_pinnedCertificate(std::move(_pinnedCertificate))
{
}

QuicClientTransport::~QuicClientTransport()
{
  if (m_connection == nullptr)
  {
    return;
  }
  const QUIC_API_TABLE& table = m_api->Table();
  if (m_started)
  {
    table.ConnectionShutdown(m_connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, CLOSE_NORMAL);
    std::unique_lock lock(m_stateMutex);
    // A timeout falls through to the closes below, which end the connection silently.
    static_cast<void>(m_stateChanged.wait_for(lock, std::chrono::milliseconds(SHUTDOWN_WAIT_MS), [this] { return m_shutdownComplete; }));
  }
  // Each close returns once MsQuic has delivered its last callback for the handle; after both, none can reach this object.
  if (m_stream != nullptr)
  {
    table.StreamClose(m_stream);
  }
  table.ConnectionClose(m_connection);
}

bool QuicClientTransport::SendFrame(std::vector<std::byte> _frame)
{
  auto* buffer = new SendBuffer{std::move(_frame), {}};
  buffer->quicBuffer = {static_cast<std::uint32_t>(buffer->bytes.size()), reinterpret_cast<std::uint8_t*>(buffer->bytes.data())};
  if (QUIC_FAILED(m_api->Table().StreamSend(m_stream, &buffer->quicBuffer, 1, QUIC_SEND_FLAG_NONE, buffer)))
  {
    delete buffer; // refused, so MsQuic never took it
    return false;
  }
  return true;
}

void QuicClientTransport::CloseStream() noexcept
{
  m_api->Table().StreamShutdown(m_stream, QUIC_STREAM_SHUTDOWN_FLAG_GRACEFUL, CLOSE_NORMAL);
}

QUIC_STATUS QUIC_API QuicClientTransport::OnConnectionEvent(HQUIC _connection, void* _context, QUIC_CONNECTION_EVENT* _event) noexcept
{
  return static_cast<QuicClientTransport*>(_context)->HandleConnectionEvent(_connection, *_event);
}

QUIC_STATUS QUIC_API QuicClientTransport::OnStreamEvent(HQUIC, void* _context, QUIC_STREAM_EVENT* _event) noexcept
{
  return static_cast<QuicClientTransport*>(_context)->HandleStreamEvent(*_event);
}

QUIC_STATUS QuicClientTransport::HandleConnectionEvent(HQUIC _connection, QUIC_CONNECTION_EVENT& _event) noexcept
{
  switch (_event.Type)
  {
  case QUIC_CONNECTION_EVENT_PEER_CERTIFICATE_RECEIVED:
  {
    // The one place the server's certificate is judged. USE_PORTABLE_CERTIFICATES makes it a QUIC_BUFFER of DER bytes.
    const bool matches = MatchesPin(static_cast<const QUIC_BUFFER*>(_event.PEER_CERTIFICATE_RECEIVED.Certificate), m_pinnedCertificate);
    {
      const std::scoped_lock lock(m_stateMutex);
      m_certificateAccepted = matches;
      m_certificateRefused = !matches;
    }
    // A failure status fails the handshake with the TLS alert bad_certificate.
    return matches ? QUIC_STATUS_SUCCESS : QUIC_STATUS_BAD_CERTIFICATE;
  }
  case QUIC_CONNECTION_EVENT_CONNECTED:
  {
    bool accepted = false;
    {
      const std::scoped_lock lock(m_stateMutex);
      accepted = m_certificateAccepted;
      m_connected = accepted;
      m_certificateRefused = !accepted;
    }
    if (!accepted)
    {
      // Unreachable while MsQuic reports every certificate, but a handshake that ended without the comparison is refused
      // all the same, rather than trusted.
      m_api->Table().ConnectionShutdown(_connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, CLOSE_REFUSED);
    }
    m_stateChanged.notify_all();
    return QUIC_STATUS_SUCCESS;
  }
  case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT:
  case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER:
  case QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE:
  {
    OnStreamClosed();
    {
      const std::scoped_lock lock(m_stateMutex);
      m_shutdownStarted = true;
      if (_event.Type == QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT)
      {
        m_shutdownStatus = _event.SHUTDOWN_INITIATED_BY_TRANSPORT.Status;
      }
      m_shutdownComplete = m_shutdownComplete || _event.Type == QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE;
    }
    m_stateChanged.notify_all();
    return QUIC_STATUS_SUCCESS;
  }
  case QUIC_CONNECTION_EVENT_PEER_STREAM_STARTED:
    // The server has no reason to open a stream, and the settings give it none; refused, MsQuic closes it.
    return QUIC_STATUS_NOT_SUPPORTED;
  default:
    return QUIC_STATUS_SUCCESS;
  }
}

QUIC_STATUS QuicClientTransport::HandleStreamEvent(QUIC_STREAM_EVENT& _event) noexcept
{
  switch (_event.Type)
  {
  case QUIC_STREAM_EVENT_RECEIVE:
    for (const QUIC_BUFFER& buffer : std::span(_event.RECEIVE.Buffers, _event.RECEIVE.BufferCount))
    {
      if (!OnBytesReceived(std::span(reinterpret_cast<const std::byte*>(buffer.Buffer), buffer.Length)))
      {
        // The server broke the framing or flooded this end: nothing it sends after can be trusted.
        m_api->Table().ConnectionShutdown(m_connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, CLOSE_BROKEN_STREAM);
        break;
      }
    }
    return QUIC_STATUS_SUCCESS; // every byte was taken
  case QUIC_STREAM_EVENT_SEND_COMPLETE:
    delete static_cast<SendBuffer*>(_event.SEND_COMPLETE.ClientContext);
    return QUIC_STATUS_SUCCESS;
  case QUIC_STREAM_EVENT_START_COMPLETE:
    if (QUIC_FAILED(_event.START_COMPLETE.Status))
    {
      OnStreamClosed();
    }
    return QUIC_STATUS_SUCCESS;
  case QUIC_STREAM_EVENT_PEER_SEND_SHUTDOWN:
  case QUIC_STREAM_EVENT_PEER_SEND_ABORTED:
  case QUIC_STREAM_EVENT_PEER_RECEIVE_ABORTED:
  case QUIC_STREAM_EVENT_SHUTDOWN_COMPLETE:
    OnStreamClosed();
    return QUIC_STATUS_SUCCESS;
  default:
    return QUIC_STATUS_SUCCESS;
  }
}

} // namespace Neuron
