#include "pch.h"

#include "FlightProtocol.h"

#include "ByteReader.h"
#include "ByteWriter.h"
#include "FlightTuning.h"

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
constexpr std::uint8_t SHIP_CLASS_COUNT = 2;
constexpr std::uint8_t SHOT_END_REASON_COUNT = 2;
constexpr std::uint8_t MAX_PERCENT = 100;

constexpr std::size_t SHIP_BYTES = 26;       // id, faction, class, hull, shield, position, velocity, facing, thrusting
constexpr std::size_t SHOT_FIRED_BYTES = 25; // tick, shot, shooter, sequence, origin, heading
constexpr std::size_t SHOT_ENDED_BYTES = 17; // tick, shot, position, reason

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

[[nodiscard]] bool ReadPercent(Neuron::ByteReader& _reader, std::uint8_t& _outPercent) noexcept
{
  std::uint8_t percent = 0;
  if (!_reader.ReadUint8(percent) || percent > MAX_PERCENT)
  {
    return false;
  }
  _outPercent = percent;
  return true;
}

/// A direction that must be one: a ship always faces somewhere and a shot always flies somewhere.
[[nodiscard]] bool ReadFacing(Neuron::ByteReader& _reader, Neuron::Direction& _outDirection) noexcept
{
  std::optional<Neuron::Direction> direction;
  if (!ReadDirection(_reader, direction) || !direction.has_value())
  {
    return false;
  }
  _outDirection = *direction;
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

[[nodiscard]] bool ReadShip(Neuron::ByteReader& _reader, SensedShip& _outShip) noexcept
{
  return _reader.ReadUint32(_outShip.id) && _reader.ReadUint8(_outShip.faction) &&
         ReadEnum(_reader, SHIP_CLASS_COUNT, _outShip.shipClass) && ReadPercent(_reader, _outShip.hullPercent) &&
         ReadPercent(_reader, _outShip.shieldPercent) && ReadVector(_reader, _outShip.positionWorld) &&
         ReadVector(_reader, _outShip.velocityTilesPerSecond) && ReadFacing(_reader, _outShip.facing) &&
         _reader.ReadBool(_outShip.thrusting);
}

[[nodiscard]] bool ReadShotFired(Neuron::ByteReader& _reader, ShotFired& _outShot) noexcept
{
  return _reader.ReadUint32(_outShot.tick) && _reader.ReadUint32(_outShot.shotId) && _reader.ReadUint32(_outShot.shooterId) &&
         _reader.ReadUint32(_outShot.shooterSequence) && ReadVector(_reader, _outShot.originWorld) && ReadFacing(_reader, _outShot.heading);
}

[[nodiscard]] bool ReadShotEnded(Neuron::ByteReader& _reader, ShotEnded& _outShot) noexcept
{
  return _reader.ReadUint32(_outShot.tick) && _reader.ReadUint32(_outShot.shotId) && ReadVector(_reader, _outShot.positionWorld) &&
         ReadEnum(_reader, SHOT_END_REASON_COUNT, _outShot.reason);
}

/// Reads a count and then that many records into _outRecords.
template <typename T, typename Fn>
[[nodiscard]] bool ReadRecords(Neuron::ByteReader& _reader, std::size_t _recordBytes, std::vector<T>& _outRecords, Fn _readRecord)
{
  std::uint32_t count = 0;
  if (!ReadCount(_reader, _recordBytes, count))
  {
    return false;
  }
  _outRecords.resize(count);
  for (T& record : _outRecords)
  {
    if (!_readRecord(_reader, record))
    {
      return false;
    }
  }
  return true;
}

} // namespace

Neuron::WorldVector ShotPositionWorld(const ShotFired& _shot, float _ticksInFlight) noexcept
{
  const float flownTiles = LASER_SPEED_TILES_PER_SECOND * TICK_SECONDS * std::max(0.0f, _ticksInFlight);
  return _shot.originWorld + Neuron::DirectionVector(_shot.heading) * flownTiles;
}

std::vector<std::byte> Encode(const ShipCommand& _command)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::ShipCommand));
  writer.WriteUint32(_command.sequence);
  writer.WriteUint8(static_cast<std::uint8_t>(_command.throttle));
  writer.WriteUint8(static_cast<std::uint8_t>(_command.turn));
  writer.WriteBool(_command.fire);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const WorldSnapshot& _snapshot)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::WorldSnapshot));
  writer.WriteUint32(_snapshot.tick);
  writer.WriteUint32(_snapshot.lastAppliedSequence);
  writer.WriteUint32(_snapshot.ownShipId);
  WriteVector(writer, _snapshot.ownShip.positionWorld);
  WriteVector(writer, _snapshot.ownShip.velocityTilesPerSecond);
  WriteDirection(writer, _snapshot.ownShip.facing);
  writer.WriteFloat(_snapshot.ownShip.speedTilesPerSecond);
  writer.WriteFloat(_snapshot.ownShip.turnCooldownMs);

  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.ships.size()));
  for (const SensedShip& ship : _snapshot.ships)
  {
    writer.WriteUint32(ship.id);
    writer.WriteUint8(ship.faction);
    writer.WriteUint8(static_cast<std::uint8_t>(ship.shipClass));
    writer.WriteUint8(ship.hullPercent);
    writer.WriteUint8(ship.shieldPercent);
    WriteVector(writer, ship.positionWorld);
    WriteVector(writer, ship.velocityTilesPerSecond);
    WriteDirection(writer, ship.facing);
    writer.WriteBool(ship.thrusting);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.shotsFired.size()));
  for (const ShotFired& shot : _snapshot.shotsFired)
  {
    writer.WriteUint32(shot.tick);
    writer.WriteUint32(shot.shotId);
    writer.WriteUint32(shot.shooterId);
    writer.WriteUint32(shot.shooterSequence);
    WriteVector(writer, shot.originWorld);
    WriteDirection(writer, shot.heading);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.shotsEnded.size()));
  for (const ShotEnded& shot : _snapshot.shotsEnded)
  {
    writer.WriteUint32(shot.tick);
    writer.WriteUint32(shot.shotId);
    WriteVector(writer, shot.positionWorld);
    writer.WriteUint8(static_cast<std::uint8_t>(shot.reason));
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
  if (kind < static_cast<std::uint8_t>(MessageKind::ShipCommand) || kind > static_cast<std::uint8_t>(MessageKind::WorldSnapshot))
  {
    return std::nullopt;
  }
  return static_cast<MessageKind>(kind);
}

bool Decode(std::span<const std::byte> _message, ShipCommand& _outCommand) noexcept
{
  Neuron::ByteReader reader(_message);
  ShipCommand command;
  if (!ReadKind(reader, MessageKind::ShipCommand) || !reader.ReadUint32(command.sequence) ||
      !ReadEnum(reader, THROTTLE_INPUT_COUNT, command.throttle) || !ReadEnum(reader, TURN_INPUT_COUNT, command.turn) ||
      !reader.ReadBool(command.fire) || !reader.IsComplete())
  {
    return false;
  }
  _outCommand = command;
  return true;
}

bool Decode(std::span<const std::byte> _message, WorldSnapshot& _outSnapshot)
{
  Neuron::ByteReader reader(_message);
  WorldSnapshot snapshot;
  ShipFlightState& own = snapshot.ownShip;
  if (!ReadKind(reader, MessageKind::WorldSnapshot) || !reader.ReadUint32(snapshot.tick) ||
      !reader.ReadUint32(snapshot.lastAppliedSequence) || !reader.ReadUint32(snapshot.ownShipId) ||
      !ReadVector(reader, own.positionWorld) || !ReadVector(reader, own.velocityTilesPerSecond) || !ReadFacing(reader, own.facing) ||
      !reader.ReadFloat(own.speedTilesPerSecond) || !reader.ReadFloat(own.turnCooldownMs) ||
      !ReadRecords(reader, SHIP_BYTES, snapshot.ships, ReadShip) ||
      !ReadRecords(reader, SHOT_FIRED_BYTES, snapshot.shotsFired, ReadShotFired) ||
      !ReadRecords(reader, SHOT_ENDED_BYTES, snapshot.shotsEnded, ReadShotEnded) || !reader.IsComplete())
  {
    return false;
  }
  _outSnapshot = std::move(snapshot);
  return true;
}

} // namespace Game
