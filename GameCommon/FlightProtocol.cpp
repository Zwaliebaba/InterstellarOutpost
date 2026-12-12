#include "pch.h"

#include "FlightProtocol.h"

#include "ByteReader.h"
#include "ByteWriter.h"

namespace Game
{

namespace
{

constexpr std::uint8_t NO_DIRECTION = 0; // a direction is its number, 1 to 8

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
  WriteDirection(writer, _command.thrust);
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
  return writer.TakeBytes();
}

bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept
{
  Neuron::ByteReader reader(_message);
  ShipCommand command;
  if (!ReadKind(reader, MessageKind::ShipCommand) || !ReadDirection(reader, command.thrust) || !reader.IsComplete())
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
      !reader.ReadBool(snapshot.thrusting) || !reader.IsComplete())
  {
    return false;
  }
  snapshot.facing = *facing;
  _outSnapshot = snapshot;
  return true;
}

} // namespace Game
