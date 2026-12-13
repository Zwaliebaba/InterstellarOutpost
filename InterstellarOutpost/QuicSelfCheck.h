// The end-to-end check of the game's QUIC connection, run by `InterstellarOutpost.exe --quic-check` in CI (ADR-019).
#pragma once

#include <iosfwd>

namespace Game
{

/// Starts a server's listener and clients in this process, over 127.0.0.1, and checks what the game relies on: messages
/// cross both ways, a burst of 1000 arrives complete and in order, a client pinned to another certificate is refused and
/// never reaches the server's game, closing either end closes the other, and a message over the limit closes the
/// connection. Writes one line per check to _out. Returns the process exit code: 0 if every check passed, 1 if not.
[[nodiscard]] int RunQuicSelfCheck(std::ostream& _out);

} // namespace Game
