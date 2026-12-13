#include "pch.h"

#include "QuicListener.h"

#include "StreamTransport.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <format>

namespace Neuron
{

namespace
{

// Application error codes the server closes a connection with.
constexpr std::uint64_t CLOSE_NORMAL = 0;
constexpr std::uint64_t CLOSE_BROKEN_STREAM = 1; // the client broke the framing or flooded the server

// On 127.0.0.1 the client answers a shutdown at once. The bound keeps a client that never answers from holding up the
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

} // namespace

/// One client's connection, from the moment MsQuic offers it. The listener holds it until the client's stream starts,
/// then the game does. Owns its handles; only the destructor closes them, after MsQuic has finished with the connection.
class QuicListener::Connection final : public StreamTransport
{
public:
  explicit Connection(std::shared_ptr<const QuicServerApi> _api) noexcept
    : m_api(std::move(_api))
  {
  }

  ~Connection() override
  {
    if (m_connection == nullptr)
    {
      return; // never adopted, so MsQuic still owns the handle
    }
    const QUIC_API_TABLE& table = m_api->Table();
    table.ConnectionShutdown(m_connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, CLOSE_NORMAL);
    HQUIC stream = nullptr;
    {
      std::unique_lock lock(m_mutex);
      // A timeout falls through to the closes below, which end the connection silently.
      static_cast<void>(m_changed.wait_for(lock, std::chrono::milliseconds(SHUTDOWN_WAIT_MS), [this] { return m_shutdownComplete; }));
      m_closing = true; // a stream that starts from now on is refused rather than stored
      stream = std::exchange(m_stream, nullptr);
    }
    // Each close returns once MsQuic has delivered its last callback for the handle; after both, none can reach this.
    if (stream != nullptr)
    {
      table.StreamClose(stream);
    }
    table.ConnectionClose(m_connection);
  }

  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  Connection(Connection&&) = delete;
  Connection& operator=(Connection&&) = delete;

  /// Takes ownership of a connection MsQuic offered, and sets it up to complete the handshake. Called on MsQuic's thread,
  /// from the listener's callback.
  void Adopt(HQUIC _connection) noexcept
  {
    const QUIC_API_TABLE& table = m_api->Table();
    m_connection = _connection;
    table.SetCallbackHandler(_connection, reinterpret_cast<void*>(&Connection::OnConnectionEvent), this);
    if (QUIC_FAILED(table.ConnectionSetConfiguration(_connection, m_api->Configuration())))
    {
      // It is this object's now, so it is ended rather than refused; Accept closes it.
      table.ConnectionShutdown(_connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, CLOSE_NORMAL);
    }
  }

  /// The client has opened its stream: the connection can be handed to the game.
  [[nodiscard]] bool IsReady() const noexcept
  {
    return m_ready.load();
  }

  /// The connection has begun to shut down.
  [[nodiscard]] bool HasEnded() const noexcept
  {
    return m_ended.load();
  }

private:
  [[nodiscard]] HQUIC Stream() noexcept
  {
    const std::scoped_lock lock(m_mutex);
    return m_stream;
  }

  [[nodiscard]] bool SendFrame(std::vector<std::byte> _frame) override
  {
    // The stream is set before the connection is handed to the game, and only the destructor clears it.
    const HQUIC stream = Stream();
    if (stream == nullptr)
    {
      return false;
    }
    auto* buffer = new SendBuffer{std::move(_frame), {}};
    buffer->quicBuffer = {static_cast<std::uint32_t>(buffer->bytes.size()), reinterpret_cast<std::uint8_t*>(buffer->bytes.data())};
    if (QUIC_FAILED(m_api->Table().StreamSend(stream, &buffer->quicBuffer, 1, QUIC_SEND_FLAG_NONE, buffer)))
    {
      delete buffer; // refused, so MsQuic never took it
      return false;
    }
    return true;
  }

  void CloseStream() noexcept override
  {
    if (const HQUIC stream = Stream(); stream != nullptr)
    {
      m_api->Table().StreamShutdown(stream, QUIC_STREAM_SHUTDOWN_FLAG_GRACEFUL, CLOSE_NORMAL);
    }
  }

  static QUIC_STATUS QUIC_API OnConnectionEvent(HQUIC, void* _context, QUIC_CONNECTION_EVENT* _event) noexcept
  {
    return static_cast<Connection*>(_context)->HandleConnectionEvent(*_event);
  }

  static QUIC_STATUS QUIC_API OnStreamEvent(HQUIC, void* _context, QUIC_STREAM_EVENT* _event) noexcept
  {
    return static_cast<Connection*>(_context)->HandleStreamEvent(*_event);
  }

  [[nodiscard]] QUIC_STATUS HandleConnectionEvent(QUIC_CONNECTION_EVENT& _event) noexcept
  {
    switch (_event.Type)
    {
    case QUIC_CONNECTION_EVENT_PEER_STREAM_STARTED:
    {
      const HQUIC stream = _event.PEER_STREAM_STARTED.Stream;
      if ((_event.PEER_STREAM_STARTED.Flags & QUIC_STREAM_OPEN_FLAG_UNIDIRECTIONAL) != 0)
      {
        return QUIC_STATUS_NOT_SUPPORTED; // refused, MsQuic closes it; the settings allow none anyway
      }
      {
        const std::scoped_lock lock(m_mutex);
        if (m_stream != nullptr || m_closing)
        {
          return QUIC_STATUS_NOT_SUPPORTED;
        }
        m_api->Table().SetCallbackHandler(stream, reinterpret_cast<void*>(&Connection::OnStreamEvent), this);
        m_stream = stream;
      }
      m_ready.store(true);
      return QUIC_STATUS_SUCCESS;
    }
    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT:
    case QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER:
      OnStreamClosed();
      m_ended.store(true);
      return QUIC_STATUS_SUCCESS;
    case QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE:
      OnStreamClosed();
      m_ended.store(true);
      {
        const std::scoped_lock lock(m_mutex);
        m_shutdownComplete = true;
      }
      m_changed.notify_all();
      return QUIC_STATUS_SUCCESS;
    default:
      return QUIC_STATUS_SUCCESS;
    }
  }

  [[nodiscard]] QUIC_STATUS HandleStreamEvent(QUIC_STREAM_EVENT& _event) noexcept
  {
    switch (_event.Type)
    {
    case QUIC_STREAM_EVENT_RECEIVE:
      for (const QUIC_BUFFER& buffer : std::span(_event.RECEIVE.Buffers, _event.RECEIVE.BufferCount))
      {
        if (!OnBytesReceived(std::span(reinterpret_cast<const std::byte*>(buffer.Buffer), buffer.Length)))
        {
          // The client broke the framing or flooded the server: nothing it sends after can be trusted.
          m_api->Table().ConnectionShutdown(m_connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, CLOSE_BROKEN_STREAM);
          break;
        }
      }
      return QUIC_STATUS_SUCCESS; // every byte was taken
    case QUIC_STREAM_EVENT_SEND_COMPLETE:
      delete static_cast<SendBuffer*>(_event.SEND_COMPLETE.ClientContext);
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

  std::shared_ptr<const QuicServerApi> m_api;
  HQUIC m_connection = nullptr; // owned once adopted; set before MsQuic can call back, closed by the destructor only

  std::mutex m_mutex;
  std::condition_variable m_changed;
  HQUIC m_stream = nullptr;        // guarded by m_mutex; owned, set on MsQuic's thread when the client opens it
  bool m_closing = false;          // guarded by m_mutex: the destructor has begun
  bool m_shutdownComplete = false; // guarded by m_mutex: MsQuic has finished with the connection
  std::atomic<bool> m_ready = false;
  std::atomic<bool> m_ended = false;
};

std::unique_ptr<QuicListener> QuicListener::Start(std::shared_ptr<const QuicServerApi> _api, std::uint16_t _port, std::string& _outError)
{
  const QUIC_API_TABLE& table = _api->Table();
  const HQUIC registration = _api->Registration();
  // The constructor is private, so make_unique cannot reach it.
  std::unique_ptr<QuicListener> listener(new QuicListener(std::move(_api)));
  QUIC_STATUS status = table.ListenerOpen(registration, OnListenerEvent, listener.get(), &listener->m_listener);
  if (QUIC_FAILED(status))
  {
    listener->m_listener = nullptr;
    _outError = "The QUIC listener could not be opened (" + StatusText(status) + ").";
    return nullptr;
  }

  std::string alpn(QuicServerApi::Alpn()); // MsQuic takes a mutable pointer, though it only reads
  const QUIC_BUFFER alpnBuffer{static_cast<std::uint32_t>(alpn.size()), reinterpret_cast<std::uint8_t*>(alpn.data())};
  QUIC_ADDR address{};
  QuicAddrSetFamily(&address, QUIC_ADDRESS_FAMILY_INET);
  QuicAddrSetToLoopback(&address);
  QuicAddrSetPort(&address, _port);
  status = table.ListenerStart(listener->m_listener, &alpnBuffer, 1, &address);
  if (QUIC_FAILED(status))
  {
    _outError = "The QUIC listener could not start on 127.0.0.1:" + std::to_string(_port) + " (" + StatusText(status) + ").";
    return nullptr;
  }

  QUIC_ADDR bound{};
  std::uint32_t boundSize = sizeof(bound);
  status = table.GetParam(listener->m_listener, QUIC_PARAM_LISTENER_LOCAL_ADDRESS, &boundSize, &bound);
  if (QUIC_FAILED(status))
  {
    _outError = "The QUIC listener's port could not be read (" + StatusText(status) + ").";
    return nullptr;
  }
  listener->m_port = QuicAddrGetPort(&bound);
  return listener;
}

QuicListener::QuicListener(std::shared_ptr<const QuicServerApi> _api) noexcept
  : m_api(std::move(_api))
{
}

QuicListener::~QuicListener()
{
  if (m_listener != nullptr)
  {
    // Stops the listener and returns once its last callback has returned, so nothing is added to m_pending after this.
    m_api->Table().ListenerClose(m_listener);
  }
  std::vector<std::unique_ptr<Connection>> pending;
  {
    const std::scoped_lock lock(m_mutex);
    pending.swap(m_pending);
  }
  // Destroyed here, outside the lock: each waits for MsQuic to finish with its connection.
}

bool QuicListener::Accept(std::unique_ptr<Transport>& _outTransport)
{
  std::vector<std::unique_ptr<Connection>> ended;
  bool accepted = false;
  {
    const std::scoped_lock lock(m_mutex);
    for (auto entry = m_pending.begin(); entry != m_pending.end();)
    {
      if (!accepted && (*entry)->IsReady())
      {
        _outTransport = std::move(*entry);
        accepted = true;
        entry = m_pending.erase(entry);
      }
      else if (!(*entry)->IsReady() && (*entry)->HasEnded())
      {
        ended.push_back(std::move(*entry));
        entry = m_pending.erase(entry);
      }
      else
      {
        ++entry;
      }
    }
  }
  // The ended connections are destroyed here, outside the lock: each waits for MsQuic to finish with its connection,
  // and MsQuic's thread may be waiting for the lock to add a new one.
  return accepted;
}

QUIC_STATUS QUIC_API QuicListener::OnListenerEvent(HQUIC, void* _context, QUIC_LISTENER_EVENT* _event) noexcept
{
  return static_cast<QuicListener*>(_context)->HandleListenerEvent(*_event);
}

QUIC_STATUS QuicListener::HandleListenerEvent(QUIC_LISTENER_EVENT& _event) noexcept
{
  if (_event.Type != QUIC_LISTENER_EVENT_NEW_CONNECTION)
  {
    return QUIC_STATUS_SUCCESS;
  }
  try
  {
    auto connection = std::make_unique<Connection>(m_api);
    const std::scoped_lock lock(m_mutex);
    // If this throws, nothing has been adopted: the Connection goes, and the failure status below has MsQuic close the
    // connection it offered.
    m_pending.push_back(std::move(connection));
    m_pending.back()->Adopt(_event.NEW_CONNECTION.Connection);
  }
  catch (...)
  {
    return QUIC_STATUS_OUT_OF_MEMORY;
  }
  return QUIC_STATUS_SUCCESS;
}

} // namespace Neuron
