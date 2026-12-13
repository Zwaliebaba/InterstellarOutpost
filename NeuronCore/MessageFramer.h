// Whole messages over a byte stream: a 4-byte length, then the message (Design/MVP-Network.md §3, ADR-019).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Neuron
{

/// The longest message a stream carries. Far above any message the game sends; a frame that claims more is from a broken
/// or hostile peer, and closes the connection.
inline constexpr std::size_t MAX_MESSAGE_BYTES = 65'536;

/// The length that goes before every message: an unsigned 32-bit count of the bytes that follow, little-endian.
inline constexpr std::size_t FRAME_HEADER_BYTES = 4;

/// Turns messages into frames and a byte stream back into messages. The stream may cut the bytes anywhere, so the decoder
/// is fed whatever chunks arrive and hands out each message once its last byte is in. An empty message is a message, as
/// it is on every Transport. A length over MAX_MESSAGE_BYTES is an error, and it is sticky: the decoder takes nothing
/// after it, because once the framing is lost no later byte can be trusted to start a frame.
class MessageFramer
{
public:
  /// Appends _message's frame to _outFrame. False, and nothing appended, if _message is longer than MAX_MESSAGE_BYTES.
  [[nodiscard]] static bool Encode(std::span<const std::byte> _message, std::vector<std::byte>& _outFrame);

  /// Takes the next bytes of the stream and appends every message they complete to _outMessages, oldest first. False
  /// once the stream has broken the framing, from this call on; the messages completed before the bad length are still
  /// appended.
  [[nodiscard]] bool Decode(std::span<const std::byte> _bytes, std::vector<std::vector<std::byte>>& _outMessages);

  /// True between frames: no header or message has been started. A stream that ends while this is false ended inside a
  /// frame, and the part already read is not a message.
  [[nodiscard]] bool IsBetweenFrames() const noexcept
  {
    return !m_failed && m_headerBytes == 0 && !m_inMessage;
  }

  [[nodiscard]] bool HasFailed() const noexcept
  {
    return m_failed;
  }

private:
  std::array<std::byte, FRAME_HEADER_BYTES> m_header{};
  std::size_t m_headerBytes = 0; // how much of the header has arrived
  bool m_inMessage = false;      // the header is complete and m_message is filling
  std::vector<std::byte> m_message;
  std::size_t m_messageBytes = 0; // how much of the message has arrived; m_message is already its full length
  bool m_failed = false;
};

} // namespace Neuron
