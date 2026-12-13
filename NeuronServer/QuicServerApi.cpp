#include "pch.h"

#include "QuicServerApi.h"

#include <format>

namespace Neuron
{

namespace
{

// The protocol named in the handshake, so that a build speaking another is refused there rather than misread later.
// QuicApi.cpp offers the same name for the client.
constexpr std::string_view ALPN = "interstellar-outpost/1";

// A connection that has heard nothing for this long is closed. The client uses the same figure.
constexpr std::uint64_t QUIC_IDLE_TIMEOUT_MS = 10'000;

// How often a quiet connection proves it is alive: well inside the idle timeout, so a lull in the game is not a disconnect.
constexpr std::uint32_t QUIC_KEEP_ALIVE_MS = 2'000;

// A client opens one bidirectional stream and nothing else (QuicListener). A second stream, or any unidirectional one,
// is then a protocol violation that MsQuic closes the connection for, before it reaches the game.
constexpr std::uint16_t CLIENT_BIDIRECTIONAL_STREAMS = 1;

std::string StatusText(QUIC_STATUS _status)
{
  return std::format("0x{:08X}", static_cast<std::uint32_t>(_status));
}

} // namespace

std::shared_ptr<QuicServerApi> QuicServerApi::Open(std::string& _outError)
{
  // The constructor is private, so make_shared cannot reach it.
  std::shared_ptr<QuicServerApi> api(new QuicServerApi());
  std::string certificateError;
  if (!api->m_certificate.Create(certificateError))
  {
    _outError = "The server's certificate could not be made. " + certificateError;
    return nullptr;
  }

  QUIC_STATUS status = MsQuicOpen2(&api->m_table);
  if (QUIC_FAILED(status))
  {
    api->m_table = nullptr;
    _outError = "MsQuic could not be opened (" + StatusText(status) + ").";
    return nullptr;
  }

  const QUIC_REGISTRATION_CONFIG registration{"InterstellarOutpost server", QUIC_EXECUTION_PROFILE_LOW_LATENCY};
  status = api->m_table->RegistrationOpen(&registration, &api->m_registration);
  if (QUIC_FAILED(status))
  {
    _outError = "The MsQuic server registration could not be opened (" + StatusText(status) + ").";
    return nullptr;
  }

  QUIC_SETTINGS settings{};
  settings.IdleTimeoutMs = QUIC_IDLE_TIMEOUT_MS;
  settings.IsSet.IdleTimeoutMs = 1;
  settings.KeepAliveIntervalMs = QUIC_KEEP_ALIVE_MS;
  settings.IsSet.KeepAliveIntervalMs = 1;
  settings.PeerBidiStreamCount = CLIENT_BIDIRECTIONAL_STREAMS;
  settings.IsSet.PeerBidiStreamCount = 1;
  std::string alpn(ALPN); // MsQuic takes a mutable pointer, though it only reads
  const QUIC_BUFFER alpnBuffer{static_cast<std::uint32_t>(alpn.size()), reinterpret_cast<std::uint8_t*>(alpn.data())};
  status =
    api->m_table->ConfigurationOpen(api->m_registration, &alpnBuffer, 1, &settings, sizeof(settings), nullptr, &api->m_configuration);
  if (QUIC_FAILED(status))
  {
    _outError = "The MsQuic server configuration could not be opened (" + StatusText(status) + ").";
    return nullptr;
  }
  status = api->m_table->ConfigurationLoadCredential(api->m_configuration, &api->m_certificate.Credential());
  if (QUIC_FAILED(status))
  {
    _outError = "MsQuic could not load the server's certificate (" + StatusText(status) + ").";
    return nullptr;
  }
  return api;
}

std::string_view QuicServerApi::Alpn() noexcept
{
  return ALPN;
}

QuicServerApi::~QuicServerApi()
{
  if (m_table == nullptr)
  {
    return;
  }
  if (m_configuration != nullptr)
  {
    m_table->ConfigurationClose(m_configuration);
  }
  if (m_registration != nullptr)
  {
    // Waits for every connection in the registration to close; each holds a share of this object, so there are none.
    m_table->RegistrationClose(m_registration);
  }
  MsQuicClose(m_table);
}

} // namespace Neuron
