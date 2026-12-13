#include "pch.h"

#include "AsteroidBelt.h"
#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "MiningTuning.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <utility>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

void AssertSameBits(float _expected, float _actual)
{
  Assert::AreEqual(std::bit_cast<std::uint32_t>(_expected), std::bit_cast<std::uint32_t>(_actual));
}

void AssertSameBits(Neuron::WorldVector _expected, Neuron::WorldVector _actual)
{
  AssertSameBits(_expected.x, _actual.x);
  AssertSameBits(_expected.y, _actual.y);
}

/// A snapshot with one of everything, every field set to something other than its default.
Game::SectorSnapshot FullSnapshot()
{
  Game::SectorSnapshot snapshot;
  snapshot.tick = 123456u;
  snapshot.lastAppliedSequence = 0xFFFFFFF0u;
  snapshot.ownShipId = 7u;
  snapshot.ownShip = {{23.7f, -0.1f}, {-4.0f, 1.0e-7f}, Neuron::Direction::D29, 3.25f, 12.5f};
  snapshot.ownLaserCooldownTicks = 11;

  Game::SensedShip ship;
  ship.id = 7u;
  ship.faction = Game::ENEMY_FACTION;
  ship.shipClass = Game::ShipClass::Destroyer;
  ship.hullPercent = 33;
  ship.shieldPercent = 0;
  ship.positionWorld = {-100.5f, 2000.25f};
  ship.velocityTilesPerSecond = {0.5f, -0.25f};
  ship.facing = Neuron::Direction::D61;
  ship.thrusting = true;
  Game::SensedShip miner;
  miner.id = 8u;
  miner.shipClass = Game::ShipClass::Miner;
  miner.facing = Neuron::Direction::D9;
  miner.ownedByYou = true;
  miner.mining = true;
  miner.cargoOre = Game::MINER_CAPACITY;
  miner.minerPhase = Game::MinerPhase::Hauling;
  snapshot.ships = {ship, Game::SensedShip{}, miner};

  snapshot.shotsFired = {{123455u, 0xFFFFFFFFu, 7u, 99u, {3.5f, 4.25f}, Neuron::Direction::D5}};
  snapshot.shotsEnded = {{123456u, 41u, {26.9f, 21.0f}, Game::ShotEndReason::Station, 0u},
                         {123450u, 40u, {-1.0f, 47.9f}, Game::ShotEndReason::Expired, 0u},
                         {123451u, 39u, {5.5f, 6.5f}, Game::ShotEndReason::Shield, 9u},
                         {123452u, 38u, {7.5f, -8.5f}, Game::ShotEndReason::Hull, 0xFFFFFFFEu}};
  snapshot.collisions = {{123453u, 7u, 9u, {30.5f, 31.25f}, Game::HitKind::Shield, Game::HitKind::Hull}};
  snapshot.destroyed = {{123454u, 9u, {-3.5f, 1.0e9f}, {2.0f, -4.0f}}};
  snapshot.arrived = {{123455u, 11u, {24.0f, 24.0f}}};
  snapshot.minerSlots = {{8u, std::uint16_t{0}}, {0u, static_cast<std::uint16_t>(Game::MINER_RESPAWN_TICKS)}};
  return snapshot;
}

/// Where the count of sensed ships starts: kind, tick, sequence, own id, then the own ship's position, velocity, facing,
/// speed and turn timer, and the own gun's cooldown.
constexpr std::size_t SHIP_COUNT_OFFSET = 1 + 4 + 4 + 4 + 8 + 8 + 1 + 4 + 4 + 1;

} // namespace

TEST_CLASS(FlightProtocolTests)
{
public:
  TEST_METHOD(EveryCommandRoundTrips)
  {
    for (const Game::ThrottleInput throttle : {Game::ThrottleInput::Hold, Game::ThrottleInput::Raise, Game::ThrottleInput::Lower})
    {
      for (const Game::TurnInput turn : {Game::TurnInput::None, Game::TurnInput::Left, Game::TurnInput::Right})
      {
        for (const bool fire : {false, true})
        {
          const Game::ShipCommand sent{0xABCDEF01u, throttle, turn, fire, 0x12345678u};
          Game::ShipCommand received{0u, Game::ThrottleInput::Lower, Game::TurnInput::Right, !fire, 0u};
          const std::vector<std::byte> bytes = Game::Encode(sent);
          Assert::AreEqual(std::size_t{1 + 4 + 1 + 1 + 1 + 4}, bytes.size()); // kind, sequence, throttle, turn, fire, view tick
          Assert::IsTrue(Game::Decode(bytes, received));
          Assert::AreEqual(sent.sequence, received.sequence);
          Assert::IsTrue(received.throttle == sent.throttle);
          Assert::IsTrue(received.turn == sent.turn);
          Assert::AreEqual(sent.fire, received.fire);
          Assert::AreEqual(sent.viewTick, received.viewTick);
        }
      }
    }
  }

  TEST_METHOD(SectorSnapshotsRoundTripExactly)
  {
    const Game::SectorSnapshot sent = FullSnapshot();
    Game::SectorSnapshot received;
    Assert::IsTrue(Game::Decode(Game::Encode(sent), received));

    Assert::AreEqual(sent.tick, received.tick);
    Assert::AreEqual(sent.lastAppliedSequence, received.lastAppliedSequence);
    Assert::AreEqual(sent.ownShipId, received.ownShipId);
    AssertSameBits(sent.ownShip.positionWorld, received.ownShip.positionWorld);
    AssertSameBits(sent.ownShip.velocityTilesPerSecond, received.ownShip.velocityTilesPerSecond);
    Assert::IsTrue(sent.ownShip.facing == received.ownShip.facing);
    AssertSameBits(sent.ownShip.speedTilesPerSecond, received.ownShip.speedTilesPerSecond);
    AssertSameBits(sent.ownShip.turnCooldownMs, received.ownShip.turnCooldownMs);
    Assert::AreEqual(sent.ownLaserCooldownTicks, received.ownLaserCooldownTicks);

    Assert::AreEqual(sent.ships.size(), received.ships.size());
    for (std::size_t index = 0; index < sent.ships.size(); ++index)
    {
      const Game::SensedShip& expected = sent.ships[index];
      const Game::SensedShip& actual = received.ships[index];
      Assert::AreEqual(expected.id, actual.id);
      Assert::AreEqual(expected.faction, actual.faction);
      Assert::IsTrue(expected.shipClass == actual.shipClass);
      Assert::AreEqual(expected.hullPercent, actual.hullPercent);
      Assert::AreEqual(expected.shieldPercent, actual.shieldPercent);
      AssertSameBits(expected.positionWorld, actual.positionWorld);
      AssertSameBits(expected.velocityTilesPerSecond, actual.velocityTilesPerSecond);
      Assert::IsTrue(expected.facing == actual.facing);
      Assert::AreEqual(expected.thrusting, actual.thrusting);
      Assert::AreEqual(expected.ownedByYou, actual.ownedByYou);
      Assert::AreEqual(expected.mining, actual.mining);
      Assert::AreEqual(expected.cargoOre, actual.cargoOre);
      Assert::IsTrue(expected.minerPhase == actual.minerPhase);
    }

    Assert::AreEqual(std::size_t{1}, received.shotsFired.size());
    const Game::ShotFired& fired = received.shotsFired[0];
    Assert::AreEqual(sent.shotsFired[0].tick, fired.tick);
    Assert::AreEqual(sent.shotsFired[0].shotId, fired.shotId);
    Assert::AreEqual(sent.shotsFired[0].shooterId, fired.shooterId);
    Assert::AreEqual(sent.shotsFired[0].shooterSequence, fired.shooterSequence);
    AssertSameBits(sent.shotsFired[0].originWorld, fired.originWorld);
    Assert::IsTrue(sent.shotsFired[0].heading == fired.heading);

    Assert::AreEqual(std::size_t{4}, received.shotsEnded.size());
    for (std::size_t index = 0; index < sent.shotsEnded.size(); ++index)
    {
      Assert::AreEqual(sent.shotsEnded[index].tick, received.shotsEnded[index].tick);
      Assert::AreEqual(sent.shotsEnded[index].shotId, received.shotsEnded[index].shotId);
      AssertSameBits(sent.shotsEnded[index].positionWorld, received.shotsEnded[index].positionWorld);
      Assert::IsTrue(sent.shotsEnded[index].reason == received.shotsEnded[index].reason);
      Assert::AreEqual(sent.shotsEnded[index].targetId, received.shotsEnded[index].targetId);
    }

    Assert::AreEqual(std::size_t{1}, received.collisions.size());
    const Game::ShipsCollided& collision = received.collisions[0];
    Assert::AreEqual(sent.collisions[0].tick, collision.tick);
    Assert::AreEqual(sent.collisions[0].firstId, collision.firstId);
    Assert::AreEqual(sent.collisions[0].secondId, collision.secondId);
    AssertSameBits(sent.collisions[0].positionWorld, collision.positionWorld);
    Assert::IsTrue(sent.collisions[0].firstHit == collision.firstHit);
    Assert::IsTrue(sent.collisions[0].secondHit == collision.secondHit);

    Assert::AreEqual(std::size_t{1}, received.destroyed.size());
    Assert::AreEqual(sent.destroyed[0].tick, received.destroyed[0].tick);
    Assert::AreEqual(sent.destroyed[0].shipId, received.destroyed[0].shipId);
    AssertSameBits(sent.destroyed[0].positionWorld, received.destroyed[0].positionWorld);
    AssertSameBits(sent.destroyed[0].velocityTilesPerSecond, received.destroyed[0].velocityTilesPerSecond);

    Assert::AreEqual(std::size_t{1}, received.arrived.size());
    Assert::AreEqual(sent.arrived[0].tick, received.arrived[0].tick);
    Assert::AreEqual(sent.arrived[0].shipId, received.arrived[0].shipId);
    AssertSameBits(sent.arrived[0].positionWorld, received.arrived[0].positionWorld);

    Assert::AreEqual(std::size_t{2}, received.minerSlots.size());
    for (std::size_t index = 0; index < sent.minerSlots.size(); ++index)
    {
      Assert::AreEqual(sent.minerSlots[index].shipId, received.minerSlots[index].shipId);
      Assert::AreEqual(sent.minerSlots[index].respawnTicks, received.minerSlots[index].respawnTicks);
    }
  }

  TEST_METHOD(AnEmptySnapshotRoundTrips)
  {
    Game::SectorSnapshot received = FullSnapshot();
    Assert::IsTrue(Game::Decode(Game::Encode(Game::SectorSnapshot{}), received));
    Assert::IsTrue(received.ships.empty() && received.shotsFired.empty() && received.shotsEnded.empty());
    Assert::IsTrue(received.collisions.empty() && received.destroyed.empty() && received.arrived.empty());
    Assert::AreEqual(0u, received.tick);
  }

  TEST_METHOD(ShipsEncodedOnceMakeTheSameMessage)
  {
    // A server encodes each ship once and sends it to every player who senses it; the message is the bytes Encode writes.
    const Game::SectorSnapshot snapshot = FullSnapshot();
    Assert::IsFalse(snapshot.ships.empty());
    std::vector<Game::EncodedShip> encoded;
    encoded.reserve(snapshot.ships.size());
    for (const Game::SensedShip& ship : snapshot.ships)
    {
      encoded.push_back(Game::EncodeShip(ship));
    }
    Game::SectorSnapshot shipless = snapshot;
    shipless.ships.clear(); // not read when the ships come encoded
    Assert::IsTrue(Game::Encode(snapshot) == Game::Encode(shipless, encoded));
    // And a ship is the size the decoder expects, to the byte.
    Assert::AreEqual(std::size_t{30}, Game::SENSED_SHIP_BYTES);
    Game::SectorSnapshot one;
    one.ships.push_back(snapshot.ships[0]);
    const std::vector<std::byte> message = Game::Encode(one);
    const Game::EncodedShip ship = Game::EncodeShip(snapshot.ships[0]);
    // After it come the counts of the five other kinds of event, of the belt's three kinds of record and of the Miner slots,
    // all empty.
    Assert::IsTrue(
      std::equal(ship.begin(), ship.end(), message.end() - static_cast<std::ptrdiff_t>(Game::SENSED_SHIP_BYTES) - 20 - 12 - 4));
  }

  TEST_METHOD(EveryRecordHasTheSizeTheDecoderExpects)
  {
    // Each record added to an empty snapshot grows it by exactly its stated size: 30, 25, 21, 22, 24 and 16 bytes.
    const std::size_t empty = Game::Encode(Game::SectorSnapshot{}).size();
    Game::SectorSnapshot snapshot;
    snapshot.ships.push_back({});
    Assert::AreEqual(empty + 30, Game::Encode(snapshot).size());
    snapshot.shotsFired.push_back({});
    Assert::AreEqual(empty + 30 + 25, Game::Encode(snapshot).size());
    snapshot.shotsEnded.push_back({});
    Assert::AreEqual(empty + 30 + 25 + 21, Game::Encode(snapshot).size());
    snapshot.collisions.push_back({});
    Assert::AreEqual(empty + 30 + 25 + 21 + 22, Game::Encode(snapshot).size());
    snapshot.destroyed.push_back({});
    Assert::AreEqual(empty + 30 + 25 + 21 + 22 + 24, Game::Encode(snapshot).size());
    snapshot.arrived.push_back({});
    Assert::AreEqual(empty + 30 + 25 + 21 + 22 + 24 + 16, Game::Encode(snapshot).size());
  }

  TEST_METHOD(ACountThatCannotBeThereIsRejected)
  {
    // A forged count of four billion ships in a short message: rejected before anything is reserved for them.
    std::vector<std::byte> bytes = Game::Encode(Game::SectorSnapshot{});
    for (std::size_t offset = SHIP_COUNT_OFFSET; offset < SHIP_COUNT_OFFSET + 4; ++offset)
    {
      bytes[offset] = std::byte{0xFF};
    }
    Game::SectorSnapshot snapshot;
    Assert::IsFalse(Game::Decode(bytes, snapshot));
  }

  TEST_METHOD(MalformedSnapshotsAreRejected)
  {
    const std::vector<std::byte> whole = Game::Encode(FullSnapshot());
    Game::SectorSnapshot snapshot;
    Assert::IsTrue(Game::Decode(whole, snapshot));

    const auto rejectedWith = [&whole](std::size_t _offset, std::uint8_t _value)
    {
      std::vector<std::byte> bytes = whole;
      bytes.at(_offset) = std::byte{_value};
      Game::SectorSnapshot decoded;
      return !Game::Decode(bytes, decoded);
    };
    const std::size_t ownFacing = 1 + 4 + 4 + 4 + 8 + 8;
    const std::size_t firstShip = SHIP_COUNT_OFFSET + 4;
    Assert::IsTrue(rejectedWith(ownFacing, 0));                                                        // the own ship facing nowhere
    Assert::IsTrue(rejectedWith(ownFacing, 65));                                                       // or past the 64th direction
    Assert::IsTrue(rejectedWith(firstShip + 5, 3));                                                    // a fourth ship class
    Assert::IsTrue(rejectedWith(firstShip + 6, 101));                                                  // hull over 100 %
    Assert::IsTrue(rejectedWith(firstShip + 7, 255));                                                  // shield over 100 %
    Assert::IsTrue(rejectedWith(firstShip + 24, 0));                                                   // a sensed ship facing nowhere
    Assert::IsTrue(rejectedWith(firstShip + 25, 2));                                                   // thrusting that is not a bool
    Assert::IsTrue(rejectedWith(firstShip + 26, 2));                                                   // nor owned by you
    Assert::IsTrue(rejectedWith(firstShip + 27, 2));                                                   // nor mining
    Assert::IsTrue(rejectedWith(firstShip + 28, static_cast<std::uint8_t>(Game::MINER_CAPACITY + 1))); // a hold fuller than full
    Assert::IsTrue(rejectedWith(firstShip + 29, 4));                                                   // a fifth Miner phase
    // From the end: two Miner slots (6 each) and their count, the belt's three empty counts, one arrival (16), its count,
    // one destruction (24), its count, one collision (22), its count, and the last ShotEnded, whose reason sits before its
    // four-byte target.
    const std::size_t collisionEnd = whole.size() - (2 * 6 + 4) - 12 - 16 - 4 - 24 - 4;
    const std::size_t shotsEndedEnd = collisionEnd - 22 - 4;
    Assert::IsTrue(rejectedWith(shotsEndedEnd - 5, 5)); // a sixth reason for a shot to end
    Assert::IsTrue(rejectedWith(collisionEnd - 2, 3));  // a fourth kind of hit
    Assert::IsTrue(rejectedWith(collisionEnd - 1, 9));

    std::vector<std::byte> shorter(whole.begin(), whole.end() - 1);
    Assert::IsFalse(Game::Decode(shorter, snapshot));
    std::vector<std::byte> longer = whole;
    longer.push_back(std::byte{0});
    Assert::IsFalse(Game::Decode(longer, snapshot));
  }

  TEST_METHOD(KindsAreReadFromTheFirstByte)
  {
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::ShipCommand{})) == Game::MessageKind::ShipCommand);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::SectorSnapshot{})) == Game::MessageKind::SectorSnapshot);
    Assert::IsFalse(Game::KindOf(std::vector<std::byte>{}).has_value());
    Assert::IsFalse(Game::KindOf(std::vector<std::byte>{std::byte{0}}).has_value());
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::Hello{})) == Game::MessageKind::Hello);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::Stockpile{})) == Game::MessageKind::Stockpile);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::OrderRequest{})) == Game::MessageKind::OrderRequest);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::StoryStatus{})) == Game::MessageKind::StoryStatus);
    Assert::IsTrue(Game::KindOf(Game::Encode(Game::StoryRequest{})) == Game::MessageKind::StoryRequest);
    Assert::IsFalse(Game::KindOf(std::vector<std::byte>{std::byte{8}}).has_value());
  }

  TEST_METHOD(AnOrderRequestRoundTripsAndIsStrict)
  {
    const Game::OrderRequest mine{0x01020304u, {Game::OrderKind::Mine, 0x0A0B0C0Du}};
    const std::vector<std::byte> bytes = Game::Encode(mine);
    Assert::AreEqual(std::size_t{1 + 4 + 1 + 4}, bytes.size()); // kind, ship, order kind, rock
    Game::OrderRequest received;
    Assert::IsTrue(Game::Decode(bytes, received));
    Assert::AreEqual(mine.shipId, received.shipId);
    Assert::IsTrue(received.order.kind == Game::OrderKind::Mine);
    Assert::AreEqual(mine.order.rockId, received.order.rockId);
    Assert::IsTrue(Game::Decode(Game::Encode(Game::OrderRequest{7u, {Game::OrderKind::Dock, 0u}}), received));
    Assert::AreEqual(7u, received.shipId);
    Assert::IsTrue(received.order.kind == Game::OrderKind::Dock);

    Game::OrderRequest untouched{9u, {Game::OrderKind::Mine, 3u}};
    Assert::IsFalse(Game::Decode(std::vector<std::byte>(bytes.begin(), bytes.end() - 1), untouched));
    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    Assert::IsFalse(Game::Decode(longer, untouched));
    std::vector<std::byte> badKind = bytes;
    badKind[5] = std::byte{2};
    Assert::IsFalse(Game::Decode(badKind, untouched));
    Assert::IsFalse(Game::Decode(Game::Encode(Game::OrderRequest{7u, {Game::OrderKind::Dock, 4u}}), untouched)); // a Dock names no rock
    Assert::IsFalse(Game::Decode(Game::Encode(Game::ShipCommand{}), untouched));
    Assert::AreEqual(9u, untouched.shipId);
    Assert::AreEqual(3u, untouched.order.rockId);
    Game::ShipCommand command;
    Assert::IsFalse(Game::Decode(bytes, command));
  }

  TEST_METHOD(AStockpileRoundTripsAndIsStrict)
  {
    const std::vector<std::byte> bytes = Game::Encode(Game::Stockpile{0xFFFFFFFEu});
    Assert::AreEqual(std::size_t{1 + 4}, bytes.size()); // kind, ore
    Game::Stockpile received;
    Assert::IsTrue(Game::Decode(bytes, received));
    Assert::AreEqual(0xFFFFFFFEu, received.ore);

    Game::Stockpile untouched{7u};
    Assert::IsFalse(Game::Decode(std::vector<std::byte>(bytes.begin(), bytes.end() - 1), untouched));
    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    Assert::IsFalse(Game::Decode(longer, untouched));
    Assert::IsFalse(Game::Decode(Game::Encode(Game::Hello{}), untouched));
    Assert::AreEqual(7u, untouched.ore);
    Game::SectorSnapshot snapshot;
    Assert::IsFalse(Game::Decode(bytes, snapshot));
  }

  TEST_METHOD(AStoryStatusRoundTripsAndIsStrict)
  {
    const std::vector<std::byte> bytes = Game::Encode(Game::StoryStatus{Game::StoryStep::DeliverOre, false});
    Assert::AreEqual(std::size_t{1 + 1 + 1}, bytes.size()); // kind, step, lit
    Game::StoryStatus received;
    Assert::IsTrue(Game::Decode(bytes, received));
    Assert::IsTrue(received == Game::StoryStatus{Game::StoryStep::DeliverOre, false});
    Assert::IsTrue(Game::Decode(Game::Encode(Game::StoryStatus{Game::StoryStep::Done, true}), received));
    Assert::IsTrue(received == Game::StoryStatus{Game::StoryStep::Done, true});
    Assert::IsTrue(Game::Decode(Game::Encode(Game::StoryStatus{Game::StoryStep::SendMiner, true}), received));
    Assert::IsTrue(received == Game::StoryStatus{Game::StoryStep::SendMiner, true}); // lit by a delivery ahead of chapter 3

    Game::StoryStatus untouched{Game::StoryStep::Contact, false};
    std::vector<std::byte> pastDone = bytes;
    pastDone[1] = std::byte{9};
    Assert::IsFalse(Game::Decode(pastDone, untouched));
    std::vector<std::byte> notABool = bytes;
    notABool[2] = std::byte{2};
    Assert::IsFalse(Game::Decode(notABool, untouched));
    Assert::IsFalse(Game::Decode(std::vector<std::byte>(bytes.begin(), bytes.end() - 1), untouched));
    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    Assert::IsFalse(Game::Decode(longer, untouched));
    Assert::IsFalse(Game::Decode(Game::Encode(Game::StoryRequest{}), untouched));
    Assert::IsTrue(untouched == Game::StoryStatus{Game::StoryStep::Contact, false});
  }

  TEST_METHOD(AStoryRequestRoundTripsAndIsStrict)
  {
    const std::vector<std::byte> bytes = Game::Encode(Game::StoryRequest{Game::StoryChoice::Skip});
    Assert::AreEqual(std::size_t{1 + 1}, bytes.size()); // kind, choice
    Game::StoryRequest received;
    Assert::IsTrue(Game::Decode(bytes, received));
    Assert::IsTrue(received.choice == Game::StoryChoice::Skip);

    Game::StoryRequest untouched{Game::StoryChoice::Skip};
    std::vector<std::byte> unknown = Game::Encode(Game::StoryRequest{Game::StoryChoice::GoOn});
    unknown[1] = std::byte{2};
    Assert::IsFalse(Game::Decode(unknown, untouched));
    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    Assert::IsFalse(Game::Decode(longer, untouched));
    Assert::IsFalse(Game::Decode(Game::Encode(Game::StoryStatus{}), untouched));
    Assert::IsTrue(untouched.choice == Game::StoryChoice::Skip);
  }

  TEST_METHOD(AMessageOfTheWrongKindIsRejected)
  {
    Game::SectorSnapshot snapshot;
    Assert::IsFalse(Game::Decode(Game::Encode(Game::ShipCommand{}), snapshot));
    Game::ShipCommand command;
    Assert::IsFalse(Game::Decode(Game::Encode(Game::SectorSnapshot{}), command));
  }

  TEST_METHOD(MalformedCommandsAreRejected)
  {
    Game::ShipCommand command;
    const std::byte kind{static_cast<std::uint8_t>(Game::MessageKind::ShipCommand)};
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{}, command));
    const std::byte zero{0};
    const std::byte one{1};
    const std::byte three{3};
    // Every command is the kind, a four-byte sequence, throttle, turn, fire and a four-byte view tick.
    const auto commandBytes = [](std::byte _throttle, std::byte _turn, std::byte _fire)
    {
      const std::byte commandKind{static_cast<std::uint8_t>(Game::MessageKind::ShipCommand)};
      const std::byte sequenceByte{0};
      const std::byte viewTickByte{0};
      return std::vector<std::byte>{commandKind, sequenceByte, sequenceByte, sequenceByte, sequenceByte, _throttle,
                                    _turn,       _fire,        viewTickByte, viewTickByte, viewTickByte, viewTickByte};
    };
    Assert::IsFalse(Game::Decode(std::vector<std::byte>{kind, zero, zero, zero, zero, zero, zero}, command)); // short
    std::vector<std::byte> shortViewTick = commandBytes(one, one, one);
    shortViewTick.resize(shortViewTick.size() - 1);
    Assert::IsFalse(Game::Decode(shortViewTick, command)); // cut short in its view tick
    shortViewTick.resize(8);
    Assert::IsFalse(Game::Decode(shortViewTick, command));                   // a version 2 command, which had none
    Assert::IsFalse(Game::Decode(commandBytes(three, zero, zero), command)); // no throttle 3
    Assert::IsFalse(Game::Decode(commandBytes(zero, three, zero), command)); // no turn 3
    Assert::IsFalse(Game::Decode(commandBytes(zero, zero, three), command)); // not a bool
    std::vector<std::byte> leftOver = commandBytes(one, one, one);
    leftOver.push_back(zero);
    Assert::IsFalse(Game::Decode(leftOver, command));
    Assert::IsTrue(Game::Decode(commandBytes(one, one, one), command)); // and the whole one is fine
  }

  TEST_METHOD(AHelloRoundTripsAndIsStrict)
  {
    std::array<std::byte, Game::PlayerId::SIZE_BYTES> idBytes{};
    for (std::size_t index = 0; index < idBytes.size(); ++index)
    {
      idBytes[index] = static_cast<std::byte>(0xF0u + index);
    }
    const Game::Hello sent{0xA1B2C3D4u, Game::PlayerId::FromBytes(idBytes)};
    const std::vector<std::byte> bytes = Game::Encode(sent);
    Assert::AreEqual(std::size_t{1 + 4 + 16}, bytes.size()); // kind, version, id
    Assert::IsTrue(Game::KindOf(bytes) == Game::MessageKind::Hello);
    Game::Hello received;
    Assert::IsTrue(Game::Decode(bytes, received));
    Assert::AreEqual(sent.protocolVersion, received.protocolVersion);
    Assert::IsTrue(sent.playerId == received.playerId);

    // A nil id still decodes: refusing it is the server's business.
    Assert::IsTrue(Game::Decode(Game::Encode(Game::Hello{}), received));
    Assert::AreEqual(Game::FLIGHT_PROTOCOL_VERSION, received.protocolVersion);
    Assert::IsTrue(received.playerId.IsNil());

    Game::Hello untouched{7u, Game::PlayerId::FromBytes(idBytes)};
    const std::vector<std::byte> shorter(bytes.begin(), bytes.end() - 1);
    Assert::IsFalse(Game::Decode(shorter, untouched));
    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    Assert::IsFalse(Game::Decode(longer, untouched));
    Assert::IsFalse(Game::Decode(Game::Encode(Game::ShipCommand{}), untouched));
    Game::ShipCommand command;
    Assert::IsFalse(Game::Decode(bytes, command));
    Assert::AreEqual(7u, untouched.protocolVersion);
  }

  TEST_METHOD(AShotFliesStraightFromItsOrigin)
  {
    const Game::ShotFired shot{10u, 1u, 2u, 3u, {5.0f, 6.0f}, Neuron::Direction::D49};
    const float tickFlightTiles = Game::LASER_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS;
    const Neuron::WorldVector along = Neuron::DirectionVector(Neuron::Direction::D49);
    const Neuron::WorldVector atGun = Game::ShotPositionWorld(shot, 0.0f);
    Assert::AreEqual(5.0f, atGun.x);
    Assert::AreEqual(6.0f, atGun.y);
    const Neuron::WorldVector later = Game::ShotPositionWorld(shot, 2.5f);
    Assert::AreEqual(5.0f + along.x * tickFlightTiles * 2.5f, later.x, 1.0e-5f);
    Assert::AreEqual(6.0f + along.y * tickFlightTiles * 2.5f, later.y, 1.0e-5f);
    const Neuron::WorldVector early = Game::ShotPositionWorld(shot, -1.0f); // before it was fired: still at the gun
    Assert::AreEqual(5.0f, early.x);
  }

  TEST_METHOD(RockRecordsRoundTripAtTheirStatedSizes)
  {
    Game::SectorSnapshot sent;
    sent.rocksEntered = {{{9u, Game::RockSize::Medium, 150, 0xFFFFFFF1u, {33.25f, -4.5f}}}, {{10u, Game::RockSize::Large, 300, 0u, {}}}};
    sent.rocksChanged = {{9u, Game::RockSize::Small, 99}};
    sent.rocksGone = {{8u}, {0xFFFFFFFFu}};
    const std::vector<std::byte> message = Game::Encode(sent);
    // 21 bytes a rock entered, 9 a change and 4 a rock gone.
    Assert::AreEqual(Game::Encode(Game::SectorSnapshot{}).size() + std::size_t{2 * 21 + 9 + 2 * 4}, message.size());

    Game::SectorSnapshot received;
    Assert::IsTrue(Game::Decode(message, received));
    Assert::AreEqual(std::size_t{2}, received.rocksEntered.size());
    for (std::size_t index = 0; index < sent.rocksEntered.size(); ++index)
    {
      const Game::Rock& expected = sent.rocksEntered[index].rock;
      const Game::Rock& actual = received.rocksEntered[index].rock;
      Assert::AreEqual(expected.id, actual.id);
      Assert::IsTrue(expected.size == actual.size);
      Assert::AreEqual(expected.oreLeft, actual.oreLeft);
      Assert::AreEqual(expected.entryTick, actual.entryTick);
      AssertSameBits(expected.entryWorld, actual.entryWorld);
    }
    Assert::AreEqual(std::size_t{1}, received.rocksChanged.size());
    Assert::AreEqual(9u, received.rocksChanged[0].id);
    Assert::IsTrue(received.rocksChanged[0].size == Game::RockSize::Small);
    Assert::AreEqual(99, received.rocksChanged[0].oreLeft);
    Assert::AreEqual(std::size_t{2}, received.rocksGone.size());
    Assert::AreEqual(0xFFFFFFFFu, received.rocksGone[1].id);
  }

  TEST_METHOD(ARockWhoseOreIsOutOfRangeOrDoesNotMatchItsSizeIsRejected)
  {
    const auto accepted = [](Game::RockSize _size, int _oreLeft)
    {
      Game::SectorSnapshot entered;
      entered.rocksEntered = {{{1u, _size, _oreLeft, 0u, {}}}};
      Game::SectorSnapshot changed;
      changed.rocksChanged = {{1u, _size, _oreLeft}};
      Game::SectorSnapshot received;
      const bool enteredAccepted = Game::Decode(Game::Encode(entered), received);
      Assert::AreEqual(enteredAccepted, Game::Decode(Game::Encode(changed), received));
      return enteredAccepted;
    };
    Assert::IsTrue(accepted(Game::RockSize::Large, Game::ROCK_ORE_LARGE));
    Assert::IsTrue(accepted(Game::RockSize::Large, Game::ROCK_MEDIUM_BELOW_ORE));
    Assert::IsTrue(accepted(Game::RockSize::Medium, Game::ROCK_MEDIUM_BELOW_ORE - 1));
    Assert::IsTrue(accepted(Game::RockSize::Small, 1));
    Assert::IsFalse(accepted(Game::RockSize::Large, Game::ROCK_ORE_LARGE + 1)); // more than any rock holds
    Assert::IsFalse(accepted(Game::RockSize::Small, 0));                        // a rock with none left is gone
    Assert::IsFalse(accepted(Game::RockSize::Large, 150));                      // too little for its size
    Assert::IsFalse(accepted(Game::RockSize::Small, 150));                      // too much for its size

    // A fourth size, written over a rock entered's size byte: counted back from the end, the three empty counts, the entry
    // position, the entry tick, the ore and the size itself.
    Game::SectorSnapshot one;
    one.rocksEntered = {{{1u, Game::RockSize::Small, 50, 0u, {}}}};
    std::vector<std::byte> bytes = Game::Encode(one);
    const std::size_t sizeOffset = bytes.size() - 4 - 4 - 4 - 8 - 4 - 4 - 1;
    Game::SectorSnapshot received;
    Assert::IsTrue(Game::Decode(bytes, received));
    bytes[sizeOffset] = std::byte{3};
    Assert::IsFalse(Game::Decode(bytes, received));
  }

  TEST_METHOD(MinerSlotsAreSixBytesEachAndStrict)
  {
    const auto withSlots = [](std::vector<Game::MinerSlot> _slots)
    {
      Game::SectorSnapshot snapshot;
      snapshot.minerSlots = std::move(_slots);
      return Game::Encode(snapshot);
    };
    const auto accepted = [&withSlots](std::vector<Game::MinerSlot> _slots)
    {
      Game::SectorSnapshot received;
      return Game::Decode(withSlots(std::move(_slots)), received);
    };
    // The count, then a ship id and a two-byte countdown for each: two slots are 12 bytes.
    Assert::AreEqual(Game::Encode(Game::SectorSnapshot{}).size() + std::size_t{12}, withSlots({{1u, 0}, {0u, 900}}).size());
    Assert::IsTrue(accepted({}));
    Assert::IsTrue(accepted({{1u, 0}, {2u, 0}}));
    Assert::IsTrue(accepted({{0u, 0}, {0u, static_cast<std::uint16_t>(Game::MINER_RESPAWN_TICKS)}}));
    Assert::IsFalse(accepted({{1u, 0}, {2u, 0}, {3u, 0}}));                                       // more than a player owns
    Assert::IsFalse(accepted({{0u, static_cast<std::uint16_t>(Game::MINER_RESPAWN_TICKS + 1)}})); // longer than any wait
    Assert::IsFalse(accepted({{5u, 1}}));                                                         // a ship that is waiting to come back

    // The countdown's two bytes are low first.
    const std::vector<std::byte> bytes = withSlots({{0u, 0x0102}});
    Assert::AreEqual(0x02, static_cast<int>(bytes[bytes.size() - 2]));
    Assert::AreEqual(0x01, static_cast<int>(bytes[bytes.size() - 1]));
  }

  TEST_METHOD(RockRecordsAreAppliedToTheBeltTheClientKeeps)
  {
    std::vector<Game::Rock> rocks;
    Game::SectorSnapshot first;
    first.rocksEntered = {{{1u, Game::RockSize::Large, 300, 5u, {40.0f, -3.0f}}}, {{2u, Game::RockSize::Small, 50, 6u, {41.0f, -2.0f}}}};
    Game::ApplyRockRecords(first, rocks);
    Assert::AreEqual(std::size_t{2}, rocks.size());

    // Mined to Medium, the other mined out, and a third entering, in one snapshot; and a record of a rock never entered.
    Game::SectorSnapshot second;
    second.rocksEntered = {{{3u, Game::RockSize::Medium, 199, 7u, {32.0f, -3.0f}}}};
    second.rocksChanged = {{1u, Game::RockSize::Medium, 180}, {77u, Game::RockSize::Small, 10}};
    second.rocksGone = {{2u}, {78u}};
    Game::ApplyRockRecords(second, rocks);
    Assert::AreEqual(std::size_t{2}, rocks.size());
    Assert::AreEqual(1u, rocks[0].id);
    Assert::IsTrue(rocks[0].size == Game::RockSize::Medium);
    Assert::AreEqual(180, rocks[0].oreLeft);
    Assert::AreEqual(5u, rocks[0].entryTick);
    Assert::AreEqual(3u, rocks[1].id);

    // The whole belt sent again, as to a connection's first snapshot, replaces what is known rather than doubling it.
    Game::ApplyRockRecords(second, rocks);
    Assert::AreEqual(std::size_t{2}, rocks.size());
  }
};

} // namespace GameCommonTests
