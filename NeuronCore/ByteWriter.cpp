#include "pch.h"

#include "ByteWriter.h"

namespace Neuron
{

void ByteWriter::WriteUint8(std::uint8_t _value)
{
  m_bytes.push_back(static_cast<std::byte>(_value));
}

void ByteWriter::WriteUint32(std::uint32_t _value)
{
  for (int shift = 0; shift < 32; shift += 8)
  {
    m_bytes.push_back(static_cast<std::byte>((_value >> shift) & 0xFFu));
  }
}

void ByteWriter::WriteFloat(float _value)
{
  WriteUint32(std::bit_cast<std::uint32_t>(_value));
}

void ByteWriter::WriteBool(bool _value)
{
  WriteUint8(_value ? 1u : 0u);
}

void ByteWriter::WriteBytes(std::span<const std::byte> _bytes)
{
  m_bytes.insert(m_bytes.end(), _bytes.begin(), _bytes.end());
}

void ByteWriter::Reserve(std::size_t _totalBytes)
{
  m_bytes.reserve(_totalBytes);
}

} // namespace Neuron
