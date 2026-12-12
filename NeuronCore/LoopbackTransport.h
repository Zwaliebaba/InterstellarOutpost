// Two ends of an in-memory connection, for the server that runs inside the client (ADR-006).
#pragma once

#include "Transport.h"

#include <memory>

namespace Neuron
{

/// One end of an in-memory connection. Each end's sends arrive at the other's Receive, in order and unchanged. The ends
/// may be used from different threads: the queues they share are locked.
class LoopbackTransport final : public Transport
{
public:
  struct Pair
  {
    std::unique_ptr<LoopbackTransport> client;
    std::unique_ptr<LoopbackTransport> server;
  };

  /// A connected pair: what the client sends, the server receives, and the other way round.
  [[nodiscard]] static Pair CreatePair();

  ~LoopbackTransport() override; // destroying an end closes the connection

  [[nodiscard]] bool Send(std::span<const std::byte> _message) override;
  [[nodiscard]] bool Receive(std::vector<std::byte>& _outMessage) override;
  void Close() noexcept override;
  [[nodiscard]] bool IsOpen() const noexcept override;

private:
  struct Link;

  LoopbackTransport(std::shared_ptr<Link> _link, std::size_t _side) noexcept;

  std::shared_ptr<Link> m_link;
  std::size_t m_side; // which of the link's two inboxes is this end's
};

} // namespace Neuron
