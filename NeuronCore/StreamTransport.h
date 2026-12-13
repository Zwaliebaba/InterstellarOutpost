// A Transport over any reliable byte stream, for the QUIC stream on either side (Design/MVP-Network.md §3, ADR-019).
#pragma once

#include "MessageFramer.h"
#include "Transport.h"

#include <atomic>
#include <cstddef>
#include <deque>
#include <mutex>
#include <span>
#include <vector>

namespace Neuron
{

/// The most a connection holds that has arrived and that the game has not yet taken, in message bytes. Over 100 of the
/// largest messages, and minutes of the snapshots this slice sends; a peer that gets this far ahead of the game is
/// flooding it, and is cut off rather than allowed to fill the memory.
inline constexpr std::size_t MAX_QUEUED_BYTES = std::size_t{8} * 1024 * 1024;

/// Carries whole messages over a reliable, ordered byte stream, framed by MessageFramer. What carries the stream is the
/// derived class's business: the QUIC glue derives from this on each side.
///
/// Two threads use it. The game's thread calls Send, Receive, Close and IsOpen, as on any Transport. The stream's thread
/// hands in what it reads through OnBytesReceived and reports the stream's end through OnStreamClosed. Those two touch
/// only the queue of whole messages, under a lock, and the open flag, which is atomic; so the stream's thread never runs
/// game code, and the game never waits on the network.
///
/// The connection closes when the game closes it, when the stream ends or fails, when the stream breaks the framing, and
/// when it gets MAX_QUEUED_BYTES ahead of the game. Messages completed before that are still delivered. A frame the end
/// cut short is not a message and is dropped.
///
/// Lifetime: the stream's thread may call in until the derived class has shut its stream down, so a derived class does
/// that in its own destructor, before this one runs. Nothing here calls the derived class back from a destructor.
class StreamTransport : public Transport
{
public:
  /// Frames the message and hands it to the stream. A message longer than MAX_MESSAGE_BYTES would be refused by any peer,
  /// so it is never sent: the connection closes instead, as it would at the other end.
  [[nodiscard]] bool Send(std::span<const std::byte> _message) override;

  [[nodiscard]] bool Receive(std::vector<std::byte>& _outMessage) override;

  /// Closes from this end. What was already sent still reaches the other end, which then sees the connection close.
  void Close() noexcept override;

  [[nodiscard]] bool IsOpen() const noexcept override;

protected:
  StreamTransport() = default;

  /// The stream's thread hands in the next bytes it read. False if they broke the framing or overflowed the queue: the
  /// connection is then closed here, and the caller aborts the stream, since nothing after the break can be trusted.
  /// Bytes that arrive once the connection is closed are dropped, and are not an error.
  [[nodiscard]] bool OnBytesReceived(std::span<const std::byte> _bytes) noexcept;

  /// The stream's thread reports that the stream will deliver nothing more, whether it ended or failed.
  void OnStreamClosed() noexcept;

  /// Hands one frame to the stream, to go out after every frame handed over before it. Called on the game's thread while
  /// the connection is open. False if the stream cannot take it, which closes the connection.
  [[nodiscard]] virtual bool SendFrame(std::vector<std::byte> _frame) = 0;

  /// Asks the stream to finish: the frames already handed over still go out, and then the other end sees the stream end.
  /// Called once, on the game's thread, when this end closes the connection.
  virtual void CloseStream() noexcept = 0;

private:
  mutable std::mutex m_mutex;
  MessageFramer m_framer;                     // guarded by m_mutex
  std::deque<std::vector<std::byte>> m_inbox; // guarded by m_mutex; oldest first
  std::size_t m_inboxBytes = 0;               // guarded by m_mutex; the message bytes in m_inbox
  std::atomic<bool> m_open = true;
};

} // namespace Neuron
