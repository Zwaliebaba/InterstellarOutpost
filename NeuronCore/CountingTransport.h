// A Transport that counts what passes through it, for the measurement run (Design/MVP-Network.md §2).
#pragma once

#include "Transport.h"

#include <cstdint>
#include <memory>

namespace Neuron
{

/// Wraps another Transport and forwards everything to it, counting the messages and bytes that went each way. A Send that
/// fails is not counted, because nothing was sent. The counts only grow. The measurement run wraps the server's end of
/// each connection, so the bytes it sent are the snapshots' size on the wire, before any framing a network transport adds.
class CountingTransport final : public Transport
{
public:
  explicit CountingTransport(std::unique_ptr<Transport> _inner) noexcept
    : m_inner(std::move(_inner))
  {
  }

  [[nodiscard]] bool Send(std::span<const std::byte> _message) override;
  [[nodiscard]] bool Receive(std::vector<std::byte>& _outMessage) override;
  void Close() noexcept override;
  [[nodiscard]] bool IsOpen() const noexcept override;

  [[nodiscard]] std::uint64_t BytesSent() const noexcept
  {
    return m_bytesSent;
  }
  [[nodiscard]] std::uint64_t MessagesSent() const noexcept
  {
    return m_messagesSent;
  }
  [[nodiscard]] std::uint64_t BytesReceived() const noexcept
  {
    return m_bytesReceived;
  }
  [[nodiscard]] std::uint64_t MessagesReceived() const noexcept
  {
    return m_messagesReceived;
  }

private:
  std::unique_ptr<Transport> m_inner;
  std::uint64_t m_bytesSent = 0;
  std::uint64_t m_messagesSent = 0;
  std::uint64_t m_bytesReceived = 0;
  std::uint64_t m_messagesReceived = 0;
};

} // namespace Neuron
