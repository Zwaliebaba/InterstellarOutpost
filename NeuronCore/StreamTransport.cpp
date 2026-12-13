#include "pch.h"

#include "StreamTransport.h"

namespace Neuron
{

bool StreamTransport::Send(std::span<const std::byte> _message)
{
  if (!IsOpen())
  {
    return false;
  }
  std::vector<std::byte> frame;
  if (!MessageFramer::Encode(_message, frame) || !SendFrame(std::move(frame)))
  {
    Close();
    return false;
  }
  return true;
}

bool StreamTransport::Receive(std::vector<std::byte>& _outMessage)
{
  const std::scoped_lock lock(m_mutex);
  if (m_inbox.empty())
  {
    return false;
  }
  _outMessage = std::move(m_inbox.front());
  m_inbox.pop_front();
  m_inboxBytes -= _outMessage.size();
  return true;
}

void StreamTransport::Close() noexcept
{
  if (m_open.exchange(false))
  {
    CloseStream();
  }
}

bool StreamTransport::IsOpen() const noexcept
{
  return m_open.load();
}

bool StreamTransport::OnBytesReceived(std::span<const std::byte> _bytes) noexcept
{
  if (!m_open.load())
  {
    return true;
  }
  bool intact = false;
  try
  {
    std::vector<std::vector<std::byte>> messages;
    const std::scoped_lock lock(m_mutex);
    intact = m_framer.Decode(_bytes, messages);
    for (std::vector<std::byte>& message : messages)
    {
      m_inboxBytes += message.size();
      m_inbox.push_back(std::move(message));
    }
    intact = intact && m_inboxBytes <= MAX_QUEUED_BYTES;
  }
  catch (...)
  {
    // Out of memory while queueing. The stream cannot be resumed part-way through, so the connection goes.
    intact = false;
  }
  if (!intact)
  {
    m_open.store(false);
  }
  return intact;
}

void StreamTransport::OnStreamClosed() noexcept
{
  m_open.store(false);
}

} // namespace Neuron
