// The certificate the server presents in the QUIC handshake, made when the server starts (ADR-019).
#pragma once

// The owner of the Windows macros comes first: msquic.h includes <windows.h>, and would define WIN32_LEAN_AND_MEAN itself.
#include "WindowsHeaders.h"

#include <msquic.h>

#include <cstddef>
#include <memory>
#include <span>
#include <string>

namespace Neuron
{

/// A self-signed certificate for "localhost", made fresh each time the server starts and never written anywhere. QUIC
/// always runs TLS 1.3, which needs one; no authority vouches for it, so a client trusts it only by comparing its DER
/// bytes with those handed over in the process (QuicClientTransport).
///
/// On Windows the private key is a 2048-bit RSA key persisted in the current user's key store under a fixed name, made
/// once and reused, because Schannel signs the handshake in another process (LSASS) and cannot reach a key that lives
/// only in this one. That is the approach MsQuic's own tests take; ADR-019 has the details.
class ServerCertificate
{
public:
  ServerCertificate() noexcept;
  ~ServerCertificate();
  ServerCertificate(const ServerCertificate&) = delete;
  ServerCertificate& operator=(const ServerCertificate&) = delete;
  ServerCertificate(ServerCertificate&&) = delete;
  ServerCertificate& operator=(ServerCertificate&&) = delete;

  /// Makes the certificate. False, with the reason in _outError, if it cannot.
  [[nodiscard]] bool Create(std::string& _outError);

  /// What MsQuic loads to present the certificate. Valid after a successful Create, for as long as this object lives.
  [[nodiscard]] const QUIC_CREDENTIAL_CONFIG& Credential() const noexcept;

  /// The certificate's DER bytes: what a client is handed to pin. Empty before Create.
  [[nodiscard]] std::span<const std::byte> Der() const noexcept;

private:
  struct State;
  std::unique_ptr<State> m_state;
};

} // namespace Neuron
