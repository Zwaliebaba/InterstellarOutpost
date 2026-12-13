#include "pch.h"

#include "ServerCertificate.h"

#include <wincrypt.h>
#include <ncrypt.h>

#include <format>
#include <vector>

namespace Neuron
{

namespace
{

// The name the key is kept under in the current user's key store. Made on the first start and reused by every start
// after, so the store holds one key for the game rather than one per run.
constexpr wchar_t KEY_NAME[] = L"InterstellarOutpost-LocalServer";
constexpr DWORD KEY_BITS = 2048;

constexpr wchar_t SUBJECT[] = L"CN=localhost";

// A fresh certificate is made at every start, so its validity only has to outlast one run. Five years, as MsQuic's own
// test certificates have, in the 100-nanosecond units of a FILETIME.
constexpr std::uint64_t VALIDITY_100NS = 5ULL * 365 * 24 * 60 * 60 * 10'000'000;

std::string StatusText(std::string_view _what, long _status)
{
  return std::format("{} failed (0x{:08X}).", _what, static_cast<std::uint32_t>(_status));
}

std::string LastErrorText(std::string_view _what)
{
  return StatusText(_what, static_cast<long>(HRESULT_FROM_WIN32(GetLastError())));
}

// An NCrypt provider or key handle, freed when it goes out of scope. Freeing a key's handle leaves the key in the store.
struct NCryptObject
{
  NCRYPT_HANDLE handle = 0;

  NCryptObject() = default;
  ~NCryptObject()
  {
    if (handle != 0)
    {
      NCryptFreeObject(handle);
    }
  }
  NCryptObject(const NCryptObject&) = delete;
  NCryptObject& operator=(const NCryptObject&) = delete;
  NCryptObject(NCryptObject&&) = delete;
  NCryptObject& operator=(NCryptObject&&) = delete;
};

// Opens the game's key, or makes it on the first start. A key made only part-way is deleted again rather than left behind.
SECURITY_STATUS OpenOrCreateKey(NCRYPT_PROV_HANDLE _provider, NCryptObject& _outKey)
{
  SECURITY_STATUS status = NCryptOpenKey(_provider, &_outKey.handle, KEY_NAME, 0, NCRYPT_SILENT_FLAG);
  if (status != NTE_BAD_KEYSET)
  {
    return status;
  }
  status = NCryptCreatePersistedKey(_provider, &_outKey.handle, NCRYPT_RSA_ALGORITHM, KEY_NAME, 0, 0);
  if (status == NTE_EXISTS)
  {
    // Another instance of the game made it in the meantime.
    return NCryptOpenKey(_provider, &_outKey.handle, KEY_NAME, 0, NCRYPT_SILENT_FLAG);
  }
  if (status != ERROR_SUCCESS)
  {
    return status;
  }
  DWORD bits = KEY_BITS;
  DWORD usage = NCRYPT_ALLOW_SIGNING_FLAG; // a TLS 1.3 server key only signs the handshake
  status = NCryptSetProperty(_outKey.handle, NCRYPT_LENGTH_PROPERTY, reinterpret_cast<PBYTE>(&bits), sizeof(bits), 0);
  if (status == ERROR_SUCCESS)
  {
    status = NCryptSetProperty(_outKey.handle, NCRYPT_KEY_USAGE_PROPERTY, reinterpret_cast<PBYTE>(&usage), sizeof(usage), 0);
  }
  if (status == ERROR_SUCCESS)
  {
    status = NCryptFinalizeKey(_outKey.handle, 0);
  }
  if (status != ERROR_SUCCESS)
  {
    NCryptDeleteKey(_outKey.handle, 0); // also frees the handle
    _outKey.handle = 0;
  }
  return status;
}

// Encodes one certificate structure as DER.
bool Encode(LPCSTR _structType, const void* _structInfo, std::vector<BYTE>& _outBytes)
{
  DWORD size = 0;
  if (!CryptEncodeObject(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, _structType, _structInfo, nullptr, &size))
  {
    return false;
  }
  _outBytes.resize(size);
  if (!CryptEncodeObject(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, _structType, _structInfo, _outBytes.data(), &size))
  {
    return false;
  }
  _outBytes.resize(size);
  return true;
}

} // namespace

struct ServerCertificate::State
{
  PCCERT_CONTEXT context = nullptr;
  std::vector<std::byte> der;
  QUIC_CREDENTIAL_CONFIG credential{};

  State() = default;
  ~State()
  {
    if (context != nullptr)
    {
      CertFreeCertificateContext(context);
    }
  }
  State(const State&) = delete;
  State& operator=(const State&) = delete;
  State(State&&) = delete;
  State& operator=(State&&) = delete;
};

ServerCertificate::ServerCertificate() noexcept = default;

ServerCertificate::~ServerCertificate() = default;

bool ServerCertificate::Create(std::string& _outError)
{
  auto state = std::make_unique<State>();

  NCryptObject provider;
  SECURITY_STATUS status = NCryptOpenStorageProvider(&provider.handle, MS_KEY_STORAGE_PROVIDER, 0);
  if (status != ERROR_SUCCESS)
  {
    _outError = StatusText("Opening the key storage provider", status);
    return false;
  }
  NCryptObject key;
  status = OpenOrCreateKey(provider.handle, key);
  if (status != ERROR_SUCCESS)
  {
    _outError = StatusText("Opening or making the server's key", status);
    return false;
  }

  DWORD subjectSize = 0;
  if (!CertStrToNameW(X509_ASN_ENCODING, SUBJECT, CERT_X500_NAME_STR, nullptr, nullptr, &subjectSize, nullptr))
  {
    _outError = LastErrorText("Encoding the certificate's subject");
    return false;
  }
  std::vector<BYTE> subject(subjectSize);
  if (!CertStrToNameW(X509_ASN_ENCODING, SUBJECT, CERT_X500_NAME_STR, nullptr, subject.data(), &subjectSize, nullptr))
  {
    _outError = LastErrorText("Encoding the certificate's subject");
    return false;
  }
  CERT_NAME_BLOB subjectBlob{subjectSize, subject.data()};

  // The extensions MsQuic's test certificates carry: for server authentication, a key that signs, and the name
  // localhost. The Windows structures take mutable strings, so each is copied into an array first.
  char serverAuthOid[] = szOID_PKIX_KP_SERVER_AUTH;
  LPSTR usages[] = {serverAuthOid};
  const CERT_ENHKEY_USAGE enhancedKeyUsage{1, usages};
  BYTE keyUsageBits = CERT_DIGITAL_SIGNATURE_KEY_USAGE;
  const CRYPT_BIT_BLOB keyUsage{1, &keyUsageBits, 0};
  wchar_t dnsName[] = L"localhost";
  CERT_ALT_NAME_ENTRY altName{};
  altName.dwAltNameChoice = CERT_ALT_NAME_DNS_NAME;
  altName.pwszDNSName = dnsName;
  const CERT_ALT_NAME_INFO altNames{1, &altName};

  std::vector<BYTE> enhancedKeyUsageBytes;
  std::vector<BYTE> keyUsageBytes;
  std::vector<BYTE> altNameBytes;
  if (!Encode(X509_ENHANCED_KEY_USAGE, &enhancedKeyUsage, enhancedKeyUsageBytes) || !Encode(X509_KEY_USAGE, &keyUsage, keyUsageBytes) ||
      !Encode(X509_ALTERNATE_NAME, &altNames, altNameBytes))
  {
    _outError = LastErrorText("Encoding the certificate's extensions");
    return false;
  }
  char enhancedKeyUsageOid[] = szOID_ENHANCED_KEY_USAGE;
  char keyUsageOid[] = szOID_KEY_USAGE;
  char altNameOid[] = szOID_SUBJECT_ALT_NAME2;
  CERT_EXTENSION extensionList[] = {
    {enhancedKeyUsageOid, FALSE, {static_cast<DWORD>(enhancedKeyUsageBytes.size()), enhancedKeyUsageBytes.data()}},
    {keyUsageOid, FALSE, {static_cast<DWORD>(keyUsageBytes.size()), keyUsageBytes.data()}},
    {altNameOid, FALSE, {static_cast<DWORD>(altNameBytes.size()), altNameBytes.data()}},
  };
  CERT_EXTENSIONS extensions{static_cast<DWORD>(std::size(extensionList)), extensionList};

  SYSTEMTIME start{};
  GetSystemTime(&start);
  FILETIME endTime{};
  SYSTEMTIME end{};
  if (!SystemTimeToFileTime(&start, &endTime))
  {
    _outError = LastErrorText("Working out the certificate's validity");
    return false;
  }
  ULARGE_INTEGER endTicks{};
  endTicks.LowPart = endTime.dwLowDateTime;
  endTicks.HighPart = endTime.dwHighDateTime;
  endTicks.QuadPart += VALIDITY_100NS;
  endTime.dwLowDateTime = endTicks.LowPart;
  endTime.dwHighDateTime = endTicks.HighPart;
  if (!FileTimeToSystemTime(&endTime, &end))
  {
    _outError = LastErrorText("Working out the certificate's validity");
    return false;
  }

  // The certificate names the key by its place in the store, not by this process's handle to it: that is what lets
  // Schannel, which signs in LSASS, open the key itself. The certificate stays in this process's memory.
  wchar_t keyName[std::size(KEY_NAME)];
  std::copy(std::begin(KEY_NAME), std::end(KEY_NAME), keyName);
  wchar_t providerName[] = MS_KEY_STORAGE_PROVIDER;
  CRYPT_KEY_PROV_INFO keyLocation{};
  keyLocation.pwszContainerName = keyName;
  keyLocation.pwszProvName = providerName;
  keyLocation.dwProvType = 0; // a CNG key storage provider
  keyLocation.dwFlags = NCRYPT_SILENT_FLAG;
  keyLocation.dwKeySpec = AT_KEYEXCHANGE;
  char signatureOid[] = szOID_RSA_SHA256RSA;
  CRYPT_ALGORITHM_IDENTIFIER signature{};
  signature.pszObjId = signatureOid;

  state->context = CertCreateSelfSignCertificate(key.handle, &subjectBlob, 0, &keyLocation, &signature, &start, &end, &extensions);
  if (state->context == nullptr)
  {
    _outError = LastErrorText("Making the server's certificate");
    return false;
  }

  const auto* encoded = reinterpret_cast<const std::byte*>(state->context->pbCertEncoded);
  state->der.assign(encoded, encoded + state->context->cbCertEncoded);
  state->credential.Type = QUIC_CREDENTIAL_TYPE_CERTIFICATE_CONTEXT;
  state->credential.Flags = QUIC_CREDENTIAL_FLAG_NONE;
  // MsQuic takes the context through a pointer to void and does not change it.
  state->credential.CertificateContext = const_cast<CERT_CONTEXT*>(state->context);
  m_state = std::move(state);
  return true;
}

const QUIC_CREDENTIAL_CONFIG& ServerCertificate::Credential() const noexcept
{
  static const QUIC_CREDENTIAL_CONFIG NO_CREDENTIAL{}; // which MsQuic refuses for a server
  return m_state != nullptr ? m_state->credential : NO_CREDENTIAL;
}

std::span<const std::byte> ServerCertificate::Der() const noexcept
{
  return m_state != nullptr ? std::span<const std::byte>(m_state->der) : std::span<const std::byte>();
}

} // namespace Neuron
