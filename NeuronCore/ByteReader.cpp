#include "pch.h"

#include "ByteReader.h"

namespace Neuron
{

bool ByteReader::Take(std::size_t _count) noexcept
{
  if (m_failed || m_bytes.size() - m_offset < _count)
  {
    m_failed = true;
    return false;
  }
  m_offset += _count;
  return true;
}

bool ByteReader::ReadUint8(std::uint8_t& _outValue) noexcept
{
  if (!Take(1))
  {
    return false;
  }
  _outValue = static_cast<std::uint8_t>(m_bytes[m_offset - 1]);
  return true;
}

bool ByteReader::ReadUint32(std::uint32_t& _outValue) noexcept
{
  if (!Take(4))
  {
    return false;
  }
  std::uint32_t value = 0;
  for (std::size_t i = 0; i < 4; ++i)
  {
    value |= static_cast<std::uint32_t>(m_bytes[m_offset - 4 + i]) << (8 * i);
  }
  _outValue = value;
  return true;
}

bool ByteReader::ReadFloat(float& _outValue) noexcept
{
  std::uint32_t bits = 0;
  if (!ReadUint32(bits))
  {
    return false;
  }
  _outValue = std::bit_cast<float>(bits);
  return true;
}

bool ByteReader::ReadBool(bool& _outValue) noexcept
{
  std::uint8_t value = 0;
  if (!ReadUint8(value))
  {
    return false;
  }
  if (value > 1)
  {
    m_failed = true;
    return false;
  }
  _outValue = value == 1;
  return true;
}

} // namespace Neuron
