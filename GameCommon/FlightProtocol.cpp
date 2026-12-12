#include "pch.h"

#include "FlightProtocol.h"

#include "ByteReader.h"
#include "ByteWriter.h"

namespace Game
{

namespace
{

constexpr std::uint8_t NO_DIRECTION = 0; // a direction is its number, 1 to 16

[[nodiscard]] bool ReadKind(Neuron::ByteReader& _reader, MessageKind _expected) noexcept
{
  std::uint8_t kind = 0;
  return _reader.ReadUint8(kind) && kind == static_cast<std::uint8_t>(_expected);
}

[[nodiscard]] bool ReadDirection(Neuron::ByteReader& _reader, std::optional<Neuron::Direction>& _outDirection) noexcept
{
  std::uint8_t number = 0;
  if (!_reader.ReadUint8(number) || number > Neuron::DIRECTION_COUNT)
  {
    return false;
  }
  _outDirection = number == NO_DIRECTION ? std::nullopt : std::optional(static_cast<Neuron::Direction>(number));
  return true;
}

/// An enumeration sent as one byte, read back only if it names one of the first _count values.
template <typename T> [[nodiscard]] bool ReadEnum(Neuron::ByteReader& _reader, std::uint8_t _count, T& _outValue) noexcept
{
  std::uint8_t value = 0;
  if (!_reader.ReadUint8(value) || value >= _count)
  {
    return false;
  }
  _outValue = static_cast<T>(value);
  return true;
}

constexpr std::uint8_t THROTTLE_INPUT_COUNT = 3;
constexpr std::uint8_t TURN_INPUT_COUNT = 3;

constexpr std::size_t SHOT_BYTES = 13; // id, position, heading
constexpr std::size_t HIT_BYTES = 8;   // position

/// A record count, read only if that many records of _recordBytes could follow.
[[nodiscard]] bool ReadCount(Neuron::ByteReader& _reader, std::size_t _recordBytes, std::uint32_t& _outCount) noexcept
{
  std::uint32_t count = 0;
  if (!_reader.ReadUint32(count) || count > _reader.RemainingBytes() / _recordBytes)
  {
    return false;
  }
  _outCount = count;
  return true;
}

void WriteDirection(Neuron::ByteWriter& _writer, std::optional<Neuron::Direction> _direction)
{
  _writer.WriteUint8(_direction.has_value() ? static_cast<std::uint8_t>(Neuron::DirectionNumber(*_direction)) : NO_DIRECTION);
}

void WriteVector(Neuron::ByteWriter& _writer, Neuron::WorldVector _vector)
{
  _writer.WriteFloat(_vector.x);
  _writer.WriteFloat(_vector.y);
}

[[nodiscard]] bool ReadVector(Neuron::ByteReader& _reader, Neuron::WorldVector& _outVector) noexcept
{
  return _reader.ReadFloat(_outVector.x) && _reader.ReadFloat(_outVector.y);
}

} // namespace

std::vector<std::byte> Encode(const ShipCommand& _command)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::ShipCommand));
  writer.WriteUint8(static_cast<std::uint8_t>(_command.throttle));
  writer.WriteUint8(static_cast<std::uint8_t>(_command.turn));
  writer.WriteBool(_command.fire);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const ShipSnapshot& _snapshot)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::ShipSnapshot));
  writer.WriteUint32(_snapshot.tick);
  WriteVector(writer, _snapshot.positionWorld);
  WriteVector(writer, _snapshot.velocityTilesPerSecond);
  WriteDirection(writer, _snapshot.facing);
  writer.WriteBool(_snapshot.thrusting);
  writer.WriteBool(_snapshot.fired);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const ShotSnapshot& _snapshot)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::ShotSnapshot));
  writer.WriteUint32(_snapshot.tick);
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.shots.size()));
  for (const ShotState& shot : _snapshot.shots)
  {
    writer.WriteUint32(shot.id);
    WriteVector(writer, shot.positionWorld);
    WriteDirection(writer, shot.heading);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.hitsWorld.size()));
  for (const Neuron::WorldVector& hit : _snapshot.hitsWorld)
  {
    WriteVector(writer, hit);
  }
  return writer.TakeBytes();
}

std::optional<MessageKind> KindOf(std::span<const std::byte> _message) noexcept
{
  if (_message.empty())
  {
    return std::nullopt;
  }
  const auto kind = static_cast<std::uint8_t>(_message.front());
  if (kind < static_cast<std::uint8_t>(MessageKind::ShipCommand) || kind > static_cast<std::uint8_t>(MessageKind::ShotSnapshot))
  {
    return std::nullopt;
  }
  return static_cast<MessageKind>(kind);
}

bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept
{
  Neuron::ByteReader reader(_message);
  ShipCommand command;
  if (!ReadKind(reader, MessageKind::ShipCommand) || !ReadEnum(reader, THROTTLE_INPUT_COUNT, command.throttle) ||
      !ReadEnum(reader, TURN_INPUT_COUNT, command.turn) || !reader.ReadBool(command.fire) || !reader.IsComplete())
  {
    return false;
  }
  _outCommand = command;
  return true;
}

bool Decode(std::span<const std::byte> _message, ShipSnapshot& _outSnapshot) noexcept
{
  Neuron::ByteReader reader(_message);
  ShipSnapshot snapshot;
  std::optional<Neuron::Direction> facing;
  if (!ReadKind(reader, MessageKind::ShipSnapshot) || !reader.ReadUint32(snapshot.tick) || !ReadVector(reader, snapshot.positionWorld) ||
      !ReadVector(reader, snapshot.velocityTilesPerSecond) || !ReadDirection(reader, facing) || !facing.has_value() ||
      !reader.ReadBool(snapshot.thrusting) || !reader.ReadBool(snapshot.fired) || !reader.IsComplete())
  {
    return false;
  }
  snapshot.facing = *facing;
  _outSnapshot = snapshot;
  return true;
}

bool Decode(std::span<const std::byte> _message, ShotSnapshot& _outSnapshot)
{
  Neuron::ByteReader reader(_message);
  ShotSnapshot snapshot;
  std::uint32_t shotCount = 0;
  if (!ReadKind(reader, MessageKind::ShotSnapshot) || !reader.ReadUint32(snapshot.tick) || !ReadCount(reader, SHOT_BYTES, shotCount))
  {
    return false;
  }
  snapshot.shots.resize(shotCount);
  for (ShotState& shot : snapshot.shots)
  {
    std::optional<Neuron::Direction> heading;
    if (!reader.ReadUint32(shot.id) || !ReadVector(reader, shot.positionWorld) || !ReadDirection(reader, heading) || !heading.has_value())
    {
      return false;
    }
    shot.heading = *heading;
  }
  std::uint32_t hitCount = 0;
  if (!ReadCount(reader, HIT_BYTES, hitCount))
  {
    return false;
  }
  snapshot.hitsWorld.resize(hitCount);
  for (Neuron::WorldVector& hit : snapshot.hitsWorld)
  {
    if (!ReadVector(reader, hit))
    {
      return false;
    }
  }
  if (!reader.IsComplete())
  {
    return false;
  }
  _outSnapshot = std::move(snapshot);
  return true;
}

} // namespace Game
