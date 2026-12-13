#include "pch.h"

#include "MessageFramer.h"

namespace Neuron
{

bool MessageFramer::Encode(std::span<const std::byte> _message, std::vector<std::byte>& _outFrame)
{
  if (_message.size() > MAX_MESSAGE_BYTES)
  {
    return false;
  }
  const auto length = static_cast<std::uint32_t>(_message.size());
  _outFrame.reserve(_outFrame.size() + FRAME_HEADER_BYTES + _message.size());
  for (std::size_t index = 0; index < FRAME_HEADER_BYTES; ++index)
  {
    _outFrame.push_back(static_cast<std::byte>((length >> (8 * index)) & 0xFFu));
  }
  _outFrame.insert(_outFrame.end(), _message.begin(), _message.end());
  return true;
}

bool MessageFramer::Decode(std::span<const std::byte> _bytes, std::vector<std::vector<std::byte>>& _outMessages)
{
  while (!m_failed && !_bytes.empty())
  {
    if (!m_inMessage)
    {
      const std::size_t taken = std::min(FRAME_HEADER_BYTES - m_headerBytes, _bytes.size());
      std::copy_n(_bytes.begin(), taken, m_header.begin() + static_cast<std::ptrdiff_t>(m_headerBytes));
      m_headerBytes += taken;
      _bytes = _bytes.subspan(taken);
      if (m_headerBytes < FRAME_HEADER_BYTES)
      {
        break;
      }

      std::uint32_t length = 0;
      for (std::size_t index = 0; index < FRAME_HEADER_BYTES; ++index)
      {
        length |= static_cast<std::uint32_t>(m_header[index]) << (8 * index);
      }
      m_headerBytes = 0;
      if (length > MAX_MESSAGE_BYTES)
      {
        m_failed = true;
        break;
      }
      m_message.assign(length, std::byte{0});
      m_messageBytes = 0;
      m_inMessage = true;
    }

    // Reached with no bytes left when the header ended the chunk, which completes an empty message there and then.
    const std::size_t taken = std::min(m_message.size() - m_messageBytes, _bytes.size());
    std::copy_n(_bytes.begin(), taken, m_message.begin() + static_cast<std::ptrdiff_t>(m_messageBytes));
    m_messageBytes += taken;
    _bytes = _bytes.subspan(taken);
    if (m_messageBytes == m_message.size())
    {
      _outMessages.push_back(std::move(m_message));
      m_message = {};
      m_inMessage = false;
    }
  }
  return !m_failed;
}

} // namespace Neuron
