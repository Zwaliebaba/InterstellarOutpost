#include "pch.h"

#include "CountingTransport.h"

namespace Neuron
{

bool CountingTransport::Send(std::span<const std::byte> _message)
{
  if (!m_inner->Send(_message))
  {
    return false;
  }
  m_bytesSent += _message.size();
  ++m_messagesSent;
  return true;
}

bool CountingTransport::Receive(std::vector<std::byte>& _outMessage)
{
  if (!m_inner->Receive(_outMessage))
  {
    return false;
  }
  m_bytesReceived += _outMessage.size();
  ++m_messagesReceived;
  return true;
}

void CountingTransport::Close() noexcept
{
  m_inner->Close();
}

bool CountingTransport::IsOpen() const noexcept
{
  return m_inner->IsOpen();
}

} // namespace Neuron
