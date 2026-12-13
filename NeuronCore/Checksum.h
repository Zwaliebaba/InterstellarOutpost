// CRC-32 over a run of bytes, to tell a file that was written whole from one that was not (ADR-022).
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace Neuron
{

/// The IEEE 802.3 CRC-32 of _bytes: the reflected polynomial 0xEDB88320, starting from all ones and inverted at the end, the
/// same value zlib's crc32() and PNG give. "123456789" is 0xCBF43926. It catches every burst error of 32 bits or fewer, which
/// is what a torn or bit-flipped save looks like; it is no defence against a file someone changed on purpose.
[[nodiscard]] std::uint32_t Crc32(std::span<const std::byte> _bytes) noexcept;

} // namespace Neuron
