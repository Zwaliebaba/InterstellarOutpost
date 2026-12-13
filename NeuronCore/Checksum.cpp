#include "pch.h"

#include "Checksum.h"

#include <array>

namespace Neuron
{

namespace
{

constexpr std::uint32_t CRC32_POLYNOMIAL = 0xEDB88320u;

/// The remainder of every byte value, built once at compile time: the byte-at-a-time form of the bitwise division.
constexpr std::array<std::uint32_t, 256> CRC32_TABLE = []
{
  std::array<std::uint32_t, 256> table{};
  for (std::uint32_t value = 0; value < table.size(); ++value)
  {
    std::uint32_t remainder = value;
    for (int bit = 0; bit < 8; ++bit)
    {
      remainder = (remainder & 1u) != 0 ? (remainder >> 1) ^ CRC32_POLYNOMIAL : remainder >> 1;
    }
    table[value] = remainder;
  }
  return table;
}();

} // namespace

std::uint32_t Crc32(std::span<const std::byte> _bytes) noexcept
{
  std::uint32_t crc = 0xFFFFFFFFu;
  for (const std::byte byte : _bytes)
  {
    crc = CRC32_TABLE[(crc ^ static_cast<std::uint32_t>(byte)) & 0xFFu] ^ (crc >> 8);
  }
  return crc ^ 0xFFFFFFFFu;
}

} // namespace Neuron
