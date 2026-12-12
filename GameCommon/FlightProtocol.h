// What the client and the server say to each other about flight (ADR-006).
#pragma once

#include "Direction.h"
#include "IsoProjection.h"
#include "ShipFlight.h"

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
  ShipSnapshot = 2,
  ShotSnapshot = 3
};

/// Client to server, once a tick: what the pilot is asking for. The server owns the ship and decides what happens.
struct ShipCommand
{
  ThrottleInput throttle = ThrottleInput::Hold;
  TurnInput turn = TurnInput::None;
  bool fire = false; // the trigger is held; the server decides when a shot actually leaves
};

/// Server to client, once a tick: the ship as the server has it after that tick.
struct ShipSnapshot
{
  std::uint32_t tick = 0; // the server's tick count when this was taken
  Neuron::WorldVector positionWorld;
  Neuron::WorldVector velocityTilesPerSecond;
  Neuron::Direction facing = Neuron::Direction::D1;
  bool thrusting = false;
  bool fired = false; // a shot left the gun this tick
};

/// One laser shot in flight.
struct ShotState
{
  std::uint32_t id = 0; // the server's, never reused, so the client can follow a shot from tick to tick
  Neuron::WorldVector positionWorld;
  Neuron::Direction heading = Neuron::Direction::D1;
};

/// Server to client, once a tick, after the ship: every shot in flight, and where shots stopped on a station this tick.
struct ShotSnapshot
{
  std::uint32_t tick = 0;
  std::vector<ShotState> shots;
  std::vector<Neuron::WorldVector> hitsWorld; // each reported once, in the tick it happened
};

[[nodiscard]] std::vector<std::byte> Encode(const ShipCommand& _command);
[[nodiscard]] std::vector<std::byte> Encode(const ShipSnapshot& _snapshot);
[[nodiscard]] std::vector<std::byte> Encode(const ShotSnapshot& _snapshot);

/// The kind a message says it is, without checking the rest of it. Nothing for an empty message or an unknown kind.
[[nodiscard]] std::optional<MessageKind> KindOf(std::span<const std::byte> _message) noexcept;

/// False, with the output untouched, for anything but a whole, well-formed message of that kind: the wrong kind, a
/// direction or an input out of range, a short message or one with bytes left over.
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept;
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShipSnapshot& _outSnapshot) noexcept;
[[nodiscard]] bool Decode(std::span<const std::byte> _message, ShotSnapshot& _outSnapshot);

} // namespace Game
