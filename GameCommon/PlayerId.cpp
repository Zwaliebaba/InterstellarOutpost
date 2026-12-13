#include "pch.h"

#include "PlayerId.h"

namespace Game
{

std::string PlayerId::Hex() const
{
  constexpr std::string_view DIGITS = "0123456789abcdef";
  std::string hex;
  hex.reserve(SIZE_BYTES * 2);
  for (const std::byte byte : m_bytes)
  {
    const auto value = static_cast<std::uint8_t>(byte);
    hex.push_back(DIGITS[value >> 4]);
    hex.push_back(DIGITS[value & 0x0Fu]);
  }
  return hex;
}

void PlayerId::Write(Neuron::ByteWriter& _writer) const
{
  _writer.WriteBytes(m_bytes);
}

bool PlayerId::Read(Neuron::ByteReader& _reader, PlayerId& _outId) noexcept
{
  std::array<std::byte, SIZE_BYTES> bytes{};
  for (std::byte& byte : bytes)
  {
    std::uint8_t value = 0;
    if (!_reader.ReadUint8(value))
    {
      return false;
    }
    byte = static_cast<std::byte>(value);
  }
  _outId = FromBytes(bytes);
  return true;
}

} // namespace Game
