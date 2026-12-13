// MsQuic for the server: the library, a registration, the certificate and the configuration that presents it (ADR-019).
#pragma once

#include "ServerCertificate.h"

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace Neuron
{

/// The server's side of MsQuic, opened together and closed together: the library's function table, a registration, the
/// certificate the server presents, and the configuration every accepted connection is given. The listener and every
/// connection it accepted keep a share of this, because closing a registration waits for every connection in it: held
/// this way, the registration closes after the last connection, whatever order the game lets go of them in.
///
/// The client side has its own registration (QuicApi). The two sides of a process never share MsQuic objects, so that
/// either can leave the process without the other.
class QuicServerApi
{
public:
  /// Null, with the reason in _outError, if MsQuic cannot be opened or the certificate cannot be made.
  [[nodiscard]] static std::shared_ptr<QuicServerApi> Open(std::string& _outError);

  ~QuicServerApi();
  QuicServerApi(const QuicServerApi&) = delete;
  QuicServerApi& operator=(const QuicServerApi&) = delete;
  QuicServerApi(QuicServerApi&&) = delete;
  QuicServerApi& operator=(QuicServerApi&&) = delete;

  [[nodiscard]] const QUIC_API_TABLE& Table() const noexcept
  {
    return *m_table;
  }
  [[nodiscard]] HQUIC Registration() const noexcept
  {
    return m_registration;
  }
  [[nodiscard]] HQUIC Configuration() const noexcept
  {
    return m_configuration;
  }

  /// The protocol the server offers in the handshake, for the listener to name too.
  [[nodiscard]] static std::string_view Alpn() noexcept;

  /// The DER bytes of the certificate the server presents: what a client in this process is handed to pin.
  [[nodiscard]] std::span<const std::byte> CertificateDer() const noexcept
  {
    return m_certificate.Der();
  }

private:
  QuicServerApi() = default;

  ServerCertificate m_certificate; // outlives the configuration that presents it
  const QUIC_API_TABLE* m_table = nullptr;
  HQUIC m_registration = nullptr;
  HQUIC m_configuration = nullptr;
};

} // namespace Neuron
