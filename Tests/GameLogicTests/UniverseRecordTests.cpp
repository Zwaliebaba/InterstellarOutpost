#include "pch.h"

#include "ByteWriter.h"
#include "Checksum.h"
#include "UniverseRecord.h"

#include <array>
#include <bit>
#include <limits>
#include <string>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

[[nodiscard]] Game::PlayerId IdEndingIn(std::uint8_t _last)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  bytes[0] = std::byte{0xA5};
  bytes[15] = static_cast<std::byte>(_last);
  return Game::PlayerId::FromBytes(bytes);
}

/// A universe with every field set to something other than its default, and values a careless encoding would get wrong.
[[nodiscard]] Game::UniverseRecord FullUniverse()
{
  Game::UniverseRecord universe;
  universe.tick = 0xFEDCBA98u;

  Game::PlayerRecord flying;
  flying.id = IdEndingIn(2);
  flying.faction = 7;
  flying.arrivalWorld = {-30.25f, 24.5f};
  flying.frigate.flight = {{23.7f, -0.1f}, {-4.0f, 1.0e-7f}, Neuron::Direction::D29, 3.25f, 12.5f};
  flying.frigate.hull = 61.5f;
  flying.frigate.shield = 0.125f;
  flying.stockpileOre = 0xFFFFFFF0u;
  flying.miners[0].ship.flight = {{50.5f, -3.25f}, {0.0f, 2.0f}, Neuron::Direction::D17, 2.0f, 45.0f};
  flying.miners[0].ship.hull = 12.5f;
  flying.miners[0].ship.shield = 20.0f;
  flying.miners[0].cargoOre = Game::MINER_CAPACITY;
  flying.miners[0].phase = Game::MinerPhase::Hauling;
  flying.miners[0].orderRockId = 0xFFFFFFFEu;
  flying.miners[1].ship.flight.positionWorld = {44.0f, -1.5f};
  flying.miners[1].ship.flight.facing = Neuron::Direction::D45;
  flying.miners[1].ship.destroyed = true;
  flying.miners[1].ship.respawnTicks = 899;
  flying.miners[1].phase = Game::MinerPhase::Docked;
  flying.miners[1].orderRockId = 3;
  flying.story = {Game::StoryStep::SendSecondMiner, true, true, {true, false}, false};
  universe.players.push_back(flying);

  Game::PlayerRecord waiting;
  waiting.id = IdEndingIn(1);
  waiting.faction = Game::PLAYER_FACTION;
  waiting.arrivalWorld = {24.0f, 24.0f};
  waiting.frigate.flight.positionWorld = {1.0e9f, -1.0e-30f};
  waiting.frigate.flight.facing = Neuron::Direction::D61;
  waiting.frigate.destroyed = true;
  waiting.frigate.respawnTicks = 0xFFFFFFFFu;
  waiting.miners[0].ship.hull = 60.0f;
  waiting.miners[0].cargoOre = 37;
  waiting.miners[0].phase = Game::MinerPhase::Mining;
  waiting.miners[0].orderRockId = 8;
  waiting.miners[1].phase = Game::MinerPhase::ToRock;
  waiting.miners[1].orderRockId = 1;
  waiting.story = {Game::StoryStep::DeliverOre, false, true, {false, true}, true};
  universe.players.push_back(waiting);

  Game::DroneRecord drone;
  drone.ship.flight = {{40.0f, 5.5f}, {0.0f, -8.0f}, Neuron::Direction::D1, 8.0f, 0.0f};
  drone.ship.hull = 60.0f;
  universe.drones.push_back(drone);
  Game::DroneRecord wreck;
  wreck.ship.destroyed = true;
  wreck.ship.respawnTicks = 17;
  wreck.ship.flight.facing = Neuron::Direction::D9;
  universe.drones.push_back(wreck);

  universe.belt.randomState = 0x0123'4567'89AB'CDEFULL;
  universe.belt.nextRockId = 9;
  universe.belt.nextRefillTick = universe.tick + 7;
  universe.belt.rocks.push_back({3, Game::RockSize::Medium, 150, universe.tick - 2000, {40.125f, -2.5f}});
  universe.belt.rocks.push_back({8, Game::RockSize::Small, 1, universe.tick, {34.0f, -5.75f}});
  return universe;
}

void AssertSameBits(float _expected, float _actual)
{
  Assert::AreEqual(std::bit_cast<std::uint32_t>(_expected), std::bit_cast<std::uint32_t>(_actual));
}

void AssertSameShip(const Game::ShipRecord& _expected, const Game::ShipRecord& _actual)
{
  AssertSameBits(_expected.flight.positionWorld.x, _actual.flight.positionWorld.x);
  AssertSameBits(_expected.flight.positionWorld.y, _actual.flight.positionWorld.y);
  AssertSameBits(_expected.flight.velocityTilesPerSecond.x, _actual.flight.velocityTilesPerSecond.x);
  AssertSameBits(_expected.flight.velocityTilesPerSecond.y, _actual.flight.velocityTilesPerSecond.y);
  Assert::IsTrue(_expected.flight.facing == _actual.flight.facing);
  AssertSameBits(_expected.flight.speedTilesPerSecond, _actual.flight.speedTilesPerSecond);
  AssertSameBits(_expected.flight.turnCooldownMs, _actual.flight.turnCooldownMs);
  AssertSameBits(_expected.hull, _actual.hull);
  AssertSameBits(_expected.shield, _actual.shield);
  Assert::AreEqual(_expected.destroyed, _actual.destroyed);
  Assert::AreEqual(_expected.respawnTicks, _actual.respawnTicks);
}

/// The checksum recomputed over a file whose bytes a test has changed, so the change is what the decoder sees.
void Reseal(std::vector<std::byte>& _file)
{
  const std::uint32_t checksum = Neuron::Crc32(std::span(_file).first(_file.size() - 4));
  for (std::size_t index = 0; index < 4; ++index)
  {
    _file[_file.size() - 4 + index] = static_cast<std::byte>((checksum >> (index * 8)) & 0xFFu);
  }
}

void SetUint32(std::vector<std::byte>& _file, std::size_t _offset, std::uint32_t _value)
{
  for (std::size_t index = 0; index < 4; ++index)
  {
    _file[_offset + index] = static_cast<std::byte>((_value >> (index * 8)) & 0xFFu);
  }
}

/// Decodes _file, expects it refused, and returns the reason; a refusal leaves the output untouched.
[[nodiscard]] std::string Refusal(const std::vector<std::byte>& _file)
{
  Game::UniverseRecord untouched;
  untouched.tick = 77;
  std::string reason;
  Assert::IsFalse(Game::DecodeUniverse(_file, untouched, reason));
  Assert::IsFalse(reason.empty());
  Assert::AreEqual(77u, untouched.tick);
  return reason;
}

constexpr std::size_t HEADER_BYTES = 12;
constexpr std::size_t TICK_SECTION_BYTES = 8 + 4;
constexpr std::size_t PLAYERS_COUNT_OFFSET = HEADER_BYTES + TICK_SECTION_BYTES + 8; // the players' count, after their head
constexpr std::size_t FULL_BELT_SECTION_BYTES = 8 + 20 + 2 * 21;                    // FullUniverse's BELT: head, belt header, two rocks

} // namespace

TEST_CLASS(UniverseRecordTests)
{
public:
  TEST_METHOD(EveryFieldRoundTripsExactly)
  {
    const Game::UniverseRecord universe = FullUniverse();
    const std::vector<std::byte> file = Game::EncodeUniverse(universe);
    Game::UniverseRecord read;
    std::string reason;
    Assert::IsTrue(Game::DecodeUniverse(file, read, reason));
    Assert::AreEqual(universe.tick, read.tick);
    Assert::AreEqual(universe.players.size(), read.players.size());
    for (std::size_t index = 0; index < universe.players.size(); ++index)
    {
      Assert::IsTrue(universe.players[index].id == read.players[index].id);
      Assert::AreEqual(universe.players[index].faction, read.players[index].faction);
      AssertSameBits(universe.players[index].arrivalWorld.x, read.players[index].arrivalWorld.x);
      AssertSameBits(universe.players[index].arrivalWorld.y, read.players[index].arrivalWorld.y);
      AssertSameShip(universe.players[index].frigate, read.players[index].frigate);
      Assert::AreEqual(universe.players[index].stockpileOre, read.players[index].stockpileOre);
      Assert::IsTrue(universe.players[index].story == read.players[index].story);
      for (std::size_t minerIndex = 0; minerIndex < Game::MINERS_PER_PLAYER; ++minerIndex)
      {
        const Game::MinerRecord& expected = universe.players[index].miners[minerIndex];
        const Game::MinerRecord& actual = read.players[index].miners[minerIndex];
        AssertSameShip(expected.ship, actual.ship);
        Assert::AreEqual(expected.cargoOre, actual.cargoOre);
        Assert::IsTrue(expected.phase == actual.phase);
        Assert::AreEqual(expected.orderRockId, actual.orderRockId);
      }
    }
    Assert::AreEqual(universe.drones.size(), read.drones.size());
    for (std::size_t index = 0; index < universe.drones.size(); ++index)
    {
      AssertSameShip(universe.drones[index].ship, read.drones[index].ship);
    }
    Assert::AreEqual(universe.belt.randomState, read.belt.randomState);
    Assert::AreEqual(universe.belt.nextRockId, read.belt.nextRockId);
    Assert::AreEqual(universe.belt.nextRefillTick, read.belt.nextRefillTick);
    Assert::AreEqual(universe.belt.rocks.size(), read.belt.rocks.size());
    for (std::size_t index = 0; index < universe.belt.rocks.size(); ++index)
    {
      const Game::Rock& expected = universe.belt.rocks[index];
      const Game::Rock& actual = read.belt.rocks[index];
      Assert::AreEqual(expected.id, actual.id);
      Assert::IsTrue(expected.size == actual.size);
      Assert::AreEqual(expected.oreLeft, actual.oreLeft);
      Assert::AreEqual(expected.entryTick, actual.entryTick);
      AssertSameBits(expected.entryWorld.x, actual.entryWorld.x);
      AssertSameBits(expected.entryWorld.y, actual.entryWorld.y);
    }
  }

  TEST_METHOD(TheLayoutIsTheOneTheHeaderDescribes)
  {
    // Header 12, TICK 8 + 4, PLYR 8 + 4 + 163 a player (63 for the id, faction, arrival point and Frigate, 4 for the stockpile,
    // 47 for each Miner: its ship, cargo, phase and order, and 2 for the story: its step and its facts), DRON 8 + 4 + 38 a
    // drone, BELT 8 + 20 + 21 a rock, checksum 4.
    const std::vector<std::byte> file = Game::EncodeUniverse(FullUniverse());
    Assert::AreEqual(std::size_t{12 + 12 + (12 + 2 * 163) + (12 + 2 * 38) + (28 + 2 * 21) + 4}, file.size());
    Assert::IsTrue(file[file.size() - 4 - FULL_BELT_SECTION_BYTES] == std::byte{'B'});
    Assert::IsTrue(file[0] == std::byte{'I'} && file[1] == std::byte{'O'} && file[2] == std::byte{'U'} && file[3] == std::byte{'D'});
    Assert::IsTrue(file[4] == std::byte{Game::UNIVERSE_FORMAT_VERSION});
    Assert::IsTrue(file[HEADER_BYTES] == std::byte{'T'});
    const std::vector<std::byte> empty = Game::EncodeUniverse(Game::UniverseRecord{});
    Assert::AreEqual(std::size_t{12 + 12 + 12 + 12 + 28 + 4}, empty.size());
    Game::UniverseRecord read;
    std::string reason;
    Assert::IsTrue(Game::DecodeUniverse(empty, read, reason));
    Assert::IsTrue(read.players.empty() && read.drones.empty());
  }

  TEST_METHOD(AWrongMagicIsRefused)
  {
    std::vector<std::byte> file = Game::EncodeUniverse(FullUniverse());
    file[0] = std::byte{'X'};
    Reseal(file);
    Assert::IsTrue(Refusal(file).find("not a universe file") != std::string::npos);
  }

  TEST_METHOD(AnUnknownVersionIsRefused)
  {
    std::vector<std::byte> file = Game::EncodeUniverse(FullUniverse());
    SetUint32(file, 4, Game::UNIVERSE_FORMAT_VERSION + 1);
    Reseal(file);
    // The reason names the file's version and the one this build reads.
    const std::string reason = Refusal(file);
    Assert::IsTrue(reason.find("version " + std::to_string(Game::UNIVERSE_FORMAT_VERSION + 1)) != std::string::npos);
    Assert::IsTrue(reason.find("only version " + std::to_string(Game::UNIVERSE_FORMAT_VERSION)) != std::string::npos);
  }

  TEST_METHOD(AnyFlippedBitIsRefusedByTheChecksum)
  {
    const std::vector<std::byte> whole = Game::EncodeUniverse(FullUniverse());
    // Past the header, whose own checks would catch a flip there first, every bit of the payload and the checksum.
    for (std::size_t index = HEADER_BYTES; index < whole.size(); ++index)
    {
      for (int bit = 0; bit < 8; ++bit)
      {
        std::vector<std::byte> file = whole;
        file[index] ^= static_cast<std::byte>(1u << bit);
        Assert::IsTrue(Refusal(file).find("checksum") != std::string::npos);
      }
    }
  }

  TEST_METHOD(ATruncatedOrOverLongFileIsRefused)
  {
    const std::vector<std::byte> whole = Game::EncodeUniverse(FullUniverse());
    for (std::size_t length = 0; length < whole.size(); ++length)
    {
      static_cast<void>(Refusal(std::vector<std::byte>(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(length))));
    }
    std::vector<std::byte> longer = whole;
    longer.push_back(std::byte{0});
    Assert::IsTrue(Refusal(longer).find("bytes it should not") != std::string::npos);
  }

  TEST_METHOD(AnOverLongOrTruncatedPayloadIsRefusedEvenWithAGoodChecksum)
  {
    // A section that says it is longer than what it holds, sealed with a checksum that matches: the length is checked.
    const std::vector<std::byte> whole = Game::EncodeUniverse(Game::UniverseRecord{});
    {
      std::vector<std::byte> file = whole;
      file.insert(file.end() - 4, std::byte{0}); // one byte more in the payload, after the last section
      SetUint32(file, 8, static_cast<std::uint32_t>(file.size() - HEADER_BYTES - 4));
      Reseal(file);
      Assert::IsTrue(Refusal(file).find("after its last section") != std::string::npos);
    }
    {
      std::vector<std::byte> file = whole;
      file.insert(file.begin() + static_cast<std::ptrdiff_t>(HEADER_BYTES + TICK_SECTION_BYTES), std::byte{0}); // inside TICK
      SetUint32(file, HEADER_BYTES + 4, 5);                                                                     // TICK says 5
      SetUint32(file, 8, static_cast<std::uint32_t>(file.size() - HEADER_BYTES - 4));
      Reseal(file);
      Assert::IsTrue(Refusal(file).find("longer than what it holds") != std::string::npos);
    }
    {
      std::vector<std::byte> file = whole;
      SetUint32(file, HEADER_BYTES + 4, 1000); // TICK says it runs far past the end
      Reseal(file);
      Assert::IsTrue(Refusal(file).find("runs past the end") != std::string::npos);
    }
  }

  TEST_METHOD(ACountThatCannotBeThereIsRefusedBeforeAnythingIsAllocated)
  {
    std::vector<std::byte> file = Game::EncodeUniverse(FullUniverse());
    SetUint32(file, PLAYERS_COUNT_OFFSET, 0xFFFFFFFFu); // four billion players, in a file of two
    Reseal(file);
    Assert::IsTrue(Refusal(file).find("PLYR") != std::string::npos);
    std::vector<std::byte> rocks = Game::EncodeUniverse(FullUniverse());
    SetUint32(rocks, rocks.size() - 4 - FULL_BELT_SECTION_BYTES + 8 + 16, 0xFFFFFFFFu); // four billion rocks, in a belt of two
    Reseal(rocks);
    Assert::IsTrue(Refusal(rocks).find("BELT") != std::string::npos);
  }

  TEST_METHOD(ValuesOutOfRangeAreRefused)
  {
    const auto withFirstPlayer = [](auto _change)
    {
      Game::UniverseRecord universe = FullUniverse();
      _change(universe.players[0]);
      return Game::EncodeUniverse(universe);
    };
    const float notANumber = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    static_cast<void>(Refusal(withFirstPlayer([&](Game::PlayerRecord& _player) { _player.frigate.flight.positionWorld.x = notANumber; })));
    static_cast<void>(Refusal(withFirstPlayer([&](Game::PlayerRecord& _player) { _player.arrivalWorld.y = infinity; })));
    static_cast<void>(Refusal(withFirstPlayer([](Game::PlayerRecord& _player) { _player.frigate.hull = -1.0f; })));
    static_cast<void>(Refusal(withFirstPlayer([](Game::PlayerRecord& _player) { _player.frigate.shield = -0.5f; })));
    // A facing of none, written by hand: the encoder cannot express one.
    std::vector<std::byte> file = Game::EncodeUniverse(FullUniverse());
    const std::size_t facingOffset = PLAYERS_COUNT_OFFSET + 4 + 16 + 1 + 8 + 1 + 8 + 8; // first player's Frigate's facing
    Assert::IsTrue(file[facingOffset] == std::byte{29});                                // D29, as FullUniverse set it
    file[facingOffset] = std::byte{0};
    Reseal(file);
    static_cast<void>(Refusal(file));
    file[facingOffset] = std::byte{65};
    Reseal(file);
    static_cast<void>(Refusal(file));

    // A Miner's hold fuller than full, a cutting Miner whose order names no rock, and a phase of none, written by hand.
    static_cast<void>(Refusal(withFirstPlayer([](Game::PlayerRecord& _player) { _player.miners[0].cargoOre = Game::MINER_CAPACITY + 1; })));
    static_cast<void>(Refusal(withFirstPlayer(
      [](Game::PlayerRecord& _player)
      {
        _player.miners[1].phase = Game::MinerPhase::Mining;
        _player.miners[1].orderRockId = 0;
      })));
    std::vector<std::byte> phaseless = Game::EncodeUniverse(FullUniverse());
    const std::size_t phaseOffset = PLAYERS_COUNT_OFFSET + 4 + 63 + 4 + 38 + 4; // first player's first Miner's phase
    Assert::IsTrue(phaseless[phaseOffset] == std::byte{3});                     // Hauling, as FullUniverse set it
    phaseless[phaseOffset] = std::byte{4};
    Reseal(phaseless);
    static_cast<void>(Refusal(phaseless));

    // A story step past Done, and a fact this version does not know, written by hand.
    std::vector<std::byte> storyless = Game::EncodeUniverse(FullUniverse());
    const std::size_t stepOffset = PLAYERS_COUNT_OFFSET + 4 + 161; // first player's story step, then its facts
    Assert::IsTrue(storyless[stepOffset] == std::byte{6});         // SendSecondMiner, as FullUniverse set it
    Assert::IsTrue(storyless[stepOffset + 1] == std::byte{0x0B});  // left the safe zone, destroyed a sentry, first Miner sent
    storyless[stepOffset] = std::byte{9};
    Reseal(storyless);
    static_cast<void>(Refusal(storyless));
    storyless[stepOffset] = std::byte{6};
    storyless[stepOffset + 1] = std::byte{0x2B};
    Reseal(storyless);
    static_cast<void>(Refusal(storyless));
  }

  TEST_METHOD(ANilOrRepeatedPlayerIdIsRefused)
  {
    Game::UniverseRecord nil = FullUniverse();
    nil.players[1].id = Game::NO_PLAYER;
    Assert::IsTrue(Refusal(Game::EncodeUniverse(nil)).find("nil") != std::string::npos);

    Game::UniverseRecord twice = FullUniverse();
    twice.players.push_back(twice.players[0]);
    Assert::IsTrue(Refusal(Game::EncodeUniverse(twice)).find(twice.players[0].id.Hex()) != std::string::npos);
  }

  TEST_METHOD(ABeltThatIsUnsoundOrAheadOfTheTickIsRefused)
  {
    // What DecodeBelt refuses is refused, named by its section.
    Game::UniverseRecord unsound = FullUniverse();
    unsound.belt.rocks[0].entryWorld.x = std::numeric_limits<float>::quiet_NaN();
    Assert::IsTrue(Refusal(Game::EncodeUniverse(unsound)).find("BELT") != std::string::npos);
    Game::UniverseRecord misnamed = FullUniverse();
    misnamed.belt.rocks[1].id = misnamed.belt.nextRockId;
    Assert::IsTrue(Refusal(Game::EncodeUniverse(misnamed)).find("BELT") != std::string::npos);

    // The belt's ticks are the universe's: a rock that enters after the tick is refused, and one that enters on it is not.
    Game::UniverseRecord early = FullUniverse();
    early.belt.rocks[1].entryTick = early.tick + 1;
    Assert::IsTrue(Refusal(Game::EncodeUniverse(early)).find("after the universe's tick") != std::string::npos);
    Game::UniverseRecord read;
    std::string reason;
    Assert::IsTrue(Game::DecodeUniverse(Game::EncodeUniverse(FullUniverse()), read, reason)); // its last rock enters on the tick

    // A universe with no belt, as the store wrote before the belt was kept, is refused, not read as an empty belt.
    std::vector<std::byte> beltless = Game::EncodeUniverse(FullUniverse());
    beltless.erase(beltless.end() - 4 - static_cast<std::ptrdiff_t>(FULL_BELT_SECTION_BYTES), beltless.end() - 4);
    SetUint32(beltless, 8, static_cast<std::uint32_t>(beltless.size() - HEADER_BYTES - 4));
    Reseal(beltless);
    Assert::IsTrue(Refusal(beltless).find("where its BELT section should start") != std::string::npos);
  }
};

} // namespace GameLogicTests
