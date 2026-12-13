// Who a player is, across connections and restarts: a 128-bit id the client makes once and keeps (Design/MVP-Mining.md §2).
#pragma once

#include "ByteReader.h"
#include "ByteWriter.h"

#include <array>
#include <compare>
#include <cstddef>
#include <span>
#include <string>

namespace Game
{

/// A player's id: 16 bytes, made from random bytes the caller supplies, so nothing here draws randomness and a test or a
/// simulated session can choose its own. All zeros is the nil id, which names nobody: a ship nobody controls carries it, and
/// the server refuses it in a Hello. Ids are compared byte by byte, so they order and can key a std::map.
class PlayerId
{
public:
  static constexpr std::size_t SIZE_BYTES = 16;

  /// The nil id.
  constexpr PlayerId() noexcept = default;

  /// The id that is these 16 bytes, in this order.
  [[nodiscard]] static constexpr PlayerId FromBytes(std::span<const std::byte, SIZE_BYTES> _bytes) noexcept
  {
    PlayerId id;
    for (std::size_t index = 0; index < SIZE_BYTES; ++index)
    {
      id.m_bytes[index] = _bytes[index];
    }
    return id;
  }

  [[nodiscard]] constexpr bool IsNil() const noexcept
  {
    return *this == PlayerId();
  }

  [[nodiscard]] constexpr std::span<const std::byte, SIZE_BYTES> Bytes() const noexcept
  {
    return m_bytes;
  }

  /// The 32 lower-case hex digits of the bytes in order, for logs and messages.
  [[nodiscard]] std::string Hex() const;

  /// Appends the 16 bytes as they are.
  void Write(Neuron::ByteWriter& _writer) const;

  /// Reads 16 bytes into _outId. False, with _outId untouched, if fewer are left. Any 16 bytes are an id, the nil one too:
  /// whether nil is acceptable is the reader's to decide.
  [[nodiscard]] static bool Read(Neuron::ByteReader& _reader, PlayerId& _outId) noexcept;

  friend constexpr auto operator<=>(const PlayerId&, const PlayerId&) noexcept = default;

private:
  std::array<std::byte, SIZE_BYTES> m_bytes{};
};

/// The nil id: the player of a ship nobody controls, such as a drone.
inline constexpr PlayerId NO_PLAYER{};

} // namespace Game
