#include "pch.h"

#include "FlightProtocol.h"

#include "ByteReader.h"
#include "ByteWriter.h"
#include "FlightTuning.h"
#include "MiningTuning.h"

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
constexpr std::uint8_t SHIP_CLASS_COUNT = 3;
constexpr std::uint8_t MINER_PHASE_COUNT = 4;
constexpr std::uint8_t SHOT_END_REASON_COUNT = 5;
constexpr std::uint8_t HIT_KIND_COUNT = 3;
constexpr std::uint8_t MAX_PERCENT = 100;
constexpr std::uint8_t ROCK_SIZE_COUNT = 3;
constexpr std::uint8_t ORDER_KIND_COUNT = 2;
constexpr std::uint8_t STORY_STEP_COUNT = 9;
constexpr std::uint8_t STORY_CHOICE_COUNT = 2;

constexpr std::size_t SHIP_COMMAND_BYTES = 12;   // kind, sequence, throttle, turn, fire, view tick
constexpr std::size_t SNAPSHOT_FIXED_BYTES = 64; // the header and the six counts, rounded up: only for reserving
constexpr std::size_t SHOT_FIRED_BYTES = 25;     // tick, shot, shooter, sequence, origin, heading
constexpr std::size_t SHOT_ENDED_BYTES = 21;     // tick, shot, position, reason, target
constexpr std::size_t COLLISION_BYTES = 22;      // tick, first, second, position, first hit, second hit
constexpr std::size_t DESTROYED_BYTES = 24;      // tick, ship, position, velocity
constexpr std::size_t ARRIVED_BYTES = 16;        // tick, ship, position
constexpr std::size_t ROCK_ENTERED_BYTES = 21;   // rock, size, ore, entry tick, entry position
constexpr std::size_t ROCK_CHANGED_BYTES = 9;    // rock, size, ore
constexpr std::size_t ROCK_GONE_BYTES = 4;       // rock
constexpr std::size_t MINER_SLOT_BYTES = 6;      // ship, respawn ticks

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
         _reader.ReadBool(_outShip.thrusting) && _reader.ReadBool(_outShip.ownedByYou) && _reader.ReadBool(_outShip.mining) &&
         _reader.ReadUint8(_outShip.cargoOre) && _outShip.cargoOre <= MINER_CAPACITY &&
         ReadEnum(_reader, MINER_PHASE_COUNT, _outShip.minerPhase);
}

[[nodiscard]] bool ReadShotFired(Neuron::ByteReader& _reader, ShotFired& _outShot) noexcept
{
  return _reader.ReadUint32(_outShot.tick) && _reader.ReadUint32(_outShot.shotId) && _reader.ReadUint32(_outShot.shooterId) &&
         _reader.ReadUint32(_outShot.shooterSequence) && ReadVector(_reader, _outShot.originWorld) && ReadFacing(_reader, _outShot.heading);
}

[[nodiscard]] bool ReadShotEnded(Neuron::ByteReader& _reader, ShotEnded& _outShot) noexcept
{
  return _reader.ReadUint32(_outShot.tick) && _reader.ReadUint32(_outShot.shotId) && ReadVector(_reader, _outShot.positionWorld) &&
         ReadEnum(_reader, SHOT_END_REASON_COUNT, _outShot.reason) && _reader.ReadUint32(_outShot.targetId);
}

[[nodiscard]] bool ReadCollision(Neuron::ByteReader& _reader, ShipsCollided& _outCollision) noexcept
{
  return _reader.ReadUint32(_outCollision.tick) && _reader.ReadUint32(_outCollision.firstId) &&
         _reader.ReadUint32(_outCollision.secondId) && ReadVector(_reader, _outCollision.positionWorld) &&
         ReadEnum(_reader, HIT_KIND_COUNT, _outCollision.firstHit) && ReadEnum(_reader, HIT_KIND_COUNT, _outCollision.secondHit);
}

[[nodiscard]] bool ReadDestroyed(Neuron::ByteReader& _reader, ShipDestroyed& _outDestroyed) noexcept
{
  return _reader.ReadUint32(_outDestroyed.tick) && _reader.ReadUint32(_outDestroyed.shipId) &&
         ReadVector(_reader, _outDestroyed.positionWorld) && ReadVector(_reader, _outDestroyed.velocityTilesPerSecond);
}

[[nodiscard]] bool ReadArrived(Neuron::ByteReader& _reader, ShipArrived& _outArrived) noexcept
{
  return _reader.ReadUint32(_outArrived.tick) && _reader.ReadUint32(_outArrived.shipId) && ReadVector(_reader, _outArrived.positionWorld);
}

/// A rock's size and ore, read only if the ore is some a rock can hold and the size is the one that ore makes it.
[[nodiscard]] bool ReadSizeAndOre(Neuron::ByteReader& _reader, RockSize& _outSize, int& _outOreLeft) noexcept
{
  RockSize size = RockSize::Large;
  std::uint32_t ore = 0;
  if (!ReadEnum(_reader, ROCK_SIZE_COUNT, size) || !_reader.ReadUint32(ore) || ore == 0 ||
      ore > static_cast<std::uint32_t>(ROCK_ORE_LARGE) || RockSizeForOre(static_cast<int>(ore)) != size)
  {
    return false;
  }
  _outSize = size;
  _outOreLeft = static_cast<int>(ore);
  return true;
}

[[nodiscard]] bool ReadRockEntered(Neuron::ByteReader& _reader, RockEntered& _outEntered) noexcept
{
  Rock& rock = _outEntered.rock;
  return _reader.ReadUint32(rock.id) && ReadSizeAndOre(_reader, rock.size, rock.oreLeft) && _reader.ReadUint32(rock.entryTick) &&
         ReadVector(_reader, rock.entryWorld);
}

[[nodiscard]] bool ReadRockChanged(Neuron::ByteReader& _reader, RockChanged& _outChanged) noexcept
{
  return _reader.ReadUint32(_outChanged.id) && ReadSizeAndOre(_reader, _outChanged.size, _outChanged.oreLeft);
}

[[nodiscard]] bool ReadRockGone(Neuron::ByteReader& _reader, RockGone& _outGone) noexcept
{
  return _reader.ReadUint32(_outGone.id);
}

/// Two bytes, low first, as the byte streams write wider numbers.
void WriteUint16(Neuron::ByteWriter& _writer, std::uint16_t _value)
{
  _writer.WriteUint8(static_cast<std::uint8_t>(_value & 0xFFu));
  _writer.WriteUint8(static_cast<std::uint8_t>(_value >> 8));
}

[[nodiscard]] bool ReadUint16(Neuron::ByteReader& _reader, std::uint16_t& _outValue) noexcept
{
  std::uint8_t low = 0;
  std::uint8_t high = 0;
  if (!_reader.ReadUint8(low) || !_reader.ReadUint8(high))
  {
    return false;
  }
  _outValue = static_cast<std::uint16_t>(low | (high << 8));
  return true;
}

/// A slot counts down only while its Miner has no ship, and never from further than a Miner's whole wait.
[[nodiscard]] bool ReadMinerSlot(Neuron::ByteReader& _reader, MinerSlot& _outSlot) noexcept
{
  return _reader.ReadUint32(_outSlot.shipId) && ReadUint16(_reader, _outSlot.respawnTicks) &&
         _outSlot.respawnTicks <= MINER_RESPAWN_TICKS && (_outSlot.shipId == 0 || _outSlot.respawnTicks == 0);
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

void ApplyRockRecords(const SectorSnapshot& _snapshot, std::vector<Rock>& _rocks)
{
  for (const RockEntered& entered : _snapshot.rocksEntered)
  {
    const auto known = std::ranges::find(_rocks, entered.rock.id, &Rock::id);
    if (known != _rocks.end())
    {
      *known = entered.rock;
    }
    else
    {
      _rocks.push_back(entered.rock);
    }
  }
  for (const RockChanged& changed : _snapshot.rocksChanged)
  {
    const auto known = std::ranges::find(_rocks, changed.id, &Rock::id);
    if (known != _rocks.end())
    {
      known->size = changed.size;
      known->oreLeft = changed.oreLeft;
    }
  }
  for (const RockGone& gone : _snapshot.rocksGone)
  {
    std::erase_if(_rocks, [&gone](const Rock& _rock) { return _rock.id == gone.id; });
  }
}

std::vector<std::byte> Encode(const ShipCommand& _command)
{
  Neuron::ByteWriter writer;
  writer.Reserve(SHIP_COMMAND_BYTES);
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::ShipCommand));
  writer.WriteUint32(_command.sequence);
  writer.WriteUint8(static_cast<std::uint8_t>(_command.throttle));
  writer.WriteUint8(static_cast<std::uint8_t>(_command.turn));
  writer.WriteBool(_command.fire);
  writer.WriteUint32(_command.viewTick);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const Hello& _hello)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::Hello));
  writer.WriteUint32(_hello.protocolVersion);
  _hello.playerId.Write(writer);
  return writer.TakeBytes();
}

EncodedShip EncodeShip(const SensedShip& _ship)
{
  Neuron::ByteWriter writer;
  writer.Reserve(SENSED_SHIP_BYTES);
  writer.WriteUint32(_ship.id);
  writer.WriteUint8(_ship.faction);
  writer.WriteUint8(static_cast<std::uint8_t>(_ship.shipClass));
  writer.WriteUint8(_ship.hullPercent);
  writer.WriteUint8(_ship.shieldPercent);
  WriteVector(writer, _ship.positionWorld);
  WriteVector(writer, _ship.velocityTilesPerSecond);
  WriteDirection(writer, _ship.facing);
  writer.WriteBool(_ship.thrusting);
  writer.WriteBool(_ship.ownedByYou);
  writer.WriteBool(_ship.mining);
  writer.WriteUint8(_ship.cargoOre);
  writer.WriteUint8(static_cast<std::uint8_t>(_ship.minerPhase));
  EncodedShip encoded{};
  std::ranges::copy_n(writer.Bytes().begin(), static_cast<std::ptrdiff_t>(SENSED_SHIP_BYTES), encoded.begin());
  return encoded;
}

std::vector<std::byte> Encode(const SectorSnapshot& _snapshot)
{
  std::vector<EncodedShip> ships;
  ships.reserve(_snapshot.ships.size());
  for (const SensedShip& ship : _snapshot.ships)
  {
    ships.push_back(EncodeShip(ship));
  }
  return Encode(_snapshot, ships);
}

std::vector<std::byte> Encode(const SectorSnapshot& _snapshot, std::span<const EncodedShip> _ships)
{
  Neuron::ByteWriter writer;
  writer.Reserve(SNAPSHOT_FIXED_BYTES + _ships.size() * SENSED_SHIP_BYTES + _snapshot.shotsFired.size() * SHOT_FIRED_BYTES +
                 _snapshot.shotsEnded.size() * SHOT_ENDED_BYTES + _snapshot.collisions.size() * COLLISION_BYTES +
                 _snapshot.destroyed.size() * DESTROYED_BYTES + _snapshot.arrived.size() * ARRIVED_BYTES +
                 _snapshot.rocksEntered.size() * ROCK_ENTERED_BYTES + _snapshot.rocksChanged.size() * ROCK_CHANGED_BYTES +
                 _snapshot.rocksGone.size() * ROCK_GONE_BYTES + _snapshot.minerSlots.size() * MINER_SLOT_BYTES);
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::SectorSnapshot));
  writer.WriteUint32(_snapshot.tick);
  writer.WriteUint32(_snapshot.lastAppliedSequence);
  writer.WriteUint32(_snapshot.ownShipId);
  WriteVector(writer, _snapshot.ownShip.positionWorld);
  WriteVector(writer, _snapshot.ownShip.velocityTilesPerSecond);
  WriteDirection(writer, _snapshot.ownShip.facing);
  writer.WriteFloat(_snapshot.ownShip.speedTilesPerSecond);
  writer.WriteFloat(_snapshot.ownShip.turnCooldownMs);
  writer.WriteUint8(_snapshot.ownLaserCooldownTicks);

  writer.WriteUint32(static_cast<std::uint32_t>(_ships.size()));
  for (const EncodedShip& ship : _ships)
  {
    writer.WriteBytes(ship);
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
    writer.WriteUint32(shot.targetId);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.collisions.size()));
  for (const ShipsCollided& collision : _snapshot.collisions)
  {
    writer.WriteUint32(collision.tick);
    writer.WriteUint32(collision.firstId);
    writer.WriteUint32(collision.secondId);
    WriteVector(writer, collision.positionWorld);
    writer.WriteUint8(static_cast<std::uint8_t>(collision.firstHit));
    writer.WriteUint8(static_cast<std::uint8_t>(collision.secondHit));
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.destroyed.size()));
  for (const ShipDestroyed& destroyed : _snapshot.destroyed)
  {
    writer.WriteUint32(destroyed.tick);
    writer.WriteUint32(destroyed.shipId);
    WriteVector(writer, destroyed.positionWorld);
    WriteVector(writer, destroyed.velocityTilesPerSecond);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.arrived.size()));
  for (const ShipArrived& arrived : _snapshot.arrived)
  {
    writer.WriteUint32(arrived.tick);
    writer.WriteUint32(arrived.shipId);
    WriteVector(writer, arrived.positionWorld);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.rocksEntered.size()));
  for (const RockEntered& entered : _snapshot.rocksEntered)
  {
    writer.WriteUint32(entered.rock.id);
    writer.WriteUint8(static_cast<std::uint8_t>(entered.rock.size));
    writer.WriteUint32(static_cast<std::uint32_t>(entered.rock.oreLeft));
    writer.WriteUint32(entered.rock.entryTick);
    WriteVector(writer, entered.rock.entryWorld);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.rocksChanged.size()));
  for (const RockChanged& changed : _snapshot.rocksChanged)
  {
    writer.WriteUint32(changed.id);
    writer.WriteUint8(static_cast<std::uint8_t>(changed.size));
    writer.WriteUint32(static_cast<std::uint32_t>(changed.oreLeft));
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.rocksGone.size()));
  for (const RockGone& gone : _snapshot.rocksGone)
  {
    writer.WriteUint32(gone.id);
  }
  writer.WriteUint32(static_cast<std::uint32_t>(_snapshot.minerSlots.size()));
  for (const MinerSlot& slot : _snapshot.minerSlots)
  {
    writer.WriteUint32(slot.shipId);
    WriteUint16(writer, slot.respawnTicks);
  }
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const Stockpile& _stockpile)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::Stockpile));
  writer.WriteUint32(_stockpile.ore);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const OrderRequest& _request)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::OrderRequest));
  writer.WriteUint32(_request.shipId);
  writer.WriteUint8(static_cast<std::uint8_t>(_request.order.kind));
  writer.WriteUint32(_request.order.rockId);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const StoryStatus& _status)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::StoryStatus));
  writer.WriteUint8(static_cast<std::uint8_t>(_status.step));
  writer.WriteUint8(_status.starbaseLit ? 1 : 0);
  return writer.TakeBytes();
}

std::vector<std::byte> Encode(const StoryRequest& _request)
{
  Neuron::ByteWriter writer;
  writer.WriteUint8(static_cast<std::uint8_t>(MessageKind::StoryRequest));
  writer.WriteUint8(static_cast<std::uint8_t>(_request.choice));
  return writer.TakeBytes();
}

std::optional<MessageKind> KindOf(std::span<const std::byte> _message) noexcept
{
  if (_message.empty())
  {
    return std::nullopt;
  }
  const auto kind = static_cast<std::uint8_t>(_message.front());
  if (kind < static_cast<std::uint8_t>(MessageKind::ShipCommand) || kind > static_cast<std::uint8_t>(MessageKind::StoryRequest))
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
      !reader.ReadBool(command.fire) || !reader.ReadUint32(command.viewTick) || !reader.IsComplete())
  {
    return false;
  }
  _outCommand = command;
  return true;
}

bool Decode(std::span<const std::byte> _message, Hello& _outHello) noexcept
{
  Neuron::ByteReader reader(_message);
  Hello hello;
  if (!ReadKind(reader, MessageKind::Hello) || !reader.ReadUint32(hello.protocolVersion) || !PlayerId::Read(reader, hello.playerId) ||
      !reader.IsComplete())
  {
    return false;
  }
  _outHello = hello;
  return true;
}

bool Decode(std::span<const std::byte> _message, SectorSnapshot& _outSnapshot)
{
  Neuron::ByteReader reader(_message);
  SectorSnapshot snapshot;
  ShipFlightState& own = snapshot.ownShip;
  if (!ReadKind(reader, MessageKind::SectorSnapshot) || !reader.ReadUint32(snapshot.tick) ||
      !reader.ReadUint32(snapshot.lastAppliedSequence) || !reader.ReadUint32(snapshot.ownShipId) ||
      !ReadVector(reader, own.positionWorld) || !ReadVector(reader, own.velocityTilesPerSecond) || !ReadFacing(reader, own.facing) ||
      !reader.ReadFloat(own.speedTilesPerSecond) || !reader.ReadFloat(own.turnCooldownMs) ||
      !reader.ReadUint8(snapshot.ownLaserCooldownTicks) || !ReadRecords(reader, SENSED_SHIP_BYTES, snapshot.ships, ReadShip) ||
      !ReadRecords(reader, SHOT_FIRED_BYTES, snapshot.shotsFired, ReadShotFired) ||
      !ReadRecords(reader, SHOT_ENDED_BYTES, snapshot.shotsEnded, ReadShotEnded) ||
      !ReadRecords(reader, COLLISION_BYTES, snapshot.collisions, ReadCollision) ||
      !ReadRecords(reader, DESTROYED_BYTES, snapshot.destroyed, ReadDestroyed) ||
      !ReadRecords(reader, ARRIVED_BYTES, snapshot.arrived, ReadArrived) ||
      !ReadRecords(reader, ROCK_ENTERED_BYTES, snapshot.rocksEntered, ReadRockEntered) ||
      !ReadRecords(reader, ROCK_CHANGED_BYTES, snapshot.rocksChanged, ReadRockChanged) ||
      !ReadRecords(reader, ROCK_GONE_BYTES, snapshot.rocksGone, ReadRockGone) ||
      !ReadRecords(reader, MINER_SLOT_BYTES, snapshot.minerSlots, ReadMinerSlot) ||
      snapshot.minerSlots.size() > static_cast<std::size_t>(MINERS_PER_PLAYER) || !reader.IsComplete())
  {
    return false;
  }
  _outSnapshot = std::move(snapshot);
  return true;
}

bool Decode(std::span<const std::byte> _message, Stockpile& _outStockpile) noexcept
{
  Neuron::ByteReader reader(_message);
  Stockpile stockpile;
  if (!ReadKind(reader, MessageKind::Stockpile) || !reader.ReadUint32(stockpile.ore) || !reader.IsComplete())
  {
    return false;
  }
  _outStockpile = stockpile;
  return true;
}

bool Decode(std::span<const std::byte> _message, OrderRequest& _outRequest) noexcept
{
  Neuron::ByteReader reader(_message);
  OrderRequest request;
  if (!ReadKind(reader, MessageKind::OrderRequest) || !reader.ReadUint32(request.shipId) ||
      !ReadEnum(reader, ORDER_KIND_COUNT, request.order.kind) || !reader.ReadUint32(request.order.rockId) || !reader.IsComplete() ||
      (request.order.kind == OrderKind::Dock && request.order.rockId != 0))
  {
    return false;
  }
  _outRequest = request;
  return true;
}

bool Decode(std::span<const std::byte> _message, StoryStatus& _outStatus) noexcept
{
  Neuron::ByteReader reader(_message);
  StoryStatus status;
  std::uint8_t lit = 0;
  if (!ReadKind(reader, MessageKind::StoryStatus) || !ReadEnum(reader, STORY_STEP_COUNT, status.step) || !reader.ReadUint8(lit) ||
      lit > 1 || !reader.IsComplete())
  {
    return false;
  }
  status.starbaseLit = lit == 1;
  _outStatus = status;
  return true;
}

bool Decode(std::span<const std::byte> _message, StoryRequest& _outRequest) noexcept
{
  Neuron::ByteReader reader(_message);
  StoryRequest request;
  if (!ReadKind(reader, MessageKind::StoryRequest) || !ReadEnum(reader, STORY_CHOICE_COUNT, request.choice) || !reader.IsComplete())
  {
    return false;
  }
  _outRequest = request;
  return true;
}

} // namespace Game
