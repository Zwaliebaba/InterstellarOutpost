// Reads a message that ByteWriter wrote (ADR-006).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace Neuron
{

/// Reads a message front to back. A read past the end fails and leaves its output alone, and every read after a failure
/// fails too, so a decoder can read a whole record and check once. The bytes are not copied: they must outlive the reader.
class ByteReader
{
public:
  explicit ByteReader(std::span<const std::byte> _bytes) noexcept
    : m_bytes(_bytes)
  {
  }

  [[nodiscard]] bool ReadUint8(std::uint8_t& _outValue) noexcept;
  [[nodiscard]] bool ReadUint32(std::uint32_t& _outValue) noexcept;
  [[nodiscard]] bool ReadFloat(float& _outValue) noexcept;
  [[nodiscard]] bool ReadBool(bool& _outValue) noexcept; // fails on anything but 0 or 1

  /// How many bytes are left to read: none after a failure. A decoder checks a count it was sent against this before
  /// trusting it, so a forged count cannot make it reserve memory for records that are not there.
  [[nodiscard]] std::size_t RemainingBytes() const noexcept
  {
    return m_failed ? 0 : m_bytes.size() - m_offset;
  }

  /// True when every byte has been read and no read failed: a message with bytes left over is malformed.
  [[nodiscard]] bool IsComplete() const noexcept
  {
    return !m_failed && m_offset == m_bytes.size();
  }

private:
  [[nodiscard]] bool Take(std::size_t _count) noexcept;

  std::span<const std::byte> m_bytes;
  std::size_t m_offset = 0;
  bool m_failed = false;
};

} // namespace Neuron
