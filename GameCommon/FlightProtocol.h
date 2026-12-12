// What the client and the server say to each other about flight (ADR-006).
#pragma once

#include "Direction.h"
#include "IsoProjection.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// The first byte of every message: which record follows.
enum class MessageKind : std::uint8_t
{
  ShipCommand = 1,
  ShipSnapshot = 2
};

/// Client to server, once a tick: what the pilot is asking for. The server owns the ship and decides what happens.
struct ShipCommand
{
  std::optional<Neuron::Direction> thrust; // nothing when no key is held
};

/// Server to client, once a tick: the ship as the server has it after that tick.
struct ShipSnapshot
{
  std::uint32_t tick = 0; // the server's tick count when this was taken
  Neuron::WorldVector positionWorld;
  Neuron::WorldVector velocityTilesPerSecond;
  Neuron::Direction facing = Neuron::Direction::D1;
  bool thrusting = false;
};

[[nodiscard]] std::vector<std::byte> Encode(const ShipCommand& _command);
[[nodiscard]] std::vector<std::byte> Encode(const ShipSnapshot& _snapshot);

/// False, with the output untouched, for anything but a whole, well-formed message of that kind: the wrong kind, a
/// direction out of range, a short message or one with bytes left over.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept;
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShipSnapshot& _outSnapshot) noexcept;

} // namespace Game
