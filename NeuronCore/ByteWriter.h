// Writes a message as bytes, little-endian, for a Transport to carry (ADR-006).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace Neuron
{

/// Builds one message. Integers are little-endian whatever the machine; a float is its IEEE 754 bits as a 32-bit integer,
/// so a value crosses the wire exactly.
class ByteWriter
{
public:
  void WriteUint8(std::uint8_t _value);
  void WriteUint32(std::uint32_t _value);
  void WriteFloat(float _value);
  void WriteBool(bool _value);
  /// Appends _bytes as they are: bytes some other writer has already encoded.
  void WriteBytes(std::span<const std::byte> _bytes);
  /// Makes room for _totalBytes in all, so that writing up to that many does not grow the buffer. Writes nothing.
  void Reserve(std::size_t _totalBytes);

  [[nodiscard]] const std::vector<std::byte>& Bytes() const noexcept
  {
    return m_bytes;
  }

  [[nodiscard]] std::vector<std::byte> TakeBytes() noexcept
  {
    return std::move(m_bytes);
  }

private:
  std::vector<std::byte> m_bytes;
};

} // namespace Neuron
