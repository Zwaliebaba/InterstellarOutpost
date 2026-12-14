#include "pch.h"

#include "AsteroidBelt.h"
#include "BeltSimulation.h"
#include "CombatTuning.h"
#include "FlightProtocol.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "HullBox.h"
#include "LoopbackTransport.h"
#include "Mining.h"
#include "MiningTuning.h"
#include "OrderPilot.h"
#include "PoseHistory.h"
#include "RockBlocking.h"
#include "SafeZones.h"
#include "StationField.h"
#include "UniverseRecord.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The player id _number: its last four bytes are the number, the rest zero.
[[nodiscard]] Game::PlayerId TestPlayerId(std::uint32_t _number)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  for (std::size_t index = 0; index < 4; ++index)
  {
    bytes[Game::PlayerId::SIZE_BYTES - 1 - index] = static_cast<std::byte>((_number >> (index * 8)) & 0xFFu);
  }
  return Game::PlayerId::FromBytes(bytes);
}

/// The number of the last id NewTestPlayerId handed out. The tests run on one thread.
std::uint32_t g_lastTestPlayerNumber = 0;

/// A player id no other TestPilot in the run has had.
[[nodiscard]] Game::PlayerId NewTestPlayerId()
{
  return TestPlayerId(++g_lastTestPlayerNumber);
}

/// The client's end of one connection to the server under test. It says Hello at once, as FlightClient's owner does.
struct TestPilot
{
  std::unique_ptr<Neuron::LoopbackTransport> transport;
  Game::PlayerId playerId;
  std::uint32_t lastSequence = 0;

  explicit TestPilot(Game::FlightServer& _server, Neuron::WorldVector _arrivalWorld = Game::SHIP_START_WORLD,
                     Game::Faction _faction = Game::PLAYER_FACTION)
    : TestPilot(_server, NewTestPlayerId(), _arrivalWorld, _faction)
  {
  }

  TestPilot(Game::FlightServer& _server, Game::PlayerId _playerId, Neuron::WorldVector _arrivalWorld = Game::SHIP_START_WORLD,
            Game::Faction _faction = Game::PLAYER_FACTION, bool _tutorial = false,
            std::optional<Neuron::WorldVector> _firstArrivalWorld = std::nullopt)
    : playerId(_playerId)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    _server.Connect(std::move(pair.server), _arrivalWorld, _faction, _tutorial, _firstArrivalWorld);
    transport = std::move(pair.client);
    Assert::IsTrue(transport->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, playerId})));
  }

  /// Sends _command as the next in sequence, as FlightClient does.
  void Send(Game::ShipCommand _command)
  {
    _command.sequence = ++lastSequence;
    Assert::IsTrue(transport->Send(Game::Encode(_command)));
  }

  /// Every snapshot that has arrived, oldest first, passing over the stockpile and the story. Fails the test on anything else, or if nothing
  /// has arrived.
  [[nodiscard]] std::vector<Game::SectorSnapshot> Drain() const
  {
    std::vector<Game::SectorSnapshot> snapshots;
    std::vector<std::byte> message;
    while (transport->Receive(message))
    {
      if (Game::KindOf(message) == Game::MessageKind::StoryStatus)
      {
        Game::StoryStatus story;
        Assert::IsTrue(Game::Decode(message, story));
        continue;
      }
      if (Game::KindOf(message) == Game::MessageKind::Stockpile)
      {
        Game::Stockpile stockpile;
        Assert::IsTrue(Game::Decode(message, stockpile));
        continue;
      }
      Assert::IsTrue(Game::Decode(message, snapshots.emplace_back()));
    }
    Assert::IsFalse(snapshots.empty());
    return snapshots;
  }

  /// The newest snapshot that has arrived.
  [[nodiscard]] Game::SectorSnapshot Latest() const
  {
    return Drain().back();
  }
};

constexpr Game::ShipCommand FULL_AHEAD{0, Game::ThrottleInput::Raise, Game::TurnInput::None, false};
constexpr Game::ShipCommand ALL_STOP{0, Game::ThrottleInput::Lower, Game::TurnInput::None, false};
constexpr Game::ShipCommand TURN_RIGHT{0, Game::ThrottleInput::Hold, Game::TurnInput::Right, false};
constexpr Game::ShipCommand HOLD{0, Game::ThrottleInput::Hold, Game::TurnInput::None, false};
constexpr Game::ShipCommand FIRE{0, Game::ThrottleInput::Hold, Game::TurnInput::None, true};

void TickTimes(Game::FlightServer& _server, int _ticks)
{
  for (int tick = 0; tick < _ticks; ++tick)
  {
    _server.Tick();
  }
}

/// A player's ships in the sector: their Frigate and their Miners (ADR-024).
constexpr std::size_t SHIPS_PER_PLAYER = 1 + Game::MINERS_PER_PLAYER;

/// The arrival of _shipId in _snapshot, if there is one.
[[nodiscard]] const Game::ShipArrived* ArrivalOf(const Game::SectorSnapshot& _snapshot, Game::EntityId _shipId)
{
  const auto arrived = std::ranges::find(_snapshot.arrived, _shipId, &Game::ShipArrived::shipId);
  return arrived != _snapshot.arrived.end() ? &*arrived : nullptr;
}

/// The ship with _id in _snapshot, if the player's sensors reach it.
[[nodiscard]] const Game::SensedShip* Sensed(const Game::SectorSnapshot& _snapshot, Game::EntityId _id)
{
  const auto ship = std::ranges::find(_snapshot.ships, _id, &Game::SensedShip::id);
  return ship != _snapshot.ships.end() ? &*ship : nullptr;
}

/// Every event of kind _events across _snapshots, in order.
template <typename T>
[[nodiscard]] std::vector<T> All(const std::vector<Game::SectorSnapshot>& _snapshots, std::vector<T> Game::SectorSnapshot::*_events)
{
  std::vector<T> all;
  for (const Game::SectorSnapshot& snapshot : _snapshots)
  {
    all.insert(all.end(), (snapshot.*_events).begin(), (snapshot.*_events).end());
  }
  return all;
}

/// Ticks until _done(snapshot) for a snapshot _pilot received, or fails after _limitTicks; every snapshot received.
template <typename Fn>
std::vector<Game::SectorSnapshot> TickUntil(Game::FlightServer& _server, const TestPilot& _pilot, int _limitTicks, Fn _done)
{
  std::vector<Game::SectorSnapshot> received;
  for (int tick = 0; tick < _limitTicks; ++tick)
  {
    _server.Tick();
    for (Game::SectorSnapshot& snapshot : _pilot.Drain())
    {
      received.push_back(std::move(snapshot));
      if (_done(received.back()))
      {
        return received;
      }
    }
  }
  Assert::IsTrue(false); // the condition never came true
  return received;
}

/// A short patrol straight ahead of the start (facing +y), clear of every station: ATTACK_RANGE_TILES from a player who has
/// just entered, so its drone attacks at once.
constexpr std::array<Neuron::WorldVector, 2> NEAR_PATROL = {
  {{Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 8.0f}, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 9.0f}}};

/// No safe zone anywhere: the sector is open PvP, where the fights these tests set up can happen. The player starts inside
/// the Starbase's zone, so a test of damage or ramming turns it off.
[[nodiscard]] Game::SafeZones NoSafeZones()
{
  return Game::SafeZones{};
}

/// One safe zone for a test to place: a 1 x 1 footprint on the start's column, its near edge _offsetYTiles from the start along
/// y, grown by SAFE_ZONE_TILES as ever. A ship on that column is inside it within SAFE_ZONE_TILES of the footprint.
[[nodiscard]] Game::SafeZones ZoneAtOffset(float _offsetYTiles)
{
  const float minY = Game::SHIP_START_WORLD.y + _offsetYTiles;
  return Game::SafeZones({{Game::SHIP_START_WORLD.x, minY, Game::SHIP_START_WORLD.x + 1.0f, minY + 1.0f}});
}

/// A 1 x 1 footprint east of the Miners' berths (Mining.h), for a safe zone of its own: it covers both berths and not the start,
/// nor the drones' NEAR_PATROL, so a drone has no Miners to turn on, which the Starbase's zone would otherwise leave to the test
/// that turned it off. The Frigate, flying off along the start's column, stays out of it.
[[nodiscard]] Neuron::WorldRect MinerBerthFootprint()
{
  const Neuron::WorldVector dockWorld = Game::MinerDockWorld(Game::MINERS_PER_PLAYER - 1);
  return {dockWorld.x + 8.0f, dockWorld.y - 1.0f, dockWorld.x + 9.0f, dockWorld.y};
}

/// What a shot and a ram do to a second ship that stops 6 tiles ahead of the start, in a sector with _zones: whether the first
/// player's shot struck it, and whether the first player, flying into it, collided with it.
struct PassThroughOutcome
{
  bool shotStruck = false;
  bool collided = false;
};

[[nodiscard]] PassThroughOutcome ShootAndRamAShipAhead(const Game::SafeZones& _zones)
{
  Game::FlightServer server(1, Game::ZoneKind::PvP, _zones);
  TestPilot shooter(server);
  TestPilot ahead(server);
  // The second ship, pushed ahead along +y on entry, flies north-south down the start's column and stops.
  ahead.Send(FULL_AHEAD);
  const float stopYWorld = Game::SHIP_START_WORLD.y + 6.0f;
  Game::SectorSnapshot snapshot;
  for (int tick = 0; snapshot.ownShip.positionWorld.y < stopYWorld; ++tick)
  {
    Assert::IsTrue(tick < 20 * 60);
    server.Tick();
    snapshot = ahead.Latest();
  }
  ahead.Send(ALL_STOP);
  TickTimes(server, 3 * 60);
  const Game::EntityId aheadId = ahead.Latest().ownShipId;
  (void)shooter.Drain();

  // One shot straight at it, 6 tiles off.
  PassThroughOutcome outcome;
  shooter.Send(FIRE);
  shooter.Send(HOLD);
  for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS + 2; ++tick)
  {
    server.Tick();
    for (const Game::SectorSnapshot& received : shooter.Drain())
    {
      for (const Game::ShotEnded& ended : received.shotsEnded)
      {
        outcome.shotStruck = outcome.shotStruck || ended.targetId == aheadId;
      }
    }
  }
  // Then the shooter flies into it.
  shooter.Send(FULL_AHEAD);
  for (int tick = 0; tick < 15 * 60; ++tick)
  {
    server.Tick();
    for (const Game::SectorSnapshot& received : shooter.Drain())
    {
      outcome.collided = outcome.collided || !received.collisions.empty();
    }
  }
  return outcome;
}

/// A patrol far from the start, out of every test pilot's sensors: a drone the snapshots never show.
constexpr std::array<Neuron::WorldVector, 2> FAR_PATROL = {{{-80.0f, -60.0f}, {-80.0f, -50.0f}}};

/// The server's end of a connection that has said nothing yet, and the client's end to speak on.
[[nodiscard]] std::unique_ptr<Neuron::LoopbackTransport> ConnectSilently(Game::FlightServer& _server)
{
  Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
  _server.Connect(std::move(pair.server));
  return std::move(pair.client);
}

/// Fails unless the two rocks are the same, to the bit.
void AssertSameRock(const Game::Rock& _expected, const Game::Rock& _actual)
{
  Assert::AreEqual(_expected.id, _actual.id);
  Assert::IsTrue(_expected.size == _actual.size);
  Assert::AreEqual(_expected.oreLeft, _actual.oreLeft);
  Assert::AreEqual(_expected.entryTick, _actual.entryTick);
  Assert::AreEqual(std::bit_cast<std::uint32_t>(_expected.entryWorld.x), std::bit_cast<std::uint32_t>(_actual.entryWorld.x));
  Assert::AreEqual(std::bit_cast<std::uint32_t>(_expected.entryWorld.y), std::bit_cast<std::uint32_t>(_actual.entryWorld.y));
}

/// Fails unless _rocks are exactly the belt's, in its order.
void AssertTheWholeBelt(const Game::BeltSimulation& _belt, const std::vector<Game::RockEntered>& _rocks)
{
  Assert::AreEqual(_belt.Rocks().size(), _rocks.size());
  for (std::size_t index = 0; index < _rocks.size(); ++index)
  {
    AssertSameRock(_belt.Rocks()[index], _rocks[index].rock);
  }
}

/// Fails unless the two snapshots are the same in everything but entity ids, which a restored server gives out afresh.
/// Rock ids are kept with the belt, so the rocks must match exactly.
void AssertSameButIds(const Game::SectorSnapshot& _expected, const Game::SectorSnapshot& _actual)
{
  Assert::AreEqual(_expected.tick, _actual.tick);
  Assert::AreEqual(_expected.lastAppliedSequence, _actual.lastAppliedSequence);
  Assert::AreEqual(_expected.ownShip.positionWorld.x, _actual.ownShip.positionWorld.x);
  Assert::AreEqual(_expected.ownShip.positionWorld.y, _actual.ownShip.positionWorld.y);
  Assert::AreEqual(_expected.ownShip.velocityTilesPerSecond.x, _actual.ownShip.velocityTilesPerSecond.x);
  Assert::AreEqual(_expected.ownShip.velocityTilesPerSecond.y, _actual.ownShip.velocityTilesPerSecond.y);
  Assert::IsTrue(_expected.ownShip.facing == _actual.ownShip.facing);
  Assert::AreEqual(_expected.ownShip.speedTilesPerSecond, _actual.ownShip.speedTilesPerSecond);
  Assert::AreEqual(_expected.ownShip.turnCooldownMs, _actual.ownShip.turnCooldownMs);
  Assert::AreEqual(_expected.ownLaserCooldownTicks, _actual.ownLaserCooldownTicks);
  Assert::AreEqual(_expected.ships.size(), _actual.ships.size());
  for (std::size_t index = 0; index < _expected.ships.size(); ++index)
  {
    const Game::SensedShip& expected = _expected.ships[index];
    const Game::SensedShip& actual = _actual.ships[index];
    Assert::AreEqual(expected.faction, actual.faction);
    Assert::IsTrue(expected.shipClass == actual.shipClass);
    Assert::AreEqual(expected.hullPercent, actual.hullPercent);
    Assert::AreEqual(expected.shieldPercent, actual.shieldPercent);
    Assert::AreEqual(expected.positionWorld.x, actual.positionWorld.x);
    Assert::AreEqual(expected.positionWorld.y, actual.positionWorld.y);
    Assert::AreEqual(expected.velocityTilesPerSecond.x, actual.velocityTilesPerSecond.x);
    Assert::AreEqual(expected.velocityTilesPerSecond.y, actual.velocityTilesPerSecond.y);
    Assert::IsTrue(expected.facing == actual.facing);
    Assert::AreEqual(expected.thrusting, actual.thrusting);
  }
  Assert::AreEqual(_expected.arrived.size(), _actual.arrived.size());
  for (std::size_t index = 0; index < _expected.arrived.size(); ++index)
  {
    Assert::AreEqual(_expected.arrived[index].positionWorld.x, _actual.arrived[index].positionWorld.x);
    Assert::AreEqual(_expected.arrived[index].positionWorld.y, _actual.arrived[index].positionWorld.y);
  }
  Assert::AreEqual(_expected.shotsFired.size(), _actual.shotsFired.size());
  Assert::AreEqual(_expected.shotsEnded.size(), _actual.shotsEnded.size());
  Assert::AreEqual(_expected.collisions.size(), _actual.collisions.size());
  Assert::AreEqual(_expected.destroyed.size(), _actual.destroyed.size());
  Assert::AreEqual(_expected.rocksEntered.size(), _actual.rocksEntered.size());
  for (std::size_t index = 0; index < _expected.rocksEntered.size(); ++index)
  {
    AssertSameRock(_expected.rocksEntered[index].rock, _actual.rocksEntered[index].rock);
  }
  Assert::AreEqual(_expected.rocksChanged.size(), _actual.rocksChanged.size());
  Assert::AreEqual(_expected.rocksGone.size(), _actual.rocksGone.size());
}

/// A universe whose belt is not the one a fresh server starts with: it has refilled once, and a rock in it has been mined.
[[nodiscard]] Game::UniverseRecord UniverseWithAWornBelt()
{
  Game::FlightServer server(1);
  TickTimes(server, Game::BELT_REFILL_TICKS + 100);
  const Game::RockId minedId = server.Belt().Rocks().front().id;
  Assert::IsTrue(server.Belt().Mine(minedId, 1) == 1);
  server.Tick();
  Assert::IsTrue(server.Belt().Capture().nextRockId > static_cast<Game::RockId>(Game::BELT_START_ROCKS + 1));
  return server.Capture();
}

/// The player's record in _universe, which must hold it.
[[nodiscard]] const Game::PlayerRecord& RecordOf(const Game::UniverseRecord& _universe, const Game::PlayerId& _id)
{
  const auto player = std::ranges::find(_universe.players, _id, &Game::PlayerRecord::id);
  Assert::IsTrue(player != _universe.players.end());
  return *player;
}

/// Every StoryStatus that has arrived for _pilot, oldest first, passing over everything else, which must be well formed too.
[[nodiscard]] std::vector<Game::StoryStatus> DrainStatuses(const TestPilot& _pilot)
{
  std::vector<Game::StoryStatus> statuses;
  std::vector<std::byte> message;
  while (_pilot.transport->Receive(message))
  {
    if (Game::KindOf(message) == Game::MessageKind::StoryStatus)
    {
      Game::StoryStatus story;
      Assert::IsTrue(Game::Decode(message, story));
      statuses.push_back(story);
    }
    else
    {
      Assert::IsTrue(Game::KindOf(message).has_value());
    }
  }
  return statuses;
}

/// The steps of DrainStatuses, alone.
[[nodiscard]] std::vector<Game::StoryStep> DrainStories(const TestPilot& _pilot)
{
  std::vector<Game::StoryStep> steps;
  std::ranges::transform(DrainStatuses(_pilot), std::back_inserter(steps), &Game::StoryStatus::step);
  return steps;
}

/// A TickUntil condition: ship _droneId was destroyed.
[[nodiscard]] auto DroneDestroyed(Game::EntityId _droneId)
{
  return [_droneId](const Game::SectorSnapshot& _snapshot)
  { return std::ranges::find(_snapshot.destroyed, _droneId, &Game::ShipDestroyed::shipId) != _snapshot.destroyed.end(); };
}

/// A player starting the tutorial story: a new id, arriving at _arrivalWorld.
[[nodiscard]] TestPilot TutorialPilot(Game::FlightServer& _server, Neuron::WorldVector _arrivalWorld = Game::SHIP_START_WORLD)
{
  return TestPilot(_server, NewTestPlayerId(), _arrivalWorld, Game::PLAYER_FACTION, true);
}

/// The hull box of ship _id among _hulls, which must hold it.
[[nodiscard]] const Game::ShotHull& HullOf(const std::vector<Game::ShotHull>& _hulls, Game::EntityId _id)
{
  const auto hull = std::ranges::find(_hulls, _id, &Game::ShotHull::id);
  Assert::IsTrue(hull != _hulls.end());
  return *hull;
}

/// Fails unless _hull is the hull box of a _shipClass at _pose, to the bit.
void AssertHullAt(const Game::ShotHull& _hull, const Game::HullPose& _pose, Game::ShipClass _shipClass)
{
  const std::array<Neuron::WorldVector, 4> expected = Game::HullCornersWorld(_pose, Game::ShipHullBox(_shipClass));
  for (std::size_t index = 0; index < expected.size(); ++index)
  {
    Assert::AreEqual(std::bit_cast<std::uint32_t>(expected[index].x), std::bit_cast<std::uint32_t>(_hull.cornersWorld[index].x));
    Assert::AreEqual(std::bit_cast<std::uint32_t>(expected[index].y), std::bit_cast<std::uint32_t>(_hull.cornersWorld[index].y));
  }
}

/// Fails unless the server's hull boxes at _snapshot's tick are those of the ships _snapshot carries, where it has them.
void AssertFrameIsTheSnapshot(const Game::FlightServer& _server, const Game::SectorSnapshot& _snapshot)
{
  const std::vector<Game::ShotHull> hulls = _server.DebugShotHulls(_snapshot.tick);
  for (const Game::SensedShip& ship : _snapshot.ships)
  {
    AssertHullAt(HullOf(hulls, ship.id), {ship.positionWorld, ship.facing}, ship.shipClass);
  }
}

/// True when _contactWorld is on the face a shot along _heading enters _box at _pose by: a short path along the heading,
/// centred on it, enters half way along.
[[nodiscard]] bool OnEnteredFace(Neuron::WorldVector _contactWorld, Neuron::Direction _heading, const Game::HullPose& _pose,
                                 const Game::HullBox& _box)
{
  const Neuron::WorldVector stepWorld = Neuron::DirectionVector(_heading) * 0.01f;
  const std::optional<float> entry = Game::FirstHullEntry(_contactWorld - stepWorld, _contactWorld + stepWorld, _pose, _box);
  return entry.has_value() && std::abs(*entry - 0.5f) < 0.01f;
}

/// Where a shot that ended at _ended, flying along _heading, struck: LASER_HIT_STANDOFF_TILES on from its reported end.
[[nodiscard]] Neuron::WorldVector ContactOf(const Game::ShotEnded& _ended, Neuron::Direction _heading)
{
  return _ended.positionWorld + Neuron::DirectionVector(_heading) * Game::LASER_HIT_STANDOFF_TILES;
}

/// A shot at a Frigate flying straight away from its shooter, and where the Frigate stood at the end of every tick.
struct ChaseOutcome
{
  Game::ShotEnded ended;
  int rewindTicks = 0;                  // what RewindTicks makes of the command's view tick
  std::vector<Game::HullPose> targetAt; // by tick: a vector, whose move cannot throw, where MSVC's std::map may
};

/// The owner's case (ADR-033): one player's Frigate flies straight away from another's at full throttle, from 4 tiles ahead
/// of it on the start's column. A second in, the other fires after it, along that line, with the view tick _viewTickOf gives
/// for the last tick the server ran. Fails unless the shot strikes it.
template <typename ViewTickOf> [[nodiscard]] ChaseOutcome FireAfterAShipFlyingAway(ViewTickOf _viewTickOf)
{
  Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
  TestPilot shooter(server);
  TestPilot target(server, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 4.0f});
  target.Send(FULL_AHEAD);
  ChaseOutcome outcome;
  Game::EntityId targetId = 0;
  const auto tick = [&server, &target, &targetId, &outcome]
  {
    server.Tick();
    for (const Game::SectorSnapshot& snapshot : target.Drain())
    {
      targetId = snapshot.ownShipId;
      if (outcome.targetAt.size() <= snapshot.tick)
      {
        outcome.targetAt.resize(snapshot.tick + 1);
      }
      outcome.targetAt[snapshot.tick] = {snapshot.ownShip.positionWorld, snapshot.ownShip.facing};
    }
  };
  for (int count = 0; count < 60; ++count)
  {
    tick();
  }
  (void)shooter.Drain();

  Game::ShipCommand fire = FIRE;
  fire.viewTick = _viewTickOf(server.CurrentTick());
  outcome.rewindTicks = Game::RewindTicks(server.CurrentTick() + 1, fire.viewTick); // the tick that applies it
  shooter.Send(fire);
  shooter.Send(HOLD);
  for (int count = 0; count < Game::LASER_LIFETIME_TICKS + 2; ++count)
  {
    tick();
    for (const Game::SectorSnapshot& snapshot : shooter.Drain())
    {
      for (const Game::ShotEnded& ended : snapshot.shotsEnded)
      {
        if (ended.targetId == targetId)
        {
          outcome.ended = ended;
          return outcome;
        }
      }
    }
  }
  Assert::IsTrue(false); // the shot never struck it
  return outcome;
}

void AssertSameShip(const Game::ShipRecord& _expected, const Game::ShipRecord& _actual)
{
  Assert::AreEqual(_expected.flight.positionWorld.x, _actual.flight.positionWorld.x);
  Assert::AreEqual(_expected.flight.positionWorld.y, _actual.flight.positionWorld.y);
  Assert::AreEqual(_expected.flight.velocityTilesPerSecond.x, _actual.flight.velocityTilesPerSecond.x);
  Assert::AreEqual(_expected.flight.velocityTilesPerSecond.y, _actual.flight.velocityTilesPerSecond.y);
  Assert::IsTrue(_expected.flight.facing == _actual.flight.facing);
  Assert::AreEqual(_expected.flight.speedTilesPerSecond, _actual.flight.speedTilesPerSecond);
  Assert::AreEqual(_expected.flight.turnCooldownMs, _actual.flight.turnCooldownMs);
  Assert::AreEqual(_expected.hull, _actual.hull);
  Assert::AreEqual(_expected.shield, _actual.shield);
  Assert::AreEqual(_expected.destroyed, _actual.destroyed);
  Assert::AreEqual(_expected.respawnTicks, _actual.respawnTicks);
}

} // namespace

TEST_CLASS(FlightServerTests)
{
public:
  TEST_METHOD(AShipEntersAtTheStartAndIsSentEveryTick)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    const TestPilot pilot(server);
    Assert::AreEqual(std::size_t{0}, server.ShipCount()); // the Hello is read in the next tick, and the ships arrive in it
    server.Tick();
    Assert::AreEqual(SHIPS_PER_PLAYER, server.ShipCount());
    const Game::SectorSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.tick);
    Assert::AreEqual(0u, snapshot.lastAppliedSequence);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, snapshot.ownShip.positionWorld.x);
    Assert::AreEqual(Game::SHIP_START_WORLD.y, snapshot.ownShip.positionWorld.y);
    Assert::IsTrue(snapshot.ownShip.facing == Game::SHIP_START_FACING);
    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);

    // The own ship is among the sensed ships too, as a Frigate of the players' side at full strength, with the player's Miners.
    Assert::AreEqual(SHIPS_PER_PLAYER, snapshot.ships.size());
    const Game::SensedShip& own = snapshot.ships[0];
    Assert::AreEqual(snapshot.ownShipId, own.id);
    Assert::AreEqual(Game::PLAYER_FACTION, own.faction);
    Assert::IsTrue(own.shipClass == Game::ShipClass::Frigate);
    Assert::AreEqual(std::uint8_t{100}, own.hullPercent);

    server.Tick();
    Assert::AreEqual(std::size_t{1}, pilot.Drain().size());
  }

  TEST_METHOD(EachShipIsAnEntityWithItsOwnId)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    const TestPilot first(server);
    const TestPilot second(server);
    server.Tick();
    const Game::SectorSnapshot firstSnapshot = first.Latest();
    const Game::SectorSnapshot secondSnapshot = second.Latest();
    Assert::IsTrue(firstSnapshot.ownShipId != secondSnapshot.ownShipId);
    // Allies share their sensors, so the players' ships always see each other; each is sent its own Miners and not the other's,
    // which are docked (ADR-031).
    Assert::AreEqual(std::size_t{2} + Game::MINERS_PER_PLAYER, firstSnapshot.ships.size());
    Assert::AreEqual(std::size_t{2} + Game::MINERS_PER_PLAYER, secondSnapshot.ships.size());
  }

  TEST_METHOD(APlayersShipTakesTheFactionItConnectedWith)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    constexpr Game::Faction OTHER_FACTION = 5;
    const TestPilot pilot(server, Game::SHIP_START_WORLD, OTHER_FACTION);
    const TestPilot ally(server, {Game::SHIP_START_WORLD.x + 2.0f, Game::SHIP_START_WORLD.y}, OTHER_FACTION);
    server.Tick();
    const Game::SectorSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(OTHER_FACTION, Sensed(snapshot, snapshot.ownShipId)->faction);
    Assert::AreEqual(OTHER_FACTION, Sensed(snapshot, ally.Latest().ownShipId)->faction);
  }

  TEST_METHOD(OnlyShipsOfOneFactionShareTheirSensors)
  {
    // Two pilots far beyond each other's sensors: allies see what the other sees, other factions do not.
    constexpr Neuron::WorldVector NEAR_WORLD{-30.0f, 24.0f};
    constexpr Neuron::WorldVector FAR_WORLD{-30.0f, 24.0f + 3.0f * Game::SENSOR_RANGE_TILES};
    Game::FlightServer allies(1, Game::ZoneKind::PvP, NoSafeZones());
    const TestPilot allyOne(allies, NEAR_WORLD, 3);
    const TestPilot allyTwo(allies, FAR_WORLD, 3);
    allies.Tick();
    const Game::SectorSnapshot allyOneSnapshot = allyOne.Latest();
    const Game::SectorSnapshot allyTwoSnapshot = allyTwo.Latest();
    Assert::IsNotNull(Sensed(allyOneSnapshot, allyTwoSnapshot.ownShipId));
    Assert::IsNotNull(Sensed(allyTwoSnapshot, allyOneSnapshot.ownShipId));

    // The rivals' Miners are docked side by side and sense for each side, but are sent to their owners alone; their Frigates, far from
    // the dock and each other, do not see each other.
    Game::FlightServer rivals(1, Game::ZoneKind::PvP, NoSafeZones());
    const TestPilot rivalOne(rivals, NEAR_WORLD, 3);
    const TestPilot rivalTwo(rivals, FAR_WORLD, 4);
    rivals.Tick();
    const Game::SectorSnapshot rivalOneSnapshot = rivalOne.Latest();
    const Game::SectorSnapshot rivalTwoSnapshot = rivalTwo.Latest();
    Assert::IsNull(Sensed(rivalOneSnapshot, rivalTwoSnapshot.ownShipId));
    Assert::IsNull(Sensed(rivalTwoSnapshot, rivalOneSnapshot.ownShipId));
  }

  TEST_METHOD(PlayersOfAnyFactionsFightInPvP)
  {
    // The second player's faction is not the first's, and neither is the drones'; a shot still strikes, and a drone still attacks.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot shooter(server, Game::SHIP_START_WORLD, 2);
    const TestPilot target(server, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 8.0f}, 7);
    server.Tick();
    const Game::EntityId targetId = target.Latest().ownShipId;
    shooter.Send(FIRE);
    shooter.Send(HOLD);
    const std::vector<Game::SectorSnapshot> snapshots =
      TickUntil(server, shooter, 60, [targetId](const Game::SectorSnapshot& _snapshot)
                { return !_snapshot.shotsEnded.empty() && _snapshot.shotsEnded[0].targetId == targetId; });
    Assert::IsTrue(snapshots.back().shotsEnded[0].reason == Game::ShotEndReason::Shield);

    Game::FlightServer droned(1, Game::ZoneKind::PvP, NoSafeZones());
    const TestPilot prey(droned, Game::SHIP_START_WORLD, 6);
    const Game::EntityId droneId = droned.AddDrone(NEAR_PATROL);
    int droneShots = 0;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      droned.Tick();
      for (const Game::SectorSnapshot& snapshot : prey.Drain())
      {
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    Assert::IsTrue(droneShots > 0);
  }

  TEST_METHOD(CommandsAreAppliedOneATickInOrder)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    // Three commands arrive before one tick: each still gets a tick of its own.
    pilot.Send(TURN_RIGHT);
    pilot.Send(HOLD);
    pilot.Send(FULL_AHEAD);
    server.Tick();
    Game::SectorSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.lastAppliedSequence);
    Assert::IsTrue(snapshot.ownShip.facing == Neuron::DirectionFromIndex(Neuron::DirectionIndex(Game::SHIP_START_FACING) + 1));

    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);

    server.Tick();
    snapshot = pilot.Latest();
    Assert::AreEqual(2u, snapshot.lastAppliedSequence);
    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);
    server.Tick();
    snapshot = pilot.Latest();
    Assert::AreEqual(3u, snapshot.lastAppliedSequence);
    Assert::IsTrue(snapshot.ownShip.speedTilesPerSecond > 0.0f); // the third command, and only now
  }

  TEST_METHOD(TheLastCommandHoldsWhileNoneArrive)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    pilot.Send(FULL_AHEAD);
    TickTimes(server, 30); // one command, thirty ticks: the throttle is held open
    Game::SectorSnapshot snapshot = pilot.Latest();
    Assert::AreEqual(1u, snapshot.lastAppliedSequence);
    Assert::IsTrue(snapshot.ownShip.speedTilesPerSecond > 1.0f);

    pilot.Send(ALL_STOP);
    TickTimes(server, 60);
    snapshot = pilot.Latest();
    Assert::AreEqual(2u, snapshot.lastAppliedSequence);
    Assert::AreEqual(0.0f, snapshot.ownShip.speedTilesPerSecond);
  }

  TEST_METHOD(AQueueTooLongDropsItsOldestCommands)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    const int sent = Game::COMMAND_QUEUE_LIMIT + 3;
    for (int index = 0; index < sent; ++index)
    {
      pilot.Send(HOLD);
    }
    server.Tick();
    // The three oldest were dropped: the first applied is the fourth sent.
    Assert::AreEqual(4u, pilot.Latest().lastAppliedSequence);
    TickTimes(server, Game::COMMAND_QUEUE_LIMIT - 1);
    Assert::AreEqual(static_cast<std::uint32_t>(sent), pilot.Latest().lastAppliedSequence);
  }

  TEST_METHOD(AShotIsSentOnceWhenFiredAndOnceWhenItEnds)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    pilot.Send(FIRE);
    server.Tick();
    const Game::SectorSnapshot first = pilot.Latest();
    Assert::AreEqual(std::size_t{1}, first.shotsFired.size());
    const Game::ShotFired& shot = first.shotsFired[0];
    Assert::AreEqual(1u, shot.tick);
    Assert::AreEqual(first.ownShipId, shot.shooterId);
    Assert::AreEqual(1u, shot.shooterSequence);
    Assert::IsTrue(shot.heading == Game::SHIP_START_FACING);
    const Neuron::WorldVector muzzleWorld =
      Game::SHIP_START_WORLD + Neuron::DirectionVector(Game::SHIP_START_FACING) * Game::LASER_MUZZLE_TILES;
    Assert::AreEqual(muzzleWorld.x, shot.originWorld.x, 1.0e-5f);
    Assert::AreEqual(muzzleWorld.y, shot.originWorld.y, 1.0e-5f);

    // Held fire shoots again a cooldown later, and on no tick between; the first shot ends once, where it ran out.
    pilot.Send(HOLD);
    TickTimes(server, Game::LASER_LIFETIME_TICKS);
    int fired = 0;
    std::vector<Game::ShotEnded> ended;
    for (const Game::SectorSnapshot& snapshot : pilot.Drain())
    {
      fired += static_cast<int>(snapshot.shotsFired.size());
      ended.insert(ended.end(), snapshot.shotsEnded.begin(), snapshot.shotsEnded.end());
    }
    Assert::AreEqual(0, fired); // the HOLD that followed released the trigger
    Assert::AreEqual(std::size_t{1}, ended.size());
    Assert::AreEqual(shot.shotId, ended[0].shotId);
    Assert::IsTrue(ended[0].reason == Game::ShotEndReason::Expired);
    Assert::AreEqual(1u + Game::LASER_LIFETIME_TICKS, ended[0].tick);
    // It ended where the client would have drawn it: on the line from its origin.
    const Neuron::WorldVector expectedWorld = Game::ShotPositionWorld(shot, static_cast<float>(Game::LASER_LIFETIME_TICKS));
    Assert::AreEqual(expectedWorld.x, ended[0].positionWorld.x, 1.0e-3f);
    Assert::AreEqual(expectedWorld.y, ended[0].positionWorld.y, 1.0e-3f);
  }

  TEST_METHOD(HoldingFireShootsAtTheCooldown)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    pilot.Send(FIRE);
    TickTimes(server, Game::LASER_COOLDOWN_TICKS + 1);
    const std::vector<Game::SectorSnapshot> snapshots = pilot.Drain();
    int fired = 0;
    for (const Game::SectorSnapshot& snapshot : snapshots)
    {
      fired += static_cast<int>(snapshot.shotsFired.size());
    }
    Assert::AreEqual(2, fired);
    Assert::AreEqual(std::size_t{1}, snapshots.front().shotsFired.size());
    Assert::AreEqual(std::size_t{1}, snapshots.back().shotsFired.size());
  }

  TEST_METHOD(EventsWaitForTheNextSnapshot)
  {
    // Every third tick: what happens between snapshots is all in the next one, each with its own tick.
    Game::FlightServer server(3, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot pilot(server);
    pilot.Send(FIRE);
    TickTimes(server, 2);
    std::vector<std::byte> nothing;
    Assert::IsFalse(pilot.transport->Receive(nothing));
    server.Tick();
    const std::vector<Game::SectorSnapshot> snapshots = pilot.Drain();
    Assert::AreEqual(std::size_t{1}, snapshots.size());
    Assert::AreEqual(3u, snapshots[0].tick);
    Assert::AreEqual(std::size_t{1}, snapshots[0].shotsFired.size());
    Assert::AreEqual(1u, snapshots[0].shotsFired[0].tick);
    Assert::AreEqual(1u, snapshots[0].lastAppliedSequence); // one command, applied and then held
  }

  TEST_METHOD(EachPilotFliesTheirOwnShip)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot moving(server);
    const TestPilot idle(server);
    moving.Send(FULL_AHEAD);
    TickTimes(server, 30);
    Assert::IsTrue(moving.Latest().ownShip.speedTilesPerSecond > 0.0f);
    const Game::SectorSnapshot still = idle.Latest();
    Assert::AreEqual(0.0f, still.ownShip.speedTilesPerSecond);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, still.ownShip.positionWorld.x);
  }

  TEST_METHOD(AMalformedCommandClosesTheConnectionAndRemovesTheShip)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot rogue(server);
    const TestPilot honest(server);
    Assert::IsTrue(rogue.transport->Send(std::vector<std::byte>{std::byte{0xFF}}));
    rogue.Send(FULL_AHEAD); // after the malformed one: must not count
    server.Tick();
    Assert::IsFalse(rogue.transport->IsOpen());
    server.Tick();
    Assert::AreEqual(SHIPS_PER_PLAYER, server.ShipCount());
    Assert::IsTrue(honest.transport->IsOpen());
    Assert::AreEqual(SHIPS_PER_PLAYER, honest.Latest().ships.size());
  }

  TEST_METHOD(APilotWhoLeavesTakesTheirShip)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    {
      const TestPilot leaving(server);
    }
    server.Tick();
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
  }

  TEST_METHOD(ADroneIsAnEnemyDestroyerOnPatrol)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    const TestPilot pilot(server);
    // Beyond DRONE_AGGRO_TILES of the start, inside the sensors.
    const std::vector<Neuron::WorldVector> patrolWorld = {{Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 12.0f},
                                                          {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 16.0f}};
    const Game::EntityId droneId = server.AddDrone(patrolWorld);
    Assert::AreEqual(std::size_t{1}, server.ShipCount()); // the player's arrive in the tick that reads its Hello
    server.Tick();
    Assert::AreEqual(1 + SHIPS_PER_PLAYER, server.ShipCount());
    const Game::SectorSnapshot first = pilot.Latest();
    Assert::IsTrue(droneId != first.ownShipId);
    const Game::SensedShip* drone = Sensed(first, droneId);
    Assert::IsNotNull(drone);
    Assert::AreEqual(Game::ENEMY_FACTION, drone->faction);
    Assert::IsTrue(drone->shipClass == Game::ShipClass::Destroyer);

    // Round and round between its two points, and it leaves the player alone.
    float leastY = patrolWorld[1].y;
    float mostY = patrolWorld[0].y;
    for (int tick = 0; tick < 20 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        drone = Sensed(snapshot, droneId);
        Assert::IsNotNull(drone);
        leastY = std::min(leastY, drone->positionWorld.y);
        mostY = std::max(mostY, drone->positionWorld.y);
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          Assert::IsTrue(shot.shooterId != droneId);
        }
      }
    }
    Assert::IsTrue(leastY < patrolWorld[0].y + 0.6f);
    Assert::IsTrue(mostY > patrolWorld[1].y - 0.6f);
  }

  TEST_METHOD(ADroneAttacksAPlayerWhoComesNear)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    const TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    int droneShots = 0;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    // At its own rate: half a player's.
    Assert::IsTrue(droneShots >= 5 * 60 / Game::DRONE_LASER_COOLDOWN_TICKS - 4);
    Assert::IsTrue(droneShots <= 5 * 60 / Game::DRONE_LASER_COOLDOWN_TICKS + 1);
  }

  TEST_METHOD(ADroneGivesUpOnAPlayerPastItsLeash)
  {
    // Only the player's Miners, docked at the start, are in a safe zone, so the drone has nothing but the Frigate to chase.
    const Game::SafeZones zones({MinerBerthFootprint()});
    for (std::size_t minerIndex = 0; minerIndex < Game::MINERS_PER_PLAYER; ++minerIndex)
    {
      Assert::IsTrue(zones.InSafeZone(Game::MinerDockWorld(minerIndex)));
    }
    Assert::IsFalse(zones.InSafeZone(Game::SHIP_START_WORLD));
    Assert::IsFalse(zones.InSafeZone(NEAR_PATROL[0]));
    Game::FlightServer server(1, Game::ZoneKind::PvP, zones); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);

    // Turn away from the drone, straight up the field, and fly until well past the leash, though still within the
    // sensors, so the drone can be watched.
    const Neuron::Direction away = Game::FacingToward({0.0f, -1.0f}, Game::SHIP_START_FACING);
    Game::SectorSnapshot snapshot;
    server.Tick();
    snapshot = pilot.Latest();
    for (int tick = 0; snapshot.ownShip.facing != away; ++tick)
    {
      Assert::IsTrue(tick < 60);
      pilot.Send({0, Game::ThrottleInput::Hold, Game::TurnToward(snapshot.ownShip.facing, away), false});
      server.Tick();
      snapshot = pilot.Latest();
    }
    const float stopYWorld = NEAR_PATROL[0].y - Game::DRONE_LEASH_TILES - 6.0f;
    for (int tick = 0; snapshot.ownShip.positionWorld.y > stopYWorld; ++tick)
    {
      Assert::IsTrue(tick < 20 * 60);
      pilot.Send(FULL_AHEAD);
      server.Tick();
      snapshot = pilot.Latest();
    }
    pilot.Send(ALL_STOP);
    TickTimes(server, 3 * 60);
    (void)pilot.Drain();

    // Back on its patrol, and no longer firing.
    int droneShots = 0;
    for (int tick = 0; tick < 10 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& late : pilot.Drain())
      {
        snapshot = late;
        for (const Game::ShotFired& shot : late.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    Assert::AreEqual(0, droneShots);
    const Game::SensedShip* drone = Sensed(snapshot, droneId);
    Assert::IsNotNull(drone);
    Assert::IsTrue(drone->positionWorld.y >= NEAR_PATROL[0].y - 1.0f);
  }
  TEST_METHOD(AShotDamagesTheDroneItStrikes)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL); // straight ahead of a player who has just entered
    pilot.Send(FIRE);
    pilot.Send(HOLD);
    const std::vector<Game::SectorSnapshot> snapshots =
      TickUntil(server, pilot, 60, [droneId](const Game::SectorSnapshot& _snapshot)
                { return !_snapshot.shotsEnded.empty() && _snapshot.shotsEnded[0].targetId == droneId; });
    // A drone has no shield: the hull takes it, and a sixth of it is gone.
    Assert::IsTrue(snapshots.back().shotsEnded[0].reason == Game::ShotEndReason::Hull);
    const Game::SensedShip* drone = Sensed(snapshots.back(), droneId);
    Assert::IsNotNull(drone);
    Assert::AreEqual(std::uint8_t{83}, drone->hullPercent);
    Assert::AreEqual(std::uint8_t{0}, drone->shieldPercent);
  }

  TEST_METHOD(SixHitsDestroyADroneWhichComesBackLater)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    pilot.Send(FIRE);
    std::vector<Game::SectorSnapshot> snapshots =
      TickUntil(server, pilot, 10 * 60, [](const Game::SectorSnapshot& _snapshot) { return !_snapshot.destroyed.empty(); });
    pilot.Send(HOLD);
    const Game::ShipDestroyed destroyed = snapshots.back().destroyed[0];
    Assert::AreEqual(droneId, destroyed.shipId);
    Assert::IsNull(Sensed(snapshots.back(), droneId));
    int hits = 0;
    for (const Game::ShotEnded& ended : All(snapshots, &Game::SectorSnapshot::shotsEnded))
    {
      hits += ended.targetId == droneId ? 1 : 0;
    }
    Assert::AreEqual(6, hits);
    Assert::AreEqual(SHIPS_PER_PLAYER, server.ShipCount());

    // Ten seconds on, a new drone arrives at the start of the same patrol.
    const std::uint32_t destroyedTick = destroyed.tick;
    snapshots = TickUntil(server, pilot, Game::DRONE_RESPAWN_TICKS + 1,
                          [](const Game::SectorSnapshot& _snapshot) { return !_snapshot.arrived.empty(); });
    const Game::ShipArrived arrived = snapshots.back().arrived[0];
    Assert::AreEqual(destroyedTick + static_cast<std::uint32_t>(Game::DRONE_RESPAWN_TICKS), arrived.tick);
    Assert::IsTrue(arrived.shipId > droneId); // a new entity: ids are never reused
    Assert::AreEqual(NEAR_PATROL[0].x, arrived.positionWorld.x);
    Assert::AreEqual(NEAR_PATROL[0].y, arrived.positionWorld.y);
    const Game::SensedShip* returned = Sensed(snapshots.back(), arrived.shipId);
    Assert::IsNotNull(returned);
    Assert::AreEqual(std::uint8_t{100}, returned->hullPercent);
  }

  TEST_METHOD(APlayersShipIsWornDownDestroyedAndComesBack)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    const TestPilot pilot(server);
    server.Tick();
    const Game::EntityId firstShipId = pilot.Latest().ownShipId;
    server.AddDrone(NEAR_PATROL);

    std::vector<Game::SectorSnapshot> snapshots =
      TickUntil(server, pilot, 20 * 60, [](const Game::SectorSnapshot& _snapshot) { return _snapshot.ownShipId == 0; });
    // Shield first, four hits, then the hull, ten more.
    std::vector<Game::ShotEndReason> reasons;
    for (const Game::ShotEnded& ended : All(snapshots, &Game::SectorSnapshot::shotsEnded))
    {
      if (ended.targetId == firstShipId)
      {
        reasons.push_back(ended.reason);
      }
    }
    Assert::AreEqual(std::size_t{14}, reasons.size());
    for (std::size_t index = 0; index < reasons.size(); ++index)
    {
      Assert::IsTrue(reasons[index] == (index < 4 ? Game::ShotEndReason::Shield : Game::ShotEndReason::Hull));
    }
    // The player sees their own ship go, and the view is told where.
    const Game::SectorSnapshot lost = snapshots.back(); // a copy: snapshots is reused below
    Assert::AreEqual(std::size_t{1}, lost.destroyed.size());
    Assert::AreEqual(firstShipId, lost.destroyed[0].shipId);
    Assert::AreEqual(lost.destroyed[0].positionWorld.x, lost.ownShip.positionWorld.x);
    Assert::AreEqual(lost.destroyed[0].positionWorld.y, lost.ownShip.positionWorld.y);
    Assert::IsNull(Sensed(lost, firstShipId));

    // Three seconds later a new Frigate arrives at the start, at full strength.
    snapshots =
      TickUntil(server, pilot, Game::RESPAWN_TICKS + 1, [](const Game::SectorSnapshot& _snapshot) { return _snapshot.ownShipId != 0; });
    const Game::SectorSnapshot& back = snapshots.back();
    Assert::AreEqual(lost.tick + static_cast<std::uint32_t>(Game::RESPAWN_TICKS), back.tick);
    Assert::IsTrue(back.ownShipId > firstShipId);
    Assert::AreEqual(std::size_t{1}, back.arrived.size());
    Assert::AreEqual(back.ownShipId, back.arrived[0].shipId);
    Assert::AreEqual(Game::SHIP_START_WORLD.x, back.ownShip.positionWorld.x);
    Assert::AreEqual(Game::SHIP_START_WORLD.y, back.ownShip.positionWorld.y);
    const Game::SensedShip* own = Sensed(back, back.ownShipId);
    Assert::IsNotNull(own);
    Assert::AreEqual(std::uint8_t{100}, own->hullPercent);
    Assert::AreEqual(std::uint8_t{100}, own->shieldPercent);
  }

  TEST_METHOD(AShipArrivesAndComesBackWhereThePilotWasSent)
  {
    // Not the default start, and beside the drones' patrol so one attacks at once.
    constexpr Neuron::WorldVector ARRIVAL_WORLD{Game::SHIP_START_WORLD.x - 3.0f, Game::SHIP_START_WORLD.y + 1.0f};
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    const TestPilot pilot(server, ARRIVAL_WORLD);
    server.Tick();
    const Game::SectorSnapshot first = pilot.Latest();
    Assert::AreEqual(ARRIVAL_WORLD.x, first.ownShip.positionWorld.x);
    Assert::AreEqual(ARRIVAL_WORLD.y, first.ownShip.positionWorld.y);
    const Game::ShipArrived* arrived = ArrivalOf(first, first.ownShipId);
    Assert::IsNotNull(arrived);
    Assert::AreEqual(ARRIVAL_WORLD.x, arrived->positionWorld.x);
    Assert::AreEqual(ARRIVAL_WORLD.y, arrived->positionWorld.y);
    server.AddDrone(NEAR_PATROL);

    std::vector<Game::SectorSnapshot> snapshots =
      TickUntil(server, pilot, 20 * 60, [](const Game::SectorSnapshot& _snapshot) { return _snapshot.ownShipId == 0; });
    snapshots =
      TickUntil(server, pilot, Game::RESPAWN_TICKS + 1, [](const Game::SectorSnapshot& _snapshot) { return _snapshot.ownShipId != 0; });
    const Game::SectorSnapshot& back = snapshots.back();
    Assert::IsTrue(back.ownShipId > first.ownShipId);
    Assert::AreEqual(ARRIVAL_WORLD.x, back.ownShip.positionWorld.x);
    Assert::AreEqual(ARRIVAL_WORLD.y, back.ownShip.positionWorld.y);
    arrived = ArrivalOf(back, back.ownShipId);
    Assert::IsNotNull(arrived);
    Assert::AreEqual(ARRIVAL_WORLD.x, arrived->positionWorld.x);
    Assert::AreEqual(ARRIVAL_WORLD.y, arrived->positionWorld.y);
  }

  TEST_METHOD(AlliesInPvEPassThroughEachOther)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvE, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    const TestPilot first(server);
    const TestPilot second(server);
    TickTimes(server, 2);
    const Game::SectorSnapshot snapshot = first.Latest();
    Assert::IsTrue(snapshot.collisions.empty());
    Assert::AreEqual(Game::SHIP_START_WORLD.y, snapshot.ownShip.positionWorld.y); // not pushed apart
    Assert::AreEqual(Game::SHIP_START_WORLD.y, second.Latest().ownShip.positionWorld.y);
  }

  TEST_METHOD(ARamStopsBothShipsAndDamagesByClosingSpeed)
  {
    // Two players in a PvP zone can ram each other. They enter on top of each other, and are only pushed apart.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot rammer(server);
    TestPilot rammed(server);
    server.Tick();
    Assert::IsTrue(rammer.Latest().collisions.empty());
    const Game::SectorSnapshot afterEntry = rammed.Latest();
    Assert::IsTrue(afterEntry.collisions.empty());
    Assert::IsTrue(afterEntry.ownShip.positionWorld.y > Game::SHIP_START_WORLD.y); // pushed along +y, the way both face

    // The rammed ship flies ahead along +y and stops; the rammer follows at full speed into it.
    rammed.Send(FULL_AHEAD);
    TickTimes(server, 90);
    rammed.Send(ALL_STOP);
    TickTimes(server, 60);
    (void)rammed.Drain();
    rammer.Send(FULL_AHEAD);
    const std::vector<Game::SectorSnapshot> snapshots =
      TickUntil(server, rammer, 10 * 60, [](const Game::SectorSnapshot& _snapshot) { return !_snapshot.collisions.empty(); });
    const Game::SectorSnapshot& hit = snapshots.back();
    const Game::ShipsCollided collision = hit.collisions[0];
    // At up to 4 tiles a second into a stopped ship: at most 24 each, which the shields take.
    Assert::IsTrue(collision.firstHit == Game::HitKind::Shield);
    Assert::IsTrue(collision.secondHit == Game::HitKind::Shield);
    Assert::AreEqual(0.0f, hit.ownShip.speedTilesPerSecond);
    const Game::SensedShip* rammedShip = Sensed(hit, collision.secondId);
    Assert::IsNotNull(rammedShip);
    Assert::IsTrue(rammedShip->shieldPercent < 100 && rammedShip->shieldPercent >= 40);
    // It costs the rammer as much as the rammed.
    const Game::SensedShip* rammerShip = Sensed(hit, hit.ownShipId);
    Assert::IsNotNull(rammerShip);
    Assert::AreEqual(rammedShip->shieldPercent, rammerShip->shieldPercent);
    // Pushed apart until they just touch.
    Assert::IsFalse(Neuron::Overlaps(Game::ShipBoundsWorld(hit.ownShip.positionWorld), Game::ShipBoundsWorld(rammedShip->positionWorld)));
    Assert::IsTrue(Neuron::Length(rammedShip->positionWorld - hit.ownShip.positionWorld) < 2.0f * Game::SHIP_HALF_EXTENT_TILES + 0.01f);

    // Nudging into it at a crawl stops both again, without damage.
    const std::uint8_t shieldBefore = rammedShip->shieldPercent;
    rammer.Send(FULL_AHEAD);
    rammer.Send(HOLD);
    const std::vector<Game::SectorSnapshot> nudged =
      TickUntil(server, rammer, 5 * 60, [](const Game::SectorSnapshot& _snapshot) { return !_snapshot.collisions.empty(); });
    const Game::ShipsCollided nudge = nudged.back().collisions[0];
    Assert::IsTrue(nudge.firstHit == Game::HitKind::None);
    Assert::IsTrue(nudge.secondHit == Game::HitKind::None);
    Assert::AreEqual(0.0f, nudged.back().ownShip.speedTilesPerSecond);
    Assert::IsTrue(Sensed(nudged.back(), collision.secondId)->shieldPercent >= shieldBefore);
  }

  TEST_METHOD(APushThatMovesAShipIntoAThirdIsResolvedInTheSameTick)
  {
    // A and B overlap and are pushed apart, which carries B into C, which did not overlap B where B arrived. The pairs are
    // taken in order, each on where its ships stand then, so B and C are pushed apart in the same tick.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    const float side = 2.0f * Game::SHIP_HALF_EXTENT_TILES;
    // Placed so that the grid, whose cells are one ship wide, has C two cells from B's neighborhood: only knowing that B moved
    // finds the pair.
    const Neuron::WorldVector aWorld{-101.135f, 24.0f};
    TestPilot a(server, aWorld);
    TestPilot b(server, {aWorld.x + 0.3f, aWorld.y});
    TestPilot c(server, {aWorld.x + 0.3f + side + 0.05f, aWorld.y});
    server.Tick();

    // A and B overlap by side - 0.3 = 0.5 and are pushed 0.25 each, and a margin.
    constexpr float MARGIN = 1.0e-3f;
    const float bAfterAB = aWorld.x + 0.3f + 0.25f + MARGIN;
    // B's right edge is then 0.201 past C's left, and the two are pushed half that apiece.
    const float overlapBC = bAfterAB + Game::SHIP_HALF_EXTENT_TILES - (aWorld.x + 0.3f + side + 0.05f - Game::SHIP_HALF_EXTENT_TILES);
    const float push = overlapBC / 2.0f + MARGIN;
    Assert::AreEqual(aWorld.x - 0.25f - MARGIN, a.Latest().ownShip.positionWorld.x, 1.0e-4f);
    Assert::AreEqual(bAfterAB - push, b.Latest().ownShip.positionWorld.x, 1.0e-4f);
    Assert::AreEqual(aWorld.x + 0.3f + side + 0.05f + push, c.Latest().ownShip.positionWorld.x, 1.0e-4f);
  }

  TEST_METHOD(ASectorIsPvPWithTheStarbasesSafeZoneByDefault)
  {
    // The player arrives inside the zone beside the Starbase, where a drone ahead of them neither fires nor is fired on.
    Game::FlightServer server(1);
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    Assert::IsTrue(Game::MvpSafeZones().InSafeZone(Game::SHIP_START_WORLD));
    pilot.Send(FIRE);
    int droneShots = 0;
    bool anyDamage = false;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
        for (const Game::ShotEnded& ended : snapshot.shotsEnded)
        {
          anyDamage = anyDamage || ended.targetId != 0;
        }
      }
    }
    Assert::AreEqual(0, droneShots);
    Assert::IsFalse(anyDamage);
  }

  TEST_METHOD(ADroneDoesNotTakeAPlayerInASafeZoneAsItsTarget)
  {
    // The player starts inside the zone and the drone, 8 tiles ahead, outside it.
    const Game::SafeZones zones = ZoneAtOffset(-11.0f);
    Assert::IsTrue(zones.InSafeZone(Game::SHIP_START_WORLD));
    Assert::IsFalse(zones.InSafeZone(NEAR_PATROL[0]));
    Game::FlightServer server(1, Game::ZoneKind::PvP, zones);
    const TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    int droneShots = 0;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          droneShots += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    Assert::AreEqual(0, droneShots);

    // The same drone attacks the same player once there is no zone.
    Game::FlightServer open(1, Game::ZoneKind::PvP, NoSafeZones());
    const TestPilot target(open);
    const Game::EntityId attackerId = open.AddDrone(NEAR_PATROL);
    int attackerShots = 0;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      open.Tick();
      for (const Game::SectorSnapshot& snapshot : target.Drain())
      {
        for (const Game::ShotFired& shot : snapshot.shotsFired)
        {
          attackerShots += shot.shooterId == attackerId ? 1 : 0;
        }
      }
    }
    Assert::IsTrue(attackerShots > 0);
  }

  TEST_METHOD(ADroneBreaksOffWhenItsTargetEntersASafeZone)
  {
    // The zone begins 2 tiles north of the start. The drone is 8 tiles south of the start, 16 from the zone's edge: nearer
    // than its leash, so only the zone can make it let go.
    // A second zone round the player's docked Miners keeps the drone from turning on them instead.
    const Game::SafeZones zones(
      {{Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y - 15.0f, Game::SHIP_START_WORLD.x + 1.0f, Game::SHIP_START_WORLD.y - 14.0f},
       MinerBerthFootprint()});
    Assert::IsFalse(zones.InSafeZone(Game::SHIP_START_WORLD));
    Assert::IsFalse(zones.InSafeZone(NEAR_PATROL[0]));
    for (std::size_t minerIndex = 0; minerIndex < Game::MINERS_PER_PLAYER; ++minerIndex)
    {
      Assert::IsTrue(zones.InSafeZone(Game::MinerDockWorld(minerIndex)));
    }
    Game::FlightServer server(1, Game::ZoneKind::PvP, zones);
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);

    const Neuron::Direction away = Game::FacingToward({0.0f, -1.0f}, Game::SHIP_START_FACING);
    Game::SectorSnapshot snapshot;
    server.Tick();
    snapshot = pilot.Latest();
    int shotsOutside = 0;
    for (int tick = 0; snapshot.ownShip.facing != away; ++tick)
    {
      Assert::IsTrue(tick < 60);
      pilot.Send({0, Game::ThrottleInput::Hold, Game::TurnToward(snapshot.ownShip.facing, away), false});
      server.Tick();
      for (const Game::SectorSnapshot& received : pilot.Drain())
      {
        snapshot = received;
        for (const Game::ShotFired& shot : received.shotsFired)
        {
          shotsOutside += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    // Flying north out of the drone's reach, until well inside the zone.
    const float stopYWorld = Game::SHIP_START_WORLD.y - 6.0f;
    for (int tick = 0; snapshot.ownShip.positionWorld.y > stopYWorld; ++tick)
    {
      Assert::IsTrue(tick < 20 * 60);
      pilot.Send(FULL_AHEAD);
      server.Tick();
      for (const Game::SectorSnapshot& received : pilot.Drain())
      {
        snapshot = received;
        for (const Game::ShotFired& shot : received.shotsFired)
        {
          shotsOutside += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    Assert::IsTrue(zones.InSafeZone(snapshot.ownShip.positionWorld));
    Assert::IsTrue(shotsOutside > 0); // it was being attacked until the zone

    // Inside, it is left alone; the drone goes back to its patrol, which is within its leash of the player all the while.
    pilot.Send(ALL_STOP);
    TickTimes(server, 60);
    (void)pilot.Drain();
    int shotsInside = 0;
    for (int tick = 0; tick < 10 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& late : pilot.Drain())
      {
        snapshot = late;
        for (const Game::ShotFired& shot : late.shotsFired)
        {
          shotsInside += shot.shooterId == droneId ? 1 : 0;
        }
      }
    }
    Assert::AreEqual(0, shotsInside);
    const Game::SensedShip* drone = Sensed(snapshot, droneId);
    Assert::IsNotNull(drone);
    Assert::IsTrue(drone->positionWorld.y >= NEAR_PATROL[0].y - 1.0f);
  }

  TEST_METHOD(ShotsAndShipsPassThroughAShipInASafeZone)
  {
    // The zone begins 15 tiles ahead of the start, so the second ship's stopping place, 6 tiles ahead, is inside it, and the
    // shooter's, at the start, is not.
    const Game::SafeZones zones = ZoneAtOffset(15.0f);
    Assert::IsFalse(zones.InSafeZone(Game::SHIP_START_WORLD));
    Assert::IsTrue(zones.InSafeZone({Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 6.0f + 3.0f}));
    const PassThroughOutcome inside = ShootAndRamAShipAhead(zones);
    Assert::IsFalse(inside.shotStruck);
    Assert::IsFalse(inside.collided);

    // Without the zone the same shot strikes and the same flight rams.
    const PassThroughOutcome open = ShootAndRamAShipAhead(NoSafeZones());
    Assert::IsTrue(open.shotStruck);
    Assert::IsTrue(open.collided);
  }

  TEST_METHOD(NobodyFiresOutOfASafeZone)
  {
    // The player starts inside the zone, with a drone 8 tiles ahead outside it, and holds the trigger.
    const Game::SafeZones zones = ZoneAtOffset(-11.0f);
    Game::FlightServer server(1, Game::ZoneKind::PvP, zones);
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    pilot.Send(FIRE);
    int shots = 0;
    bool struck = false;
    for (int tick = 0; tick < 3 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        shots += static_cast<int>(snapshot.shotsFired.size());
        for (const Game::ShotEnded& ended : snapshot.shotsEnded)
        {
          struck = struck || ended.targetId == droneId;
        }
      }
    }
    Assert::AreEqual(0, shots); // the gun holds fire in the zone (ADR-038)
    Assert::IsFalse(struck);
  }

  TEST_METHOD(AShipInASafeZoneHoldsFireAndKeepsItsGunReady)
  {
    // The zone's edge is 2 tiles ahead of the start on its column; the player starts inside it, with the trigger held and nothing
    // in the sector to shoot at: no shot leaves the gun, and the cooldown is never started.
    const Game::SafeZones zones = ZoneAtOffset(-11.0f);
    Assert::IsTrue(zones.InSafeZone(Game::SHIP_START_WORLD));
    Game::FlightServer server(1, Game::ZoneKind::PvP, zones);
    TestPilot pilot(server);
    pilot.Send(FIRE);
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        Assert::IsTrue(snapshot.shotsFired.empty());
        Assert::AreEqual(std::uint8_t{0}, snapshot.ownLaserCooldownTicks);
      }
    }

    // Flying out with the trigger held, it fires on the first tick it is outside, and not before.
    const Game::ShipCommand outWithFire{0, Game::ThrottleInput::Raise, Game::TurnInput::None, true};
    bool wasInside = true;
    int shots = 0;
    for (int tick = 0; tick < 20 * 60 && shots == 0; ++tick)
    {
      pilot.Send(outWithFire);
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        const bool inside = zones.InSafeZone(snapshot.ownShip.positionWorld);
        shots += static_cast<int>(snapshot.shotsFired.size());
        Assert::AreEqual(!inside, !snapshot.shotsFired.empty());
        if (!snapshot.shotsFired.empty())
        {
          Assert::IsTrue(wasInside); // the first outside: the tick before it, the ship was inside
          Assert::AreEqual(snapshot.tick, snapshot.shotsFired[0].tick);
        }
        wasInside = inside;
      }
    }
    Assert::AreEqual(1, shots);
  }

  TEST_METHOD(EveryPlayerIsSentTheWholeBeltFirstAndThenWhatChanges)
  {
    Game::FlightServer server(1);
    TestPilot nearby(server);
    TestPilot distant(server, {5.0f, 45.0f}, 7); // the far corner, on a side of its own: its sensors reach nowhere near the belt
    server.Tick();
    const std::size_t rockCount = server.Belt().Rocks().size();
    Assert::AreEqual(static_cast<std::size_t>(Game::BELT_START_ROCKS), rockCount);
    for (const TestPilot* pilot : {&nearby, &distant})
    {
      const Game::SectorSnapshot first = pilot->Latest();
      Assert::AreEqual(rockCount, first.rocksEntered.size());
      Assert::AreEqual(server.Belt().Rocks()[2].id, first.rocksEntered[2].rock.id);
      Assert::AreEqual(server.Belt().Rocks()[2].entryTick, first.rocksEntered[2].rock.entryTick);
    }

    // Nothing happens to the belt: nothing about it is sent.
    server.Tick();
    for (const TestPilot* pilot : {&nearby, &distant})
    {
      const Game::SectorSnapshot quiet = pilot->Latest();
      Assert::IsTrue(quiet.rocksEntered.empty() && quiet.rocksChanged.empty() && quiet.rocksGone.empty());
    }

    // A rock mined between ticks: every player hears of it with the next tick.
    const Game::RockId minedId = server.Belt().Rocks().front().id;
    Assert::IsTrue(server.Belt().Mine(minedId, Game::ROCK_ORE_LARGE) > 0);
    server.Tick();
    for (const TestPilot* pilot : {&nearby, &distant})
    {
      const Game::SectorSnapshot news = pilot->Latest();
      Assert::AreEqual(std::size_t{1}, news.rocksGone.size());
      Assert::AreEqual(minedId, news.rocksGone[0].id);
    }

    // A player who joins now is sent the belt as it is, without the rock that went.
    TestPilot late(server);
    server.Tick();
    const Game::SectorSnapshot lateFirst = late.Latest();
    Assert::AreEqual(rockCount - 1, lateFirst.rocksEntered.size());
    Assert::IsTrue(lateFirst.rocksGone.empty());
  }

  TEST_METHOD(ARockStopsAShipAndAShotOnTheServer)
  {
    // One Large rock, six tiles straight ahead of where a player enters, and no refill.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    const Game::Rock rock{1u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 0u, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 6.0f}};
    Game::BeltState state;
    state.rocks = {rock};
    state.nextRockId = 2;
    state.nextRefillTick = 1000000u;
    server.Belt().Restore(state);
    TestPilot pilot(server);

    pilot.Send(FIRE);
    pilot.Send(HOLD);
    std::vector<Game::ShotEnded> ended;
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS + 2; ++tick)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        ended.insert(ended.end(), snapshot.shotsEnded.begin(), snapshot.shotsEnded.end());
      }
    }
    Assert::AreEqual(std::size_t{1}, ended.size());
    Assert::IsTrue(ended[0].reason == Game::ShotEndReason::Rock);
    Assert::AreEqual(rock.entryWorld.y - Game::ROCK_RADIUS_LARGE_TILES - Game::LASER_HIT_STANDOFF_TILES, ended[0].positionWorld.y, 1.0e-3f);

    // Full ahead into it: the ship stops at its edge and never enters it. The rock drifts on across its nose, and the ship,
    // still pressing, follows its edge round, held short of its middle.
    pilot.Send(FULL_AHEAD);
    Game::SectorSnapshot snapshot;
    for (int tick = 0; tick < 5 * 60; ++tick)
    {
      server.Tick();
      snapshot = pilot.Latest();
      Assert::IsFalse(Game::SquareOverlapsCircle(Game::ShipBoundsWorld(snapshot.ownShip.positionWorld),
                                                 Game::RockPositionWorld(rock, snapshot.tick), Game::ROCK_RADIUS_LARGE_TILES));
    }
    Assert::AreEqual(Game::SHIP_START_WORLD.x, snapshot.ownShip.positionWorld.x);
    Assert::IsTrue(snapshot.ownShip.positionWorld.y >=
                   rock.entryWorld.y - Game::ROCK_RADIUS_LARGE_TILES - Game::SHIP_HALF_EXTENT_TILES - 1.0e-3f);
    Assert::IsTrue(snapshot.ownShip.positionWorld.y < rock.entryWorld.y - Game::ROCK_RADIUS_LARGE_TILES);
  }

  TEST_METHOD(AConnectionHasNoShipAndIsSentNothingBeforeItsHello)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    const std::unique_ptr<Neuron::LoopbackTransport> silent = ConnectSilently(server);
    TickTimes(server, 3);
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
    std::vector<std::byte> message;
    Assert::IsFalse(silent->Receive(message));
    Assert::IsTrue(silent->IsOpen());

    Assert::IsTrue(silent->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, NewTestPlayerId()})));
    server.Tick();
    Assert::AreEqual(SHIPS_PER_PLAYER, server.ShipCount());
    Assert::IsTrue(silent->Receive(message));
    Game::SectorSnapshot snapshot;
    Assert::IsTrue(Game::Decode(message, snapshot));
    Assert::AreEqual(4u, snapshot.tick);
    Assert::IsTrue(snapshot.ownShipId != 0);
  }

  TEST_METHOD(AnythingButAHelloFirstClosesTheConnection)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    const std::unique_ptr<Neuron::LoopbackTransport> commander = ConnectSilently(server);
    Assert::IsTrue(commander->Send(Game::Encode(FULL_AHEAD)));
    Assert::IsTrue(commander->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, NewTestPlayerId()}))); // too late
    server.Tick();
    Assert::IsFalse(commander->IsOpen());
    server.Tick();
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
  }

  TEST_METHOD(ASecondHelloClosesTheConnection)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    const TestPilot honest(server);
    server.Tick();
    Assert::AreEqual(2 * SHIPS_PER_PLAYER, server.ShipCount());
    Assert::IsTrue(pilot.transport->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, pilot.playerId})));
    server.Tick();
    Assert::IsFalse(pilot.transport->IsOpen());
    server.Tick();
    Assert::AreEqual(SHIPS_PER_PLAYER, server.ShipCount());
    Assert::IsTrue(honest.transport->IsOpen());
  }

  TEST_METHOD(ANilIdOrAnotherProtocolVersionIsRefused)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    const std::unique_ptr<Neuron::LoopbackTransport> nobody = ConnectSilently(server);
    Assert::IsTrue(nobody->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, Game::NO_PLAYER})));
    const std::unique_ptr<Neuron::LoopbackTransport> older = ConnectSilently(server);
    Assert::IsTrue(older->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION - 1, NewTestPlayerId()})));
    const std::unique_ptr<Neuron::LoopbackTransport> newer = ConnectSilently(server);
    Assert::IsTrue(newer->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION + 1, NewTestPlayerId()})));
    server.Tick();
    Assert::IsFalse(nobody->IsOpen());
    Assert::IsFalse(older->IsOpen());
    Assert::IsFalse(newer->IsOpen());
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
  }

  TEST_METHOD(AnIdAlreadyConnectedIsRefused)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot first(server);
    server.Tick();
    const TestPilot impostor(server, first.playerId);
    server.Tick();
    Assert::IsFalse(impostor.transport->IsOpen());
    Assert::IsTrue(first.transport->IsOpen());
    Assert::AreEqual(SHIPS_PER_PLAYER, server.ShipCount());
    first.Send(FULL_AHEAD);
    TickTimes(server, 10);
    Assert::IsTrue(first.Latest().ownShip.speedTilesPerSecond > 0.0f);
  }

  TEST_METHOD(APlayerWhoComesBackTakesUpTheirShipWhereTheyLeftIt)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    constexpr Game::Faction FACTION = 4;
    std::optional<TestPilot> pilot;
    pilot.emplace(server, NewTestPlayerId(), Game::SHIP_START_WORLD, FACTION);
    const Game::PlayerId playerId = pilot->playerId;
    pilot->Send(TURN_RIGHT);
    pilot->Send(FULL_AHEAD);
    TickTimes(server, 40);
    const Game::SectorSnapshot left = pilot->Latest();
    Assert::IsTrue(left.ownShip.speedTilesPerSecond > 0.0f);
    const Game::ShipRecord kept = RecordOf(server.Capture(), playerId).frigate;

    // Gone: the ship leaves the sector, and the player is kept as they were, ship and all.
    pilot.reset();
    TickTimes(server, 30);
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
    const Game::PlayerRecord away = RecordOf(server.Capture(), playerId);
    Assert::AreEqual(FACTION, away.faction);
    AssertSameShip(kept, away.frigate);

    // Back, asking to arrive elsewhere and on another side, which only a new player gets: the ship arrives where it was.
    pilot.emplace(server, playerId, Neuron::WorldVector{-40.0f, -40.0f}, Game::PLAYER_FACTION);
    server.Tick();
    const Game::SectorSnapshot back = pilot->Latest();
    Assert::IsTrue(back.ownShipId != 0 && back.ownShipId != left.ownShipId);
    Assert::AreEqual(SHIPS_PER_PLAYER, back.arrived.size()); // the Miners come back with it
    const Game::ShipArrived* arrived = ArrivalOf(back, back.ownShipId);
    Assert::IsNotNull(arrived);
    Assert::AreEqual(kept.flight.positionWorld.x, arrived->positionWorld.x);
    Assert::AreEqual(kept.flight.positionWorld.y, arrived->positionWorld.y);
    Assert::IsTrue(back.ownShip.facing == kept.flight.facing);
    Assert::AreEqual(kept.flight.speedTilesPerSecond, back.ownShip.speedTilesPerSecond); // flying on at the speed it had
    Assert::AreEqual(FACTION, Sensed(back, back.ownShipId)->faction);
  }

  TEST_METHOD(CaptureKeepsEveryPlayerByIdConnectedOrNotAndEveryDrone)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    server.AddDrone(FAR_PATROL);
    const Game::PlayerId stayingId = TestPlayerId(0x7000);
    const Game::PlayerId leavingId = TestPlayerId(0x6000);
    const TestPilot staying(server, stayingId, Game::SHIP_START_WORLD, 3);
    std::optional<TestPilot> leaving;
    leaving.emplace(server, leavingId, Neuron::WorldVector{Game::SHIP_START_WORLD.x + 4.0f, Game::SHIP_START_WORLD.y});
    TickTimes(server, 5);
    leaving.reset();
    TickTimes(server, 5);

    const Game::UniverseRecord universe = server.Capture();
    Assert::AreEqual(10u, universe.tick);
    Assert::AreEqual(std::size_t{2}, universe.players.size());
    Assert::IsTrue(universe.players[0].id == leavingId); // ordered by id
    Assert::IsTrue(universe.players[1].id == stayingId);
    Assert::AreEqual(Game::Faction{3}, universe.players[1].faction);
    Assert::AreEqual(Game::SHIP_START_WORLD.x + 4.0f, universe.players[0].arrivalWorld.x);
    Assert::AreEqual(Game::FRIGATE_HULL, universe.players[1].frigate.hull);
    Assert::AreEqual(Game::FRIGATE_SHIELD, universe.players[1].frigate.shield);
    Assert::IsFalse(universe.players[0].frigate.destroyed);
    Assert::AreEqual(std::size_t{1}, universe.drones.size());
    Assert::AreEqual(Game::DRONE_HULL, universe.drones[0].ship.hull);
    Assert::IsFalse(universe.drones[0].ship.destroyed);
  }

  TEST_METHOD(ARestoredServerSendsAReturningPlayerTheSameSnapshot)
  {
    // One server runs on: a player is shot at, flies, and leaves with an ally of theirs who shot them; it is captured, and the
    // player comes back. A second server restored from the capture has the same player come back. Their snapshots match.
    Game::FlightServer running(1, Game::ZoneKind::PvP, NoSafeZones());
    running.AddDrone(FAR_PATROL);
    std::optional<TestPilot> target;
    target.emplace(running, NewTestPlayerId(), Neuron::WorldVector{Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 8.0f},
                   Game::Faction{2});
    std::optional<TestPilot> shooter;
    shooter.emplace(running, NewTestPlayerId(), Game::SHIP_START_WORLD, Game::Faction{2});
    const Game::PlayerId targetId = target->playerId;
    shooter->Send(FIRE);
    shooter->Send(HOLD);
    TickTimes(running, 30);
    target->Send(TURN_RIGHT);
    target->Send(FULL_AHEAD);
    TickTimes(running, 25);
    const Game::SectorSnapshot beforeLeaving = target->Latest();
    Assert::IsTrue(beforeLeaving.ownShip.speedTilesPerSecond > 0.0f);
    Assert::IsTrue(Sensed(beforeLeaving, beforeLeaving.ownShipId)->shieldPercent < 100); // the shot struck
    target.reset();
    shooter.reset();
    running.Tick();
    const Game::UniverseRecord universe = running.Capture();

    target.emplace(running, targetId);
    running.Tick();
    const Game::SectorSnapshot expected = target->Latest();

    Game::FlightServer restored(1, Game::ZoneKind::PvP, NoSafeZones());
    restored.AddDrone(FAR_PATROL);
    restored.Restore(universe);
    const TestPilot returning(restored, targetId);
    restored.Tick();
    const Game::SectorSnapshot actual = returning.Latest();

    Assert::IsTrue(expected.ownShipId != 0);
    AssertSameButIds(expected, actual);
  }

  TEST_METHOD(ARestoredPlayerWhoWasDestroyedComesBackOnTheirCountdown)
  {
    constexpr Neuron::WorldVector LOST_WORLD{10.0f, -5.0f};
    constexpr Neuron::WorldVector ARRIVAL_WORLD{-20.0f, 30.0f};
    Game::UniverseRecord universe;
    universe.tick = 5000;
    Game::PlayerRecord player;
    player.id = NewTestPlayerId();
    player.faction = 6;
    player.arrivalWorld = ARRIVAL_WORLD;
    player.frigate.flight.positionWorld = LOST_WORLD;
    player.frigate.destroyed = true;
    player.frigate.respawnTicks = 10;
    universe.players.push_back(player);

    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones()); // a snapshot every tick, so each tick can be checked
    server.Restore(universe);
    const TestPilot pilot(server, player.id);
    TickTimes(server, 9);
    const Game::SectorSnapshot waiting = pilot.Latest();
    Assert::AreEqual(5009u, waiting.tick);
    Assert::AreEqual(Game::EntityId{0}, waiting.ownShipId);
    Assert::AreEqual(LOST_WORLD.x, waiting.ownShip.positionWorld.x); // the view stays where the ship was lost
    server.Tick();
    const Game::SectorSnapshot back = pilot.Latest();
    Assert::IsTrue(back.ownShipId != 0);
    Assert::AreEqual(ARRIVAL_WORLD.x, back.ownShip.positionWorld.x);
    Assert::AreEqual(ARRIVAL_WORLD.y, back.ownShip.positionWorld.y);
    Assert::AreEqual(Game::Faction{6}, Sensed(back, back.ownShipId)->faction);
  }

  TEST_METHOD(RestoredDronesAreAsTheyWereAndBackOnPatrol)
  {
    Game::FlightServer running(1);
    running.AddDrone(FAR_PATROL);
    TickTimes(running, 100);
    const Game::UniverseRecord universe = running.Capture();

    Game::FlightServer restored(1);
    restored.AddDrone(FAR_PATROL);
    restored.Restore(universe);
    Assert::AreEqual(universe.tick, restored.CurrentTick());
    Assert::AreEqual(std::size_t{1}, restored.ShipCount());
    const Game::UniverseRecord again = restored.Capture();
    Assert::AreEqual(std::size_t{1}, again.drones.size());
    AssertSameShip(universe.drones[0].ship, again.drones[0].ship);
    // It patrols on: within a few seconds it has moved along its route. The furthest it gets is measured, not where it is
    // at the end: on a short patrol it can be back where it started.
    float furthestTiles = 0.0f;
    for (int tick = 0; tick < 3 * 60; ++tick)
    {
      restored.Tick();
      const Neuron::WorldVector positionWorld = restored.Capture().drones[0].ship.flight.positionWorld;
      furthestTiles = std::max(furthestTiles, Neuron::Length(positionWorld - universe.drones[0].ship.flight.positionWorld));
    }
    Assert::IsTrue(furthestTiles > 1.0f);

    // A drone kept while destroyed comes back on its countdown; a record with no drone to take it is dropped.
    Game::UniverseRecord wrecked = universe;
    wrecked.drones[0].ship.destroyed = true;
    wrecked.drones[0].ship.respawnTicks = 5;
    wrecked.drones.push_back(universe.drones[0]);
    Game::FlightServer waiting(1);
    waiting.AddDrone(FAR_PATROL);
    waiting.Restore(wrecked);
    Assert::AreEqual(std::size_t{0}, waiting.ShipCount());
    TickTimes(waiting, 4);
    Assert::AreEqual(std::size_t{0}, waiting.ShipCount());
    waiting.Tick();
    Assert::AreEqual(std::size_t{1}, waiting.ShipCount());
    Assert::AreEqual(std::size_t{1}, waiting.Capture().drones.size());
  }

  TEST_METHOD(ARestoredBeltGoesOnAsTheOriginalWouldOnTheSameTicks)
  {
    // One server runs past a refill and has a rock mined; it is saved through the universe file and restored into another.
    Game::FlightServer original(1);
    TickTimes(original, Game::BELT_REFILL_TICKS + 100);
    Assert::IsTrue(original.Belt().Mine(original.Belt().Rocks()[3].id, Game::ROCK_ORE_LARGE / 2) > 0);
    original.Tick();
    Game::UniverseRecord universe;
    std::string reason;
    Assert::IsTrue(Game::DecodeUniverse(Game::EncodeUniverse(original.Capture()), universe, reason));
    const Game::BeltState captured = original.Belt().Capture();

    Game::FlightServer restored(1);
    restored.Restore(universe);
    Assert::AreEqual(original.CurrentTick(), restored.CurrentTick());
    const Game::BeltState taken = restored.Belt().Capture();
    Assert::AreEqual(captured.nextRefillTick, taken.nextRefillTick);
    Assert::AreEqual(captured.randomState, taken.randomState);

    // Tick by tick, through two more refills and rocks drifting out at the far end, the two belts are the same rocks in the
    // same places.
    bool refilled = false;
    bool drifted = false;
    for (int tick = 0; tick < 2 * Game::BELT_REFILL_TICKS + 100; ++tick)
    {
      original.Tick();
      restored.Tick();
      Assert::AreEqual(original.CurrentTick(), restored.CurrentTick());
      const std::vector<Game::Rock>& expected = original.Belt().Rocks();
      const std::vector<Game::Rock>& actual = restored.Belt().Rocks();
      Assert::AreEqual(expected.size(), actual.size());
      for (std::size_t index = 0; index < expected.size(); ++index)
      {
        AssertSameRock(expected[index], actual[index]);
        const Neuron::WorldVector expectedWorld = Game::RockPositionWorld(expected[index], original.CurrentTick());
        const Neuron::WorldVector actualWorld = Game::RockPositionWorld(actual[index], restored.CurrentTick());
        Assert::AreEqual(std::bit_cast<std::uint32_t>(expectedWorld.x), std::bit_cast<std::uint32_t>(actualWorld.x));
        Assert::AreEqual(std::bit_cast<std::uint32_t>(expectedWorld.y), std::bit_cast<std::uint32_t>(actualWorld.y));
      }
      Assert::AreEqual(original.Belt().Capture().nextRefillTick, restored.Belt().Capture().nextRefillTick);
      refilled = refilled || std::ranges::any_of(actual, [&](const Game::Rock& _rock) { return _rock.id >= captured.nextRockId; });
      drifted = drifted || std::ranges::any_of(captured.rocks, [&](const Game::Rock& _kept)
                                               { return std::ranges::find(actual, _kept.id, &Game::Rock::id) == actual.end(); });
    }
    Assert::IsTrue(refilled);
    Assert::IsTrue(drifted);
  }

  TEST_METHOD(AfterARestoreAConnectedPlayerIsSentTheWholeBeltAgain)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    TestPilot pilot(server);
    server.Tick();
    Assert::AreEqual(static_cast<std::size_t>(Game::BELT_START_ROCKS), pilot.Latest().rocksEntered.size());
    server.Tick();
    Assert::IsTrue(pilot.Latest().rocksEntered.empty());

    server.Restore(UniverseWithAWornBelt());
    server.Tick();
    const Game::SectorSnapshot afterRestore = pilot.Latest();
    AssertTheWholeBelt(server.Belt(), afterRestore.rocksEntered);
    Assert::IsTrue(afterRestore.rocksChanged.empty() && afterRestore.rocksGone.empty());
    server.Tick();
    const Game::SectorSnapshot next = pilot.Latest();
    Assert::IsTrue(next.rocksEntered.empty() && next.rocksChanged.empty() && next.rocksGone.empty());
  }

  TEST_METHOD(EachFrameOfTheShotsHistoryIsWhatThatTicksSnapshotCarried)
  {
    // A player turning and speeding up, a drone attacking them and their Miners: every ship of every frame, against the
    // snapshot of the same tick, to the bit, while the frame is kept.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot pilot(server);
    server.AddDrone(NEAR_PATROL);
    pilot.Send(FULL_AHEAD);
    for (int count = 0; count < 3; ++count)
    {
      pilot.Send(TURN_RIGHT);
    }
    std::vector<Game::SectorSnapshot> snapshots;
    for (int count = 0; count < 60; ++count)
    {
      server.Tick();
      snapshots.push_back(pilot.Latest());
      AssertFrameIsTheSnapshot(server, snapshots.back());
      if (snapshots.size() > static_cast<std::size_t>(Game::REWIND_MAX_TICKS))
      {
        AssertFrameIsTheSnapshot(server, snapshots[snapshots.size() - 1 - static_cast<std::size_t>(Game::REWIND_MAX_TICKS)]);
      }
    }
    // The drone has flown and the player has turned, so the frames differ.
    Assert::IsTrue(snapshots.back().ownShip.facing != snapshots.front().ownShip.facing);
  }

  TEST_METHOD(APlayersShotStrikesTheHullWhereTheirClientDrewIt)
  {
    // From a view six ticks old: the back of the hull of the frame six before the one the ships stand at, not the present one.
    const ChaseOutcome rewound = FireAfterAShipFlyingAway([](std::uint32_t _tick) { return _tick - 6; });
    Assert::AreEqual(6, rewound.rewindTicks);
    Assert::IsTrue(rewound.ended.reason == Game::ShotEndReason::Hull || rewound.ended.reason == Game::ShotEndReason::Shield);
    const Game::HullPose seen = rewound.targetAt.at(rewound.ended.tick - 1 - 6);
    const Game::HullPose now = rewound.targetAt.at(rewound.ended.tick - 1);
    Assert::IsTrue(now.positionWorld.y - seen.positionWorld.y > 0.2f); // it has flown on since
    const Neuron::WorldVector contactWorld = ContactOf(rewound.ended, Game::SHIP_START_FACING);
    Assert::IsTrue(OnEnteredFace(contactWorld, Game::SHIP_START_FACING, seen, Game::FRIGATE_HULL_BOX));
    Assert::AreEqual(seen.positionWorld.y - Game::FRIGATE_HULL_BOX.backTiles, contactWorld.y, 1.0e-4f);

    // A view tick of 0, a client with no snapshot yet: where the ships stand, as before rewinding, on the box's back face.
    const ChaseOutcome present = FireAfterAShipFlyingAway([](std::uint32_t) { return 0u; });
    Assert::AreEqual(0, present.rewindTicks);
    Assert::IsTrue(OnEnteredFace(ContactOf(present.ended, Game::SHIP_START_FACING), Game::SHIP_START_FACING,
                                 present.targetAt.at(present.ended.tick - 1), Game::FRIGATE_HULL_BOX));

    // A view from long ago is held to the cap.
    const ChaseOutcome capped = FireAfterAShipFlyingAway([](std::uint32_t) { return 1u; });
    Assert::AreEqual(Game::REWIND_MAX_TICKS, capped.rewindTicks);
    Assert::IsTrue(OnEnteredFace(ContactOf(capped.ended, Game::SHIP_START_FACING), Game::SHIP_START_FACING,
                                 capped.targetAt.at(capped.ended.tick - 1 - static_cast<std::uint32_t>(Game::REWIND_MAX_TICKS)),
                                 Game::FRIGATE_HULL_BOX));
  }

  TEST_METHOD(ADronesShotIsNotRewound)
  {
    // The player flies at a drone that turns on them and fires: its shot strikes the player where they stand, not where they
    // stood some ticks before.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot pilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    Game::ShipCommand ahead = FULL_AHEAD;
    ahead.viewTick = 1; // the player's own view says nothing of the drone's shots
    pilot.Send(ahead);
    std::map<std::uint32_t, Game::HullPose> playerAt;
    std::map<std::uint32_t, Neuron::Direction> headings; // of the drone's shots, by shot id
    for (int count = 0; count < 5 * 60; ++count)
    {
      server.Tick();
      for (const Game::SectorSnapshot& snapshot : pilot.Drain())
      {
        playerAt[snapshot.tick] = {snapshot.ownShip.positionWorld, snapshot.ownShip.facing};
        for (const Game::ShotFired& fired : snapshot.shotsFired)
        {
          if (fired.shooterId == droneId)
          {
            headings[fired.shotId] = fired.heading;
          }
        }
        for (const Game::ShotEnded& ended : snapshot.shotsEnded)
        {
          if (ended.targetId != snapshot.ownShipId || !headings.contains(ended.shotId))
          {
            continue;
          }
          const Neuron::Direction heading = headings.at(ended.shotId);
          const Game::HullPose now = playerAt.at(ended.tick - 1);
          const Game::HullPose earlier = playerAt.at(ended.tick - 1 - 6);
          Assert::IsTrue(Neuron::Length(now.positionWorld - earlier.positionWorld) > 0.05f); // the player is moving
          Assert::IsTrue(OnEnteredFace(ContactOf(ended, heading), heading, now, Game::FRIGATE_HULL_BOX));
          Assert::IsFalse(OnEnteredFace(ContactOf(ended, heading), heading, earlier, Game::FRIGATE_HULL_BOX));
          return;
        }
      }
    }
    Assert::IsTrue(false); // the drone never struck the player
  }

  TEST_METHOD(AShipPlacedInTheSectorIsNeverMetWhereItWasBefore)
  {
    // A drone destroyed and back: a new ship where it arrived, at every frame a shot can be rewound to, though the history holds
    // frames from before it came.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot pilot(server);
    server.AddDrone(NEAR_PATROL);
    pilot.Send(FIRE);
    static_cast<void>(
      TickUntil(server, pilot, 10 * 60, [](const Game::SectorSnapshot& _snapshot) { return !_snapshot.destroyed.empty(); }));
    pilot.Send(HOLD);
    const std::vector<Game::SectorSnapshot> back = TickUntil(
      server, pilot, Game::DRONE_RESPAWN_TICKS + 1, [](const Game::SectorSnapshot& _snapshot) { return !_snapshot.arrived.empty(); });
    const Game::ShipArrived arrived = back.back().arrived[0];
    for (std::uint32_t ticksBefore = 1; ticksBefore <= static_cast<std::uint32_t>(Game::REWIND_MAX_TICKS) + 5; ++ticksBefore)
    {
      AssertHullAt(HullOf(server.DebugShotHulls(arrived.tick - ticksBefore), arrived.shipId), {NEAR_PATROL[0], Neuron::Direction::D1},
                   Game::ShipClass::Destroyer);
    }

    // A player who joins: where they arrived, before their first frame.
    TestPilot late(server, {Game::SHIP_START_WORLD.x + 3.0f, Game::SHIP_START_WORLD.y});
    server.Tick();
    const Game::EntityId lateId = late.Latest().ownShipId;
    AssertHullAt(HullOf(server.DebugShotHulls(server.CurrentTick() - 5), lateId),
                 {{Game::SHIP_START_WORLD.x + 3.0f, Game::SHIP_START_WORLD.y}, Game::SHIP_START_FACING}, Game::ShipClass::Frigate);

    // A restored universe: every ship where the universe has it, whatever frame is asked for, on either clock.
    Game::FlightServer running(1);
    running.AddDrone(FAR_PATROL);
    TickTimes(running, 100);
    const Game::UniverseRecord universe = running.Capture();
    Game::FlightServer restored(1);
    restored.AddDrone(FAR_PATROL);
    TickTimes(restored, 30);
    restored.Restore(universe);
    const Game::ShipFlightState& kept = universe.drones[0].ship.flight;
    for (const std::uint32_t tick : {0u, 29u, universe.tick - 1, universe.tick + 3})
    {
      const std::vector<Game::ShotHull> hulls = restored.DebugShotHulls(tick);
      Assert::AreEqual(std::size_t{1}, hulls.size());
      AssertHullAt(hulls[0], {kept.positionWorld, kept.facing}, Game::ShipClass::Destroyer);
    }
  }

  TEST_METHOD(AfterARestoreAConnectionIsSentNothingUntilItsHelloAndThenTheWholeBelt)
  {
    Game::FlightServer server(1); // a snapshot every tick, so each tick can be checked
    const std::unique_ptr<Neuron::LoopbackTransport> silent = ConnectSilently(server);
    server.Restore(UniverseWithAWornBelt());
    TickTimes(server, 3);
    std::vector<std::byte> message;
    Assert::IsFalse(silent->Receive(message));

    Assert::IsTrue(silent->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, NewTestPlayerId()})));
    server.Tick();
    Assert::IsTrue(silent->Receive(message));
    Game::SectorSnapshot first;
    Assert::IsTrue(Game::Decode(message, first));
    AssertTheWholeBelt(server.Belt(), first.rocksEntered);
    Assert::IsTrue(first.rocksChanged.empty() && first.rocksGone.empty());
  }

  TEST_METHOD(ATutorialPlayerFliesInAndStopsAndIsToldEachStep)
  {
    // Arriving 2.5 tiles off the Starbase's east face, inside its safe zone: setting a speed goes on from Contact and is already
    // near the Starbase, and stopping there is alongside.
    Game::FlightServer server(1);
    TestPilot pilot = TutorialPilot(server, {45.5f, 25.0f});
    const TestPilot veteran(server);
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(pilot.playerId) == Game::StoryStep::Contact);
    Assert::IsTrue(DrainStories(pilot) == std::vector{Game::StoryStep::Contact});
    Assert::IsTrue(DrainStories(veteran) == std::vector{Game::StoryStep::Done}); // a player without it is told Done, once

    pilot.Send(FULL_AHEAD);
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(pilot.playerId) == Game::StoryStep::StopAlongside);
    pilot.Send(ALL_STOP);
    TickTimes(server, 30);
    Assert::IsTrue(server.StoryStepOf(pilot.playerId) == Game::StoryStep::LeaveSafeZone);
    // Each step it moved on to, once, on the tick it changed; nothing while it held.
    Assert::IsTrue(DrainStories(pilot) == std::vector{Game::StoryStep::StopAlongside, Game::StoryStep::LeaveSafeZone});
    Assert::IsTrue(DrainStories(veteran).empty());
    Assert::IsTrue(server.StoryStepOf(veteran.playerId) == Game::StoryStep::Done);
    Assert::IsTrue(server.StoryStepOf(NewTestPlayerId()) == Game::StoryStep::Done); // never seen
  }

  TEST_METHOD(ANewcomerIsOutOfOtherPlayersReachUntilTheySkip)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot shooter(server);
    TestPilot newcomer = TutorialPilot(server, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y + 8.0f});
    server.Tick();
    const Game::EntityId newcomerId = newcomer.Latest().ownShipId;
    static_cast<void>(shooter.Drain());

    // The shot passes through the newcomer, as through a ship in a safe zone.
    const auto struckNewcomer = [newcomerId](const Game::SectorSnapshot& _snapshot)
    { return std::ranges::find(_snapshot.shotsEnded, newcomerId, &Game::ShotEnded::targetId) != _snapshot.shotsEnded.end(); };
    shooter.Send(FIRE);
    shooter.Send(HOLD);
    for (int tick = 0; tick < 60; ++tick)
    {
      server.Tick();
      Assert::IsFalse(std::ranges::any_of(shooter.Drain(), struckNewcomer));
    }

    // Skipping the tutorial ends it, and the protection with it, on the tick the answer is read.
    Assert::IsTrue(newcomer.transport->Send(Game::Encode(Game::StoryRequest{Game::StoryChoice::Skip})));
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(newcomer.playerId) == Game::StoryStep::Done);
    // Contact went with the first snapshot; the skip lights the Starbase (Design/Story.md §5).
    Assert::IsTrue(DrainStatuses(newcomer) == std::vector{Game::StoryStatus{Game::StoryStep::Done, true}});
    shooter.Send(FIRE);
    shooter.Send(HOLD);
    static_cast<void>(TickUntil(server, shooter, 60, struckNewcomer));

    // An answer on any other step is ignored, and is not malformed.
    Assert::IsTrue(newcomer.transport->Send(Game::Encode(Game::StoryRequest{Game::StoryChoice::GoOn})));
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(newcomer.playerId) == Game::StoryStep::Done);
    Assert::IsTrue(newcomer.transport->IsOpen());
  }

  TEST_METHOD(ANewCommanderFirstArrivesFacingTheDarkStarbaseAndComesBackAtTheStart)
  {
    Game::FlightServer server(1);
    TestPilot pilot(server, NewTestPlayerId(), Game::SHIP_START_WORLD, Game::PLAYER_FACTION, true, Game::STORY_ARRIVAL_WORLD);
    const TestPilot veteran(server);
    server.Tick();
    const Game::SectorSnapshot first = pilot.Latest();
    Assert::AreEqual(Game::STORY_ARRIVAL_WORLD.x, first.ownShip.positionWorld.x);
    Assert::AreEqual(Game::STORY_ARRIVAL_WORLD.y, first.ownShip.positionWorld.y);
    // The Starbase is due west: (37, 22) to (43, 28), whose middle is on the arrival's row.
    Assert::IsTrue(first.ownShip.facing == Game::FacingToward({-1.0f, 0.0f}, Game::SHIP_START_FACING));
    Assert::IsTrue(first.ownShip.facing != Game::SHIP_START_FACING);
    const auto arrived = std::ranges::find(first.arrived, first.ownShipId, &Game::ShipArrived::shipId);
    Assert::IsTrue(arrived != first.arrived.end());
    Assert::AreEqual(Game::STORY_ARRIVAL_WORLD.x, arrived->positionWorld.x);
    // Its arrival point stays the start: where it comes back after destruction, and where a record keeps it.
    Assert::AreEqual(Game::SHIP_START_WORLD.x, server.Capture().players[0].arrivalWorld.x);
    Assert::AreEqual(Game::SHIP_START_WORLD.y, server.Capture().players[0].arrivalWorld.y);
    // A player without the tutorial is not moved, and their Starbase is lit.
    Assert::IsTrue(DrainStatuses(veteran) == std::vector{Game::StoryStatus{Game::StoryStep::Done, true}});
  }

  TEST_METHOD(AMalformedStoryRequestClosesTheConnection)
  {
    Game::FlightServer server(1);
    TestPilot pilot = TutorialPilot(server);
    server.Tick();
    std::vector<std::byte> request = Game::Encode(Game::StoryRequest{Game::StoryChoice::Skip});
    request[1] = std::byte{2}; // no such choice
    Assert::IsTrue(pilot.transport->Send(request));
    TickTimes(server, 2);
    Assert::IsFalse(pilot.transport->IsOpen());
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
  }

  TEST_METHOD(EveryPlayerWhoStruckADroneLatelyDestroyedIt)
  {
    // Two newcomers, one behind the other, both firing at a drone: the shots of the one behind pass through the one in front, and
    // whoever strikes last, both destroyed it. A player without the tutorial notes nothing.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot front = TutorialPilot(server);
    TestPilot behind = TutorialPilot(server, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y - 2.0f});
    TestPilot veteran(server, {Game::SHIP_START_WORLD.x - 3.0f, Game::SHIP_START_WORLD.y});
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    front.Send(FIRE);
    behind.Send(FIRE);
    static_cast<void>(TickUntil(server, front, 10 * 60, DroneDestroyed(droneId)));
    const Game::UniverseRecord universe = server.Capture();
    Assert::IsTrue(RecordOf(universe, front.playerId).story.destroyedSentry);
    Assert::IsTrue(RecordOf(universe, behind.playerId).story.destroyedSentry);
    Assert::IsFalse(RecordOf(universe, veteran.playerId).story.destroyedSentry);
  }

  TEST_METHOD(AStrikeLongBeforeTheDroneIsDestroyedEarnsNoCredit)
  {
    // One shot, then nothing for longer than the credit lasts; another player's drone kill later is theirs alone.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    TestPilot early = TutorialPilot(server);
    const Game::EntityId droneId = server.AddDrone(NEAR_PATROL);
    early.Send(FIRE);
    early.Send(HOLD);
    TickTimes(server, Game::STORY_KILL_CREDIT_TICKS + 30);
    Assert::IsFalse(RecordOf(server.Capture(), early.playerId).story.destroyedSentry);
    // Behind the first on the drone's line, firing through them: both are newcomers.
    TestPilot finisher = TutorialPilot(server, {Game::SHIP_START_WORLD.x, Game::SHIP_START_WORLD.y - 2.0f});
    finisher.Send(FIRE);
    static_cast<void>(TickUntil(server, finisher, 10 * 60, DroneDestroyed(droneId)));
    const Game::UniverseRecord universe = server.Capture();
    Assert::IsTrue(RecordOf(universe, finisher.playerId).story.destroyedSentry);
    Assert::IsFalse(RecordOf(universe, early.playerId).story.destroyedSentry);
  }

  TEST_METHOD(AMineOrderIsNotedForTheStoryAndADockOrderIsNot)
  {
    Game::FlightServer server(1);
    TestPilot pilot = TutorialPilot(server);
    server.Tick();
    Assert::IsFalse(server.Belt().Rocks().empty());
    const Game::RockId rockId = server.Belt().Rocks().front().id;
    const std::vector<Game::EntityId> minerIds = server.MinerShips(pilot.playerId);
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerIds[1], Game::DockOrder{}));
    Assert::IsFalse(server.OrderMiner(pilot.playerId, minerIds[1], Game::MineOrder{0xFFFFFFFFu})); // no such rock
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerIds[0], Game::MineOrder{rockId}));
    const Game::StoryRecord story = RecordOf(server.Capture(), pilot.playerId).story;
    Assert::IsTrue(story.minerSent[0]);
    Assert::IsFalse(story.minerSent[1]);
  }

  TEST_METHOD(APlayerWhoComesBackTakesUpTheirStory)
  {
    Game::FlightServer server(1);
    std::optional<TestPilot> pilot;
    pilot.emplace(server, NewTestPlayerId(), Game::SHIP_START_WORLD, Game::PLAYER_FACTION, true);
    const Game::PlayerId playerId = pilot->playerId;
    Assert::IsTrue(pilot->transport->Send(Game::Encode(Game::StoryRequest{Game::StoryChoice::GoOn})));
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(playerId) == Game::StoryStep::FlyToStarbase);

    pilot.reset();
    TickTimes(server, 2);
    Assert::IsTrue(server.StoryStepOf(playerId) == Game::StoryStep::FlyToStarbase); // kept while away
    pilot.emplace(server, playerId); // without the tutorial asked for: they take up their own
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(playerId) == Game::StoryStep::FlyToStarbase);
    Assert::IsTrue(DrainStories(*pilot) == std::vector{Game::StoryStep::FlyToStarbase});

    // A player who never had it doesn't get it by coming back with the tutorial asked for.
    std::optional<TestPilot> veteran;
    veteran.emplace(server);
    const Game::PlayerId veteranId = veteran->playerId;
    server.Tick();
    veteran.reset();
    server.Tick();
    veteran.emplace(server, veteranId, Game::SHIP_START_WORLD, Game::PLAYER_FACTION, true);
    server.Tick();
    Assert::IsTrue(server.StoryStepOf(veteranId) == Game::StoryStep::Done);
  }
};

} // namespace GameLogicTests
