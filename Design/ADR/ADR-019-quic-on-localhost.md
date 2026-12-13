# ADR-019 — The game over QUIC on localhost, with the server's certificate pinned

**Status:** accepted, 2026-12-13. Builds MVP-Network §3 and changes five of its details, each named below where it differs from §3. Settles two of ADR-005's "Left open" items: linking, and clang-tidy and package headers.

## Context

MVP-Network §3 proposed carrying the game over MsQuic between a listener and a client in the same process, on 127.0.0.1, so that the stack the out-of-process server will use is the one the game already runs on. It left open whether Schannel accepts a key that exists only in the game's process, and it described the pin, the closing and the play build in terms this build had to make concrete.

What the build relies on was read from MsQuic 2.6.5's source and documentation, not assumed:

- Returning a failure status from `QUIC_CONNECTION_EVENT_PEER_CERTIFICATE_RECEIVED` fails the handshake with the TLS alert `bad_certificate` (`connection.c`, `tls_schannel.c`). With `USE_PORTABLE_CERTIFICATES` the certificate arrives as a `QUIC_BUFFER` of DER bytes.
- Every `StreamSend` MsQuic accepts is answered by exactly one `SEND_COMPLETE`, including when the stream is cancelled or shut down (`stream_send.c`). Returning a failure from `PEER_STREAM_STARTED` closes that stream.
- `ConnectionClose`, `StreamClose` and `ListenerClose`, called from an application thread, block until MsQuic has finished with the handle, and no callback arrives after they return.
- MsQuic's own self-signed certificates (`selfsign_capi.c`) use an RSA key persisted in the user's key store under a fixed name, opened if it is there and made if not, because Schannel signs the handshake in LSASS and cannot reach a key that lives only in the calling process. The certificate is added to a store only so that MsQuic's tests can find it again; the in-memory context is what MsQuic loads.

## Decision

**Framing, in `NeuronCore`.** `MessageFramer` writes a 4-byte little-endian length and then the message, and reads frames back from bytes in chunks of any size, one byte at a time included. `MAX_MESSAGE_BYTES` is 65 536 and is inclusive. An empty message is legal, as it is on the loopback. A length over the limit is an error that sticks: nothing after it is read, and the messages completed before it are still handed out. `StreamTransport` is the `Transport` built on it, for any stream:

- `Send` frames the message and hands the frame to the stream. A message over the limit is not sent; the transport closes instead and `Send` returns false.
- Bytes arrive on another thread through `OnBytesReceived`. Whole messages are queued under a mutex, and `Receive` takes them on the game's thread.
- A framing error, the peer finishing or aborting its side, or the connection ending closes the transport. `IsOpen` reads an atomic.
- A peer that sends faster than the game takes messages is cut off when 8 MiB of messages wait unread (`MAX_QUEUED_BYTES`), 128 messages of the largest size. Snapshots arrive at the tick rate and are taken every tick, so only a broken or hostile peer gets near it.

**One bidirectional stream per connection**, opened by the client once the handshake has finished. The server allows its peer one bidirectional stream (`PeerBidiStreamCount = 1`) and refuses a unidirectional one, a second one, or one that arrives while the connection is closing. The client refuses any stream the server starts.

**The server's certificate** is made fresh at every start, in memory, and never written to a file or a certificate store. It follows `selfsign_capi.c`:

- The key is a 2048-bit RSA key persisted in the current user's key store under the name `InterstellarOutpost-LocalServer`, opened if it is there and made on the first start. A key made only part-way is deleted again. This was the §3 fallback; it is taken from the start because MsQuic's own code shows it is what Schannel needs. Unlike MsQuic's test key, it can sign and nothing else, and it cannot be exported.
- The certificate is for `CN=localhost`, with the subject alternative name `localhost`, extended key usage server authentication, key usage digital signature, signed SHA-256 with RSA, valid for five years. It names its key by provider and container name (`CRYPT_KEY_PROV_INFO`), which is what lets Schannel open the key in LSASS.

**The pin is the whole certificate.** The client is handed the certificate's DER bytes in the process, and in `PEER_CERTIFICATE_RECEIVED` compares what the server presents with them byte for byte. A difference in any byte, a different length, no certificate, or an empty pin returns `QUIC_STATUS_BAD_CERTIFICATE`, which fails the handshake before any message can be sent. §3 proposed a SHA-256 hash; the whole bytes are already in the process, so a hash would only add code. As a second line, a connection that reports itself connected without having accepted the certificate is shut down. The client's credential is `CLIENT | NO_CERTIFICATE_VALIDATION | INDICATE_CERTIFICATE_RECEIVED | USE_PORTABLE_CERTIFICATES`. The MsQuic configuration that carries it is private to `QuicApi`, and only `QuicClientTransport`, which always installs the comparison, can start a connection with it.

**Threads and lifetime.** MsQuic calls back on its own threads. The callbacks touch only `StreamTransport`'s queue and flags and each connection's own state, under its lock, and no MsQuic function is called while that lock is held. A send buffer is allocated per frame and freed at its `SEND_COMPLETE`. Each transport owns its handles, and only its destructor closes them: it shuts the connection down, waits up to a second for `SHUTDOWN_COMPLETE`, then closes the stream and the connection. MsQuic's registration and configurations are held by `shared_ptr` from every transport and listener, so they close after the last connection.

**Closing.** `Close` finishes the stream gracefully, so what was sent before it still arrives; the self-check tests that. `IsOpen` turns false as soon as either end starts the shutdown: the peer finishing its side of the stream, or MsQuic reporting a shutdown started by the transport or the peer. §3 said `SHUTDOWN_COMPLETE`; the earlier signal is the one the game needs, and the messages that arrived before it are still delivered.

**The listener** binds 127.0.0.1 on a port the system chooses. Connections arrive on MsQuic's threads and wait until the game calls `Accept` between ticks. A connection is handed over only once its handshake has finished and its client has opened the stream; one that fails or leaves before that is closed by the next `Accept` and never reaches the game.

**The play build** connects its one client to the listener over QUIC with the pin, and wraps both ends in `DelayedTransport`, so F8 delays each way, as it did over the loopback. §3 named the client's end only, which would have delayed one way. Each server end joins `FlightServer` as the listener accepts it, with the delay F8 has set; F8 reaches the server's ends through `weak_ptr`, because `FlightServer` frees a connection once it closes. The loopback is no longer in the play build.

**`InterstellarOutpost.exe --quic-check`** runs the connection end to end without a window: a listener and clients in the one process over 127.0.0.1. It checks a round trip each way; a burst of 1000 messages each way, from empty to the largest, arriving complete and in order; a pin one bit different and an empty pin both refused, and neither reaching the server's game; closing either end, and destroying either end, closing the other; what was sent before a close still arriving; and a message over the limit not sent and closing both ends. It prints one line per check and exits 0 only if all pass. Its standard output is whatever the caller redirected, or else the console it was started from. CI runs it after the tests, as a blocking step that waits for the process and prints its output.

**Linking (ADR-005, "Left open").** MsQuic's `.targets` adds its include folder, adds `msquic.lib` to the link of a project that links, and copies `msquic.dll` into `$(TargetDir)` after the build. Every project here builds into the same `x64\<Configuration>`. The executable now imports MsQuic, so it links the import library and finds the DLL beside it. It also links `ncrypt.lib` and `crypt32.lib` for the certificate. No test DLL calls MsQuic, so none imports it; §3 expected the test DLLs that exercise QUIC to need the DLL, and the self-check in the executable exercises it instead. A static library's import is still needed, for the include folder.

**clang-tidy and package headers (ADR-005, "Left open").** `Build/RunClangTidy.py` adds the `include` folder beside each package's `.targets`, where one exists, as a system directory. That is MsQuic's; the other two packages have none there and add nothing.

### Figures

Measured with the self-check's own timings over 30 consecutive runs, all passing, on Linux in the development container, with the scratch build described under "Left open": the OpenSSL build of libmsquic 2.6.5 and a certificate from PEM files. Medians, with the range in brackets: a connection, handshake included, 4.9 ms (4.0 to 11.9); a burst of 1000 messages, one of them 65 536 bytes, 6.8 ms to the server (4.1 to 11.7) and 4.8 ms to the client (3.9 to 12.6); a close seen by the other end in 1.1 ms (1.0 to 1.2), which is the check's 1 ms polling interval; destroying a transport, its wait for MsQuic included, 0.3 ms (0.1 to 0.6). These are not Windows figures: Schannel, the persisted key and the Windows network stack are different code, and the first Windows figures will be in the CI log of the step that runs the check.

## What this forecloses

- **Snapshots on datagrams, and head-of-line blocking.** Every message goes on one reliable, ordered stream, as `Transport` promises. A lost packet would stall every later message; on 127.0.0.1 none is lost. ADR-010 left datagrams to the out-of-process split.
- **A certificate an authority vouches for.** The client trusts the server only through a pin handed over in the process. A server in another process or on another machine needs another way to hand over or vouch for its certificate; that is a new decision.
- **The server knowing who its clients are.** Any process on the machine can connect to the listener's port. Nothing a client sends is trusted by the server, and the only client today is in the same process, so nothing is lost now; a server that tells players apart needs client authentication.

## Left open

- **Windows has not run it yet.** This container cannot run Schannel. The Windows code was checked for syntax with MinGW, and the rest was built and run on Linux with the scratch build below. The CI step, and the owner's machine, are its first runs.
- **The scratch Linux build is not in the repository.** It replaced `ServerCertificate.cpp` with a stand-in that loads PEM files made by `openssl`, and, because the container's kernel has no IPv6 while MsQuic's Linux datapath always opens dual-stack sockets, ran under a preloaded shim that turns those sockets into IPv4 ones. It also ran under AddressSanitizer with UndefinedBehaviorSanitizer, clean, and under ThreadSanitizer, which reported one race, inside libmsquic's own socket teardown, which is not built with the sanitizer.
- **The key stays in the user's key store** after the game is removed. Removing it belongs to whatever installs the game.
- **`--measure` over QUIC.** §8 put it in this step; it was left to the next, which measures the stack's cost.
