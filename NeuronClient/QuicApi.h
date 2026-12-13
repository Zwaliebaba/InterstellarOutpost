// MsQuic for the client: the library, a registration and the configuration every client connection uses (ADR-019).
#pragma once

// The owner of the Windows macros comes first: msquic.h includes <windows.h>, and would define WIN32_LEAN_AND_MEAN itself.
#include "WindowsHeaders.h"

#include <msquic.h>

#include <memory>
#include <string>

namespace Neuron
{

/// The client's side of MsQuic, opened together and closed together: the library's function table, a registration, and
/// the configuration client connections start with. Each client connection keeps a share of this, because closing a
/// registration waits for every connection in it: held this way, the registration closes after the last connection,
/// whatever order the game lets go of them in.
///
/// The configuration leaves the server's certificate to the application, because the server's is self-signed and no
/// authority vouches for it. QuicClientTransport is the application: it accepts exactly the certificate it was given.
/// That is why the configuration is private to it, so that no connection can start with it and skip the comparison.
class QuicApi
{
public:
  /// Null, with the reason in _outError, if MsQuic cannot be opened.
  [[nodiscard]] static std::shared_ptr<QuicApi> Open(std::string& _outError);

  ~QuicApi();
  QuicApi(const QuicApi&) = delete;
  QuicApi& operator=(const QuicApi&) = delete;
  QuicApi(QuicApi&&) = delete;
  QuicApi& operator=(QuicApi&&) = delete;

  [[nodiscard]] const QUIC_API_TABLE& Table() const noexcept
  {
    return *m_table;
  }
  [[nodiscard]] HQUIC Registration() const noexcept
  {
    return m_registration;
  }

private:
  friend class QuicClientTransport;

  QuicApi() = default;

  const QUIC_API_TABLE* m_table = nullptr;
  HQUIC m_registration = nullptr;
  HQUIC m_configuration = nullptr;
};

} // namespace Neuron
