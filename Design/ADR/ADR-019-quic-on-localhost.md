# ADR-019 — The game over QUIC on localhost, with the server's certificate pinned

**Status:** accepted, 2026-12-13. Builds MVP-Network §3 and changes five of its details, each named below where it differs from §3. Settles two of ADR-005's "Left open" items: linking, and clang-tidy and package headers. Amended the same day: `--measure` runs over QUIC, with the server's CPU (ADR-016), and its figures are below.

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

**`--measure` over QUIC** ([ADR-016](ADR-016-measurement-run.md), "Over QUIC", has the method). `--measure <n> <layout> quic <s>` gives each session its own pinned connection to a listener on 127.0.0.1, made one at a time before the run, with the server's end counted as over the loopback. Two things differ from the loopback run, and both are in the figures:

- **The loop is paced at 60 ticks a second of wall time.** QUIC delivers in real time; unpaced, the loop outran it and the sessions flew blind. Pacing changes the tick figures as well as the stack does, so the table below has a third column set, a paced loopback, from a scratch build that paces the loopback the same way. The QUIC run against the paced loopback is the stack's cost; the paced loopback against the unpaced one is the pacing's.
- **A last column, the server's CPU as a percentage of one core**: the process's CPU time over the measured ticks, less the sessions' ticks, per simulated second. **All of MsQuic's threads are counted to the server**, both ends' stack, because a process-wide counter cannot split them by connection and the server's half (the snapshots) is the larger. The figure is therefore an upper bound on the server's need.

**Linking (ADR-005, "Left open").** MsQuic's `.targets` adds its include folder, adds `msquic.lib` to the link of a project that links, and copies `msquic.dll` into `$(TargetDir)` after the build. Every project here builds into the same `x64\<Configuration>`. The executable now imports MsQuic, so it links the import library and finds the DLL beside it. It also links `ncrypt.lib` and `crypt32.lib` for the certificate. No test DLL calls MsQuic, so none imports it; §3 expected the test DLLs that exercise QUIC to need the DLL, and the self-check in the executable exercises it instead. A static library's import is still needed, for the include folder.

**clang-tidy and package headers (ADR-005, "Left open").** `Build/RunClangTidy.py` adds the `include` folder beside each package's `.targets`, where one exists, as a system directory. That is MsQuic's; the other two packages have none there and add nothing.

### Figures

Measured with the self-check's own timings over 30 consecutive runs, all passing, on Linux in the development container, with the scratch build described under "Left open": the OpenSSL build of libmsquic 2.6.5 and a certificate from PEM files. Medians, with the range in brackets: a connection, handshake included, 4.9 ms (4.0 to 11.9); a burst of 1000 messages, one of them 65 536 bytes, 6.8 ms to the server (4.1 to 11.7) and 4.8 ms to the client (3.9 to 12.6); a close seen by the other end in 1.1 ms (1.0 to 1.2), which is the check's 1 ms polling interval; destroying a transport, its wait for MsQuic included, 0.3 ms (0.1 to 0.6). These are not Windows figures: Schannel, the persisted key and the Windows network stack are different code, and the first Windows figures will be in the CI log of the step that runs the check.

#### `--measure` over QUIC: Linux container, OpenSSL MsQuic, not Schannel and not the owner's machine

**Same machine as ADR-016's and ADR-020's tables (4-core Intel Xeon at 2.10 GHz, g++ 13.3 `-O2 -DNDEBUG`), on this tree with step 3's fixes in, through the same scratch build as the self-check (libmsquic 2.6.5 on OpenSSL, the PEM certificate, the IPv4 shim). 10 simulated seconds (600 measured ticks) a run; each cell is the median of three runs, taken in three batches, each batch running every row once.** A batch started only once the 1-minute load average was under 3; `uptime` before each batch (1, 5 and 15 minutes): 2.74, 5.38, 5.37; 2.88, 3.56, 4.56; 1.14, 3.47, 4.38. "paced-loopback" is the scratch build that paces the loopback as QUIC is paced; it is not something `--measure` offers. No run failed.

| Sessions | Layout | Transport | Runs | Tick p50 / p99 µs | Ticks that fit in 16.7 ms at p99 | Bytes / session / s | Sensed / snapshot | Client decode p50 µs | Server CPU % of one core |
|---|---|---|---|---|---|---|---|---|---|
| 25 | clustered | quic | 3 | 82.6 / 300.7 | 55.4 | 14,401 | 19.3 | 2.7 | 10.4 |
| 25 | clustered | paced-loopback | 3 | 69.2 / 153.6 | 108.5 | 15,133 | 19.2 | 2.4 |  |
| 25 | clustered | loopback | 3 | 17.6 / 65.4 | 254.7 | 15,133 | 19.2 | 0.9 |  |
| 25 | spread | quic | 3 | 41.4 / 816.6 | 20.4 | 4,195 | 5.5 | 1.0 | 7.2 |
| 25 | spread | paced-loopback | 3 | 32.5 / 90.4 | 184.4 | 4,173 | 5.5 | 0.8 |  |
| 25 | spread | loopback | 3 | 8.3 / 44.2 | 376.9 | 4,173 | 5.5 | 0.3 |  |
| 50 | clustered | quic | 3 | 132.6 / 1,194.7 | 14.0 | 26,997 | 33.1 | 3.0 | 15.2 |
| 50 | clustered | paced-loopback | 3 | 106.1 / 364.4 | 45.7 | 27,710 | 32.6 | 3.0 |  |
| 50 | clustered | loopback | 3 | 47.5 / 176.5 | 94.4 | 27,710 | 32.6 | 1.6 |  |
| 50 | spread | quic | 3 | 89.7 / 426.6 | 39.1 | 9,853 | 15.9 | 1.4 | 17.0 |
| 50 | spread | paced-loopback | 3 | 70.1 / 221.4 | 75.3 | 9,786 | 15.9 | 1.4 |  |
| 50 | spread | loopback | 3 | 25.2 / 109.3 | 152.5 | 9,786 | 15.9 | 0.6 |  |
| 100 | clustered | quic | 3 | 273.3 / 1,502.0 | 11.1 | 49,818 | 58.2 | 5.1 | 40.6 |
| 100 | clustered | paced-loopback | 3 | 219.9 / 893.5 | 18.7 | 51,361 | 58.8 | 4.7 |  |
| 100 | clustered | loopback | 3 | 120.7 / 538.6 | 30.9 | 51,361 | 58.8 | 2.9 |  |
| 100 | spread | quic | 3 | 204.5 / 1,468.4 | 11.4 | 29,430 | 51.3 | 3.1 | 39.6 |
| 100 | spread | paced-loopback | 3 | 140.0 / 628.7 | 26.5 | 29,559 | 51.3 | 2.7 |  |
| 100 | spread | loopback | 3 | 81.7 / 390.5 | 42.7 | 29,559 | 51.3 | 1.7 |  |
| 200 | clustered | quic | 3 | 539.6 / 9,820.0 | 1.7 | 94,999 | 106.6 | 7.3 | 76.3 |
| 200 | clustered | paced-loopback | 3 | 448.4 / 2,636.5 | 6.3 | 95,620 | 106.3 | 7.0 |  |
| 200 | clustered | loopback | 3 | 326.0 / 1,797.9 | 9.3 | 95,620 | 106.3 | 5.4 |  |
| 200 | spread | quic | 3 | 460.4 / 3,749.7 | 4.4 | 76,351 | 133.1 | 6.3 | 84.8 |
| 200 | spread | paced-loopback | 3 | 358.9 / 1,926.2 | 8.7 | 76,156 | 133.8 | 5.4 |  |
| 200 | spread | loopback | 3 | 275.8 / 1,171.1 | 14.2 | 76,156 | 133.8 | 4.2 |  |

- **The stack's cost on the tick is about a quarter at the median.** QUIC against the paced loopback: the p50 tick is 1.19 to 1.28 times as long, and 1.46 at 100 spread. That is the server's `Send` calls into MsQuic, which copy each message into a buffer and queue it, and MsQuic's threads competing with the game thread for four cores.
- **The p99 is what QUIC hurts.** It is 1.7 to 3.7 times the paced loopback's (9 times at 25 spread, from 90 µs to 817 µs), and 9.8 ms at 200 clustered, more than half a 60 Hz frame. Four cores shared by the game thread, MsQuic's workers for both ends and other work in the container make preemption the likely cause, so read the QUIC p99 as a ceiling, as ADR-016 asks for every p99 measured here.
- **Pacing costs more than the stack at small counts.** The paced loopback's p50 is 1.3 to 3.9 times the unpaced one's, most at 25 sessions, where a tick is short enough that a thread that slept 16 ms between ticks spends it refilling its caches. Comparing QUIC with the unpaced loopback would put that on the stack.
- **The server's CPU grows about linearly, at 0.3 to 0.4 % of a core a session, and is mostly MsQuic.** The p50 tick times 60 is about 3 % of a core at 200 sessions, against 76 to 85 % in the CPU column. The run records no mean tick, so the split is not measured: the snapshot ticks, one in three, cost more than the p50, and if every tick took the p99 the tick would be 22 to 59 % of a core at 200 sessions. That bound is far above what the median suggests, so most of the column is likely the stack, both ends of it, on OpenSSL; Schannel and the Windows network stack are different code, and this says nothing about their cost. The clamp at zero was not reached: the lowest of the 24 runs was 6.9 %.
- **Bytes and sensed differ from the loopback by up to 5 %.** Over QUIC a snapshot reaches its session a little later, so the scripted pilots steer on slightly older positions and fly a slightly different fight. The paced and unpaced loopback send the same bytes to the digit, as the run is deterministic there.

## What this forecloses

- **Snapshots on datagrams, and head-of-line blocking.** Every message goes on one reliable, ordered stream, as `Transport` promises. A lost packet would stall every later message; on 127.0.0.1 none is lost. ADR-010 left datagrams to the out-of-process split.
- **A certificate an authority vouches for.** The client trusts the server only through a pin handed over in the process. A server in another process or on another machine needs another way to hand over or vouch for its certificate; that is a new decision.
- **The server knowing who its clients are.** Any process on the machine can connect to the listener's port. Nothing a client sends is trusted by the server, and the only client today is in the same process, so nothing is lost now; a server that tells players apart needs client authentication.

## Left open

- **Windows has not run it yet.** This container cannot run Schannel. The Windows code was checked for syntax with MinGW, and the rest was built and run on Linux with the scratch build below. The CI step, and the owner's machine, are its first runs.
- **The scratch Linux build is not in the repository.** It replaced `ServerCertificate.cpp` with a stand-in that loads PEM files made by `openssl`, and, because the container's kernel has no IPv6 while MsQuic's Linux datapath always opens dual-stack sockets, ran under a preloaded shim that turns those sockets into IPv4 ones. It also ran under AddressSanitizer with UndefinedBehaviorSanitizer, clean, and under ThreadSanitizer, which reported one race, inside libmsquic's own socket teardown, which is not built with the sanitizer.
- **The key stays in the user's key store** after the game is removed. Removing it belongs to whatever installs the game.
- **`--measure` over QUIC** was first left to the next step; it was built in this one after all (see Decision and the table above).
- **The server's CPU over QUIC is an upper bound**, with both ends' stack in it. A split needs the clients in another process, which is the out-of-process step's.
