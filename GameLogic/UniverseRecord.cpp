#include "pch.h"

#include "UniverseRecord.h"

#include "ByteReader.h"
#include "ByteWriter.h"
#include "Checksum.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>

namespace Game
{

namespace
{

/// Four letters as the little-endian word they are written as, so the file reads them in order.
[[nodiscard]] constexpr std::uint32_t Tag(std::string_view _letters) noexcept
{
  return static_cast<std::uint32_t>(_letters[0]) | static_cast<std::uint32_t>(_letters[1]) << 8 |
         static_cast<std::uint32_t>(_letters[2]) << 16 | static_cast<std::uint32_t>(_letters[3]) << 24;
}

constexpr std::uint32_t MAGIC = Tag("IOUD");
constexpr std::uint32_t TICK_SECTION = Tag("TICK");
constexpr std::uint32_t PLAYERS_SECTION = Tag("PLYR");
constexpr std::uint32_t DRONES_SECTION = Tag("DRON");
constexpr std::uint32_t BELT_SECTION = Tag("BELT");

constexpr std::size_t HEADER_BYTES = 12;      // magic, version, payload length
constexpr std::size_t CHECKSUM_BYTES = 4;     // after the payload
constexpr std::size_t SECTION_HEAD_BYTES = 8; // tag, length
constexpr std::size_t SHIP_RECORD_BYTES = 38; // destroyed, position, velocity, facing, speed, turn timer, hull, shield, respawn
constexpr std::size_t MINER_RECORD_BYTES = SHIP_RECORD_BYTES + 4 + 1 + 4; // ship, cargo, phase, order's rock
// id, faction, arrival, Frigate, stockpile, Miners, story step, story facts
constexpr std::size_t PLAYER_RECORD_BYTES =
  PlayerId::SIZE_BYTES + 1 + 8 + SHIP_RECORD_BYTES + 4 + MINERS_PER_PLAYER * MINER_RECORD_BYTES + 1 + 1;
constexpr std::uint8_t MINER_PHASE_COUNT = 4;
constexpr std::uint8_t STORY_STEP_COUNT = 9;

// The story's facts as one byte: one bit each, then a bit per Miner sent. Any other bit set is a damaged file.
constexpr std::uint8_t LEFT_SAFE_ZONE_BIT = 1U << 0;
constexpr std::uint8_t DESTROYED_SENTRY_BIT = 1U << 1;
constexpr std::uint8_t DELIVERED_ORE_BIT = 1U << 2;
constexpr unsigned FIRST_MINER_SENT_SHIFT = 3;
static_assert(FIRST_MINER_SENT_SHIFT + MINERS_PER_PLAYER <= 8, "the story's facts fit in one byte");
constexpr std::uint8_t STORY_FACT_BITS = static_cast<std::uint8_t>((1U << (FIRST_MINER_SENT_SHIFT + MINERS_PER_PLAYER)) - 1U);
constexpr std::size_t DRONE_RECORD_BYTES = SHIP_RECORD_BYTES;

void WriteVector(Neuron::ByteWriter& _writer, Neuron::WorldVector _vector)
{
  _writer.WriteFloat(_vector.x);
  _writer.WriteFloat(_vector.y);
}

void WriteShip(Neuron::ByteWriter& _writer, const ShipRecord& _ship)
{
  _writer.WriteBool(_ship.destroyed);
  WriteVector(_writer, _ship.flight.positionWorld);
  WriteVector(_writer, _ship.flight.velocityTilesPerSecond);
  _writer.WriteUint8(static_cast<std::uint8_t>(Neuron::DirectionNumber(_ship.flight.facing)));
  _writer.WriteFloat(_ship.flight.speedTilesPerSecond);
  _writer.WriteFloat(_ship.flight.turnCooldownMs);
  _writer.WriteFloat(_ship.hull);
  _writer.WriteFloat(_ship.shield);
  _writer.WriteUint32(_ship.respawnTicks);
}

void WriteMiner(Neuron::ByteWriter& _writer, const MinerRecord& _miner)
{
  WriteShip(_writer, _miner.ship);
  _writer.WriteUint32(static_cast<std::uint32_t>(_miner.cargoOre));
  _writer.WriteUint8(static_cast<std::uint8_t>(_miner.phase));
  _writer.WriteUint32(_miner.orderRockId);
}

/// A section: its tag, then its length, then what _writeBody writes.
template <typename Fn> void WriteSection(Neuron::ByteWriter& _writer, std::uint32_t _tag, Fn _writeBody)
{
  Neuron::ByteWriter body;
  _writeBody(body);
  _writer.WriteUint32(_tag);
  _writer.WriteUint32(static_cast<std::uint32_t>(body.Bytes().size()));
  _writer.WriteBytes(body.Bytes());
}

/// A float that is a number: a NaN or an infinity in a save is damage, and would spread through the simulation.
[[nodiscard]] bool ReadFinite(Neuron::ByteReader& _reader, float& _outValue) noexcept
{
  float value = 0.0f;
  if (!_reader.ReadFloat(value) || !std::isfinite(value))
  {
    return false;
  }
  _outValue = value;
  return true;
}

[[nodiscard]] bool ReadVector(Neuron::ByteReader& _reader, Neuron::WorldVector& _outVector) noexcept
{
  return ReadFinite(_reader, _outVector.x) && ReadFinite(_reader, _outVector.y);
}

[[nodiscard]] bool ReadShip(Neuron::ByteReader& _reader, ShipRecord& _outShip) noexcept
{
  std::uint8_t facing = 0;
  if (!_reader.ReadBool(_outShip.destroyed) || !ReadVector(_reader, _outShip.flight.positionWorld) ||
      !ReadVector(_reader, _outShip.flight.velocityTilesPerSecond) || !_reader.ReadUint8(facing) || facing < 1 ||
      facing > Neuron::DIRECTION_COUNT || !ReadFinite(_reader, _outShip.flight.speedTilesPerSecond) ||
      !ReadFinite(_reader, _outShip.flight.turnCooldownMs) || !ReadFinite(_reader, _outShip.hull) ||
      !ReadFinite(_reader, _outShip.shield) || !_reader.ReadUint32(_outShip.respawnTicks))
  {
    return false;
  }
  _outShip.flight.facing = static_cast<Neuron::Direction>(facing);
  return _outShip.hull >= 0.0f && _outShip.shield >= 0.0f;
}

/// A Miner, read only if its cargo fits its hold, its phase is one, and it is not cutting or on its way to a rock without a
/// MineOrder to name one.
[[nodiscard]] bool ReadMiner(Neuron::ByteReader& _reader, MinerRecord& _outMiner) noexcept
{
  std::uint32_t cargoOre = 0;
  std::uint8_t phase = 0;
  if (!ReadShip(_reader, _outMiner.ship) || !_reader.ReadUint32(cargoOre) || cargoOre > static_cast<std::uint32_t>(MINER_CAPACITY) ||
      !_reader.ReadUint8(phase) || phase >= MINER_PHASE_COUNT || !_reader.ReadUint32(_outMiner.orderRockId))
  {
    return false;
  }
  _outMiner.cargoOre = static_cast<int>(cargoOre);
  _outMiner.phase = static_cast<MinerPhase>(phase);
  return _outMiner.orderRockId != 0 || (_outMiner.phase != MinerPhase::ToRock && _outMiner.phase != MinerPhase::Mining);
}

[[nodiscard]] std::uint8_t StoryFacts(const StoryRecord& _story) noexcept
{
  std::uint32_t facts = (_story.leftSafeZone ? LEFT_SAFE_ZONE_BIT : 0U) | (_story.destroyedSentry ? DESTROYED_SENTRY_BIT : 0U) |
                        (_story.deliveredOre ? DELIVERED_ORE_BIT : 0U);
  for (std::size_t index = 0; index < _story.minerSent.size(); ++index)
  {
    facts |= _story.minerSent[index] ? 1U << (FIRST_MINER_SENT_SHIFT + index) : 0U;
  }
  return static_cast<std::uint8_t>(facts);
}

/// A story, read only if its step is one and no bit of its facts is one this version does not know.
[[nodiscard]] bool ReadStory(Neuron::ByteReader& _reader, StoryRecord& _outStory) noexcept
{
  std::uint8_t step = 0;
  std::uint8_t facts = 0;
  if (!_reader.ReadUint8(step) || step >= STORY_STEP_COUNT || !_reader.ReadUint8(facts) || (facts & ~STORY_FACT_BITS) != 0)
  {
    return false;
  }
  _outStory.step = static_cast<StoryStep>(step);
  _outStory.leftSafeZone = (facts & LEFT_SAFE_ZONE_BIT) != 0;
  _outStory.destroyedSentry = (facts & DESTROYED_SENTRY_BIT) != 0;
  _outStory.deliveredOre = (facts & DELIVERED_ORE_BIT) != 0;
  for (std::size_t index = 0; index < _outStory.minerSent.size(); ++index)
  {
    _outStory.minerSent[index] = (facts & (1U << (FIRST_MINER_SENT_SHIFT + index))) != 0;
  }
  return true;
}

[[nodiscard]] bool ReadPlayer(Neuron::ByteReader& _reader, PlayerRecord& _outPlayer) noexcept
{
  return PlayerId::Read(_reader, _outPlayer.id) && _reader.ReadUint8(_outPlayer.faction) && ReadVector(_reader, _outPlayer.arrivalWorld) &&
         ReadShip(_reader, _outPlayer.frigate) && _reader.ReadUint32(_outPlayer.stockpileOre) &&
         std::ranges::all_of(_outPlayer.miners, [&_reader](MinerRecord& _miner) { return ReadMiner(_reader, _miner); }) &&
         ReadStory(_reader, _outPlayer.story);
}

[[nodiscard]] bool ReadDrone(Neuron::ByteReader& _reader, DroneRecord& _outDrone) noexcept
{
  return ReadShip(_reader, _outDrone.ship);
}

[[nodiscard]] std::string SectionName(std::uint32_t _tag)
{
  std::string name;
  for (int shift = 0; shift < 32; shift += 8)
  {
    name.push_back(static_cast<char>((_tag >> shift) & 0xFFu));
  }
  return name;
}

/// Reads the section that starts at _offset in _payload, which must be _tag, hands its body to _readBody, which must read all
/// of it, and moves _offset past it. _outReason says what was wrong when it was not.
template <typename Fn>
[[nodiscard]] bool ReadSection(std::span<const std::byte> _payload, std::size_t& _offset, std::uint32_t _tag, Fn _readBody,
                               std::string& _outReason)
{
  Neuron::ByteReader head(_payload.subspan(_offset, std::min(SECTION_HEAD_BYTES, _payload.size() - _offset)));
  std::uint32_t tag = 0;
  std::uint32_t lengthBytes = 0;
  if (!head.ReadUint32(tag) || !head.ReadUint32(lengthBytes))
  {
    _outReason = "the universe ends where its " + SectionName(_tag) + " section should start";
    return false;
  }
  if (tag != _tag)
  {
    _outReason = "it has no " + SectionName(_tag) + " section where one should be";
    return false;
  }
  _offset += SECTION_HEAD_BYTES;
  if (lengthBytes > _payload.size() - _offset)
  {
    _outReason = "its " + SectionName(_tag) + " section runs past the end of the universe";
    return false;
  }
  Neuron::ByteReader body(_payload.subspan(_offset, lengthBytes));
  _offset += lengthBytes;
  if (!_readBody(body))
  {
    _outReason = "its " + SectionName(_tag) + " section is malformed";
    return false;
  }
  if (!body.IsComplete())
  {
    _outReason = "its " + SectionName(_tag) + " section is longer than what it holds";
    return false;
  }
  return true;
}

/// A record count, then that many records, each _recordBytes long: the count is checked against what is left before any
/// record is allocated.
template <typename T, typename Fn>
[[nodiscard]] bool ReadRecords(Neuron::ByteReader& _reader, std::size_t _recordBytes, std::vector<T>& _outRecords, Fn _readRecord)
{
  std::uint32_t count = 0;
  if (!_reader.ReadUint32(count) || count > _reader.RemainingBytes() / _recordBytes)
  {
    return false;
  }
  _outRecords.resize(count);
  return std::ranges::all_of(_outRecords, [&](T& _record) { return _readRecord(_reader, _record); });
}

} // namespace

std::vector<std::byte> EncodeUniverse(const UniverseRecord& _universe)
{
  Neuron::ByteWriter payload;
  payload.Reserve(4 * SECTION_HEAD_BYTES + 4 + 4 + _universe.players.size() * PLAYER_RECORD_BYTES + 4 +
                  _universe.drones.size() * DRONE_RECORD_BYTES);
  WriteSection(payload, TICK_SECTION, [&](Neuron::ByteWriter& _body) { _body.WriteUint32(_universe.tick); });
  WriteSection(payload, PLAYERS_SECTION,
               [&](Neuron::ByteWriter& _body)
               {
                 _body.WriteUint32(static_cast<std::uint32_t>(_universe.players.size()));
                 for (const PlayerRecord& player : _universe.players)
                 {
                   player.id.Write(_body);
                   _body.WriteUint8(player.faction);
                   WriteVector(_body, player.arrivalWorld);
                   WriteShip(_body, player.frigate);
                   _body.WriteUint32(player.stockpileOre);
                   for (const MinerRecord& miner : player.miners)
                   {
                     WriteMiner(_body, miner);
                   }
                   _body.WriteUint8(static_cast<std::uint8_t>(player.story.step));
                   _body.WriteUint8(StoryFacts(player.story));
                 }
               });
  WriteSection(payload, DRONES_SECTION,
               [&](Neuron::ByteWriter& _body)
               {
                 _body.WriteUint32(static_cast<std::uint32_t>(_universe.drones.size()));
                 for (const DroneRecord& drone : _universe.drones)
                 {
                   WriteShip(_body, drone.ship);
                 }
               });
  WriteSection(payload, BELT_SECTION, [&](Neuron::ByteWriter& _body) { EncodeBelt(_body, _universe.belt); });

  Neuron::ByteWriter file;
  file.Reserve(HEADER_BYTES + payload.Bytes().size() + CHECKSUM_BYTES);
  file.WriteUint32(MAGIC);
  file.WriteUint32(UNIVERSE_FORMAT_VERSION);
  file.WriteUint32(static_cast<std::uint32_t>(payload.Bytes().size()));
  file.WriteBytes(payload.Bytes());
  file.WriteUint32(Neuron::Crc32(file.Bytes()));
  return file.TakeBytes();
}

bool DecodeUniverse(std::span<const std::byte> _bytes, UniverseRecord& _outUniverse, std::string& _outReason)
{
  // The header and the checksum first: nothing in the payload is read until the file is known to be whole.
  if (_bytes.size() < HEADER_BYTES + CHECKSUM_BYTES)
  {
    _outReason = "it is " + std::to_string(_bytes.size()) + " bytes long, too short to be a universe";
    return false;
  }
  Neuron::ByteReader header(_bytes.first(HEADER_BYTES));
  std::uint32_t magic = 0;
  std::uint32_t version = 0;
  std::uint32_t payloadBytes = 0;
  static_cast<void>(header.ReadUint32(magic) && header.ReadUint32(version) && header.ReadUint32(payloadBytes));
  if (magic != MAGIC)
  {
    _outReason = "it is not a universe file: it does not start with IOUD";
    return false;
  }
  if (version != UNIVERSE_FORMAT_VERSION)
  {
    _outReason = "it is in format version " + std::to_string(version) + ", and this build reads only version " +
                 std::to_string(UNIVERSE_FORMAT_VERSION);
    return false;
  }
  const std::size_t wholeBytes = _bytes.size() - HEADER_BYTES - CHECKSUM_BYTES;
  if (payloadBytes != wholeBytes)
  {
    _outReason = "it says it holds " + std::to_string(payloadBytes) + " bytes of universe data but holds " + std::to_string(wholeBytes) +
                 (payloadBytes > wholeBytes ? ": it was cut short" : ": it has bytes it should not");
    return false;
  }
  Neuron::ByteReader checksumReader(_bytes.last(CHECKSUM_BYTES));
  std::uint32_t checksum = 0;
  static_cast<void>(checksumReader.ReadUint32(checksum));
  if (checksum != Neuron::Crc32(_bytes.first(_bytes.size() - CHECKSUM_BYTES)))
  {
    _outReason = "its checksum does not match its contents: it is damaged";
    return false;
  }

  const std::span<const std::byte> payload = _bytes.subspan(HEADER_BYTES, payloadBytes);
  std::size_t offset = 0;
  UniverseRecord universe;
  if (!ReadSection(
        payload, offset, TICK_SECTION, [&](Neuron::ByteReader& _body) { return _body.ReadUint32(universe.tick); }, _outReason) ||
      !ReadSection(
        payload, offset, PLAYERS_SECTION,
        [&](Neuron::ByteReader& _body) { return ReadRecords(_body, PLAYER_RECORD_BYTES, universe.players, ReadPlayer); }, _outReason) ||
      !ReadSection(
        payload, offset, DRONES_SECTION,
        [&](Neuron::ByteReader& _body) { return ReadRecords(_body, DRONE_RECORD_BYTES, universe.drones, ReadDrone); }, _outReason) ||
      !ReadSection(payload, offset, BELT_SECTION, [&](Neuron::ByteReader& _body) { return DecodeBelt(_body, universe.belt); }, _outReason))
  {
    return false;
  }
  if (offset != payload.size())
  {
    _outReason = "it has bytes after its last section";
    return false;
  }

  // The belt runs on the universe's tick: every rock in it entered by then. One from later would be out of step with the ships.
  if (std::ranges::any_of(universe.belt.rocks, [&universe](const Rock& _rock) { return _rock.entryTick > universe.tick; }))
  {
    _outReason = "its belt holds a rock that enters after the universe's tick";
    return false;
  }

  std::vector<PlayerId> ids;
  ids.reserve(universe.players.size());
  for (const PlayerRecord& player : universe.players)
  {
    if (player.id.IsNil())
    {
      _outReason = "it holds a player with the nil id";
      return false;
    }
    ids.push_back(player.id);
  }
  std::ranges::sort(ids);
  if (const auto twice = std::ranges::adjacent_find(ids); twice != ids.end())
  {
    _outReason = "it holds player " + twice->Hex() + " twice";
    return false;
  }
  _outUniverse = std::move(universe);
  return true;
}

} // namespace Game
