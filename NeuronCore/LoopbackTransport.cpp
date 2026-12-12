#include "pch.h"

#include "LoopbackTransport.h"

namespace Neuron
{

struct LoopbackTransport::Link
{
  mutable std::mutex mutex;
  std::array<std::deque<std::vector<std::byte>>, 2> inboxes; // [side]: what that side has still to receive
  bool open = true;
};

LoopbackTransport::Pair LoopbackTransport::CreatePair()
{
  const auto link = std::make_shared<Link>();
  // The constructor is private, so make_unique cannot reach it.
  return {std::unique_ptr<LoopbackTransport>(new LoopbackTransport(link, 0)),
          std::unique_ptr<LoopbackTransport>(new LoopbackTransport(link, 1))};
}

LoopbackTransport::LoopbackTransport(std::shared_ptr<Link> _link, std::size_t _side) noexcept
  : m_link(std::move(_link)),
    m_side(_side)
{
}

LoopbackTransport::~LoopbackTransport()
{
  Close();
}

bool LoopbackTransport::Send(std::span<const std::byte> _message)
{
  const std::scoped_lock lock(m_link->mutex);
  if (!m_link->open)
  {
    return false;
  }
  m_link->inboxes[1 - m_side].emplace_back(_message.begin(), _message.end());
  return true;
}

bool LoopbackTransport::Receive(std::vector<std::byte>& _outMessage)
{
  const std::scoped_lock lock(m_link->mutex);
  std::deque<std::vector<std::byte>>& inbox = m_link->inboxes[m_side];
  if (inbox.empty())
  {
    return false;
  }
  _outMessage = std::move(inbox.front());
  inbox.pop_front();
  return true;
}

void LoopbackTransport::Close() noexcept
{
  const std::scoped_lock lock(m_link->mutex);
  m_link->open = false;
}

bool LoopbackTransport::IsOpen() const noexcept
{
  const std::scoped_lock lock(m_link->mutex);
  return m_link->open;
}

} // namespace Neuron
