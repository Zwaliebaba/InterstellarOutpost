#include "pch.h"

#include "AsteroidBelt.h"
#include "BeltSimulation.h"
#include "CombatTuning.h"
#include "FlightProtocol.h"
#include "FlightServer.h"
#include "FlightTuning.h"
#include "LoopbackTransport.h"
#include "Mining.h"
#include "MiningTuning.h"
#include "OrderPilot.h"
#include "SafeZones.h"
#include "ShipFlight.h"
#include "StationField.h"
#include "UniverseRecord.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The player id _number: its first byte marks it as these tests', its last four bytes are the number.
[[nodiscard]] Game::PlayerId MiningPlayerId(std::uint32_t _number)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  bytes[0] = std::byte{0x4D};
  for (std::size_t index = 0; index < 4; ++index)
  {
    bytes[Game::PlayerId::SIZE_BYTES - 1 - index] = static_cast<std::byte>((_number >> (index * 8)) & 0xFFu);
  }
  return Game::PlayerId::FromBytes(bytes);
}

/// The client's end of one connection: it says Hello at once, and keeps the newest snapshot and every stockpile it is sent.
struct MiningPilot
{
  std::unique_ptr<Neuron::LoopbackTransport> transport;
  Game::PlayerId playerId;
  Game::SectorSnapshot latest;
  std::vector<std::uint32_t> stockpiles;  // every Stockpile message's ore, in order
  std::vector<Game::StoryStatus> stories; // and every StoryStatus
  std::vector<Game::SectorSnapshot> snapshots;

  MiningPilot(Game::FlightServer& _server, Game::PlayerId _playerId, Neuron::WorldVector _arrivalWorld = Game::SHIP_START_WORLD,
              Game::Faction _faction = Game::PLAYER_FACTION, bool _tutorial = false)
    : playerId(_playerId)
  {
    Neuron::LoopbackTransport::Pair pair = Neuron::LoopbackTransport::CreatePair();
    _server.Connect(std::move(pair.server), _arrivalWorld, _faction, _tutorial);
    transport = std::move(pair.client);
    Assert::IsTrue(transport->Send(Game::Encode(Game::Hello{Game::FLIGHT_PROTOCOL_VERSION, playerId})));
  }

  /// Reads everything that has arrived; a snapshot, a stockpile or the story, nothing else, and every one well formed.
  void Drain()
  {
    std::vector<std::byte> message;
    while (transport->Receive(message))
    {
      if (Game::KindOf(message) == Game::MessageKind::StoryStatus)
      {
        Game::StoryStatus story;
        Assert::IsTrue(Game::Decode(message, story));
        stories.push_back(story);
        continue;
      }
      if (Game::KindOf(message) == Game::MessageKind::Stockpile)
      {
        Game::Stockpile stockpile;
        Assert::IsTrue(Game::Decode(message, stockpile));
        stockpiles.push_back(stockpile.ore);
        continue;
      }
      Assert::IsTrue(Game::Decode(message, latest));
      snapshots.push_back(latest);
    }
  }
};

/// A rock of _oreLeft, its size following from it, whose center is at _world on _tick.
[[nodiscard]] Game::Rock RockAt(Game::RockId _id, int _oreLeft, std::uint32_t _tick, Neuron::WorldVector _world)
{
  return {_id, Game::RockSizeForOre(_oreLeft), _oreLeft, _tick, _world};
}

/// A belt holding exactly _rocks, which no rock enters again: the tests choose every rock there is.
[[nodiscard]] Game::BeltState BeltOf(std::vector<Game::Rock> _rocks)
{
  Game::BeltState state;
  for (const Game::Rock& rock : _rocks)
  {
    state.nextRockId = std::max(state.nextRockId, rock.id + 1);
  }
  state.rocks = std::move(_rocks);
  state.nextRefillTick = std::numeric_limits<std::uint32_t>::max();
  state.randomState = 1;
  return state;
}

/// A Large rock in the middle of the belt, straight up from the first berth: 28 tiles of haul.
constexpr Neuron::WorldVector ROCK_WORLD{46.0f, -3.0f};

/// The record the server keeps of _playerId's Miner _minerIndex, connected or not.
[[nodiscard]] Game::MinerRecord KeptMiner(const Game::FlightServer& _server, const Game::PlayerId& _playerId, std::size_t _minerIndex)
{
  const Game::UniverseRecord universe = _server.Capture();
  const auto player = std::ranges::find(universe.players, _playerId, &Game::PlayerRecord::id);
  Assert::IsTrue(player != universe.players.end());
  return player->miners[_minerIndex];
}

/// The ship with _id in _snapshot, if the player's sensors reach it.
[[nodiscard]] const Game::SensedShip* SensedShip(const Game::SectorSnapshot& _snapshot, Game::EntityId _id)
{
  const auto ship = std::ranges::find(_snapshot.ships, _id, &Game::SensedShip::id);
  return ship != _snapshot.ships.end() ? &*ship : nullptr;
}

/// Ticks, reading what _pilot is sent, until _done() or fails after _limitTicks.
template <typename Fn> void TickUntil(Game::FlightServer& _server, MiningPilot& _pilot, int _limitTicks, Fn _done)
{
  for (int tick = 0; tick < _limitTicks; ++tick)
  {
    _server.Tick();
    _pilot.Drain();
    if (_done())
    {
      return;
    }
  }
  Assert::IsTrue(false); // the condition never came true
}

void TickTimes(Game::FlightServer& _server, MiningPilot& _pilot, int _ticks)
{
  for (int tick = 0; tick < _ticks; ++tick)
  {
    _server.Tick();
    _pilot.Drain();
  }
}

/// Long enough for any one leg of a cycle: the haul is under 30 tiles at 4 tiles a second, a full hold 10 s of cutting.
constexpr int LEG_TICKS = 60 * Game::TICKS_PER_SECOND;

/// True when _phase is the phase of _playerId's Miner _minerIndex.
[[nodiscard]] bool InPhase(const Game::FlightServer& _server, const MiningPilot& _pilot, std::size_t _minerIndex, Game::MinerPhase _phase)
{
  return KeptMiner(_server, _pilot.playerId, _minerIndex).phase == _phase;
}

/// The sector with no safe zone: the Miners at the dock are in reach of whatever attacks them.
[[nodiscard]] Game::SafeZones NoSafeZones()
{
  return Game::SafeZones{};
}

/// A Frigate's record, whole, at _world.
[[nodiscard]] Game::ShipRecord WholeFrigateAt(Neuron::WorldVector _world)
{
  Game::ShipRecord ship;
  ship.flight.positionWorld = _world;
  ship.flight.facing = Game::SHIP_START_FACING;
  ship.hull = Game::FRIGATE_HULL;
  ship.shield = Game::FRIGATE_SHIELD;
  return ship;
}

/// A Miner's record, whole and still, at _world facing _facing.
[[nodiscard]] Game::ShipRecord WholeMinerAt(Neuron::WorldVector _world, Neuron::Direction _facing)
{
  Game::ShipRecord ship;
  ship.flight.positionWorld = _world;
  ship.flight.facing = _facing;
  ship.hull = Game::MINER_HULL;
  ship.shield = Game::MINER_SHIELD;
  return ship;
}

} // namespace

TEST_CLASS(MiningTests)
{
public:
  TEST_METHOD(EachPlayerHasTwoMinersDockedAtTheirBerths)
  {
    Game::FlightServer server(1);
    MiningPilot pilot(server, MiningPlayerId(1));
    server.Tick();
    pilot.Drain();
    Assert::AreEqual(std::size_t{1 + Game::MINERS_PER_PLAYER}, server.ShipCount());
    const std::vector<Game::EntityId> minerIds = server.MinerShips(pilot.playerId);
    Assert::AreEqual(std::size_t{Game::MINERS_PER_PLAYER}, minerIds.size());
    for (std::size_t index = 0; index < minerIds.size(); ++index)
    {
      const Game::SensedShip* miner = SensedShip(pilot.latest, minerIds[index]);
      Assert::IsNotNull(miner);
      Assert::IsTrue(miner->shipClass == Game::ShipClass::Miner);
      Assert::IsTrue(miner->ownedByYou);
      Assert::IsFalse(miner->mining);
      Assert::IsTrue(miner->minerPhase == Game::MinerPhase::Docked);
      Assert::AreEqual(0, static_cast<int>(miner->cargoOre));
      Assert::AreEqual(Game::MinerDockWorld(index).x, miner->positionWorld.x);
      Assert::AreEqual(Game::MinerDockWorld(index).y, miner->positionWorld.y);
      Assert::IsTrue(std::ranges::find(pilot.latest.arrived, minerIds[index], &Game::ShipArrived::shipId) != pilot.latest.arrived.end());
    }
    // The stockpile is sent once after the Hello, and not again while it stays where it is.
    TickTimes(server, pilot, 30);
    Assert::AreEqual(std::size_t{1}, pilot.stockpiles.size());
    Assert::AreEqual(0u, pilot.stockpiles.front());
    // Without an order they wait where they are.
    for (std::size_t index = 0; index < minerIds.size(); ++index)
    {
      const Game::MinerRecord kept = KeptMiner(server, pilot.playerId, index);
      Assert::IsTrue(kept.phase == Game::MinerPhase::Docked);
      Assert::AreEqual(Game::MinerDockWorld(index).x, kept.ship.flight.positionWorld.x);
      Assert::AreEqual(Game::MinerDockWorld(index).y, kept.ship.flight.positionWorld.y);
    }
  }

  TEST_METHOD(TheBerthsAreInTheSafeZoneApartAndHaveAClearHaulLineFromTheWholeBelt)
  {
    const Game::SafeZones zones = Game::MvpSafeZones();
    const float halfExtentTiles = Game::ShipHalfExtentTiles(Game::ShipClass::Miner);
    Assert::AreEqual(Game::ShipHalfExtentTiles(Game::ShipClass::Frigate), halfExtentTiles);
    for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
    {
      const Neuron::WorldVector berthWorld = Game::MinerDockWorld(index);
      Assert::IsTrue(zones.InSafeZone(berthWorld));
      // Clear of where the Frigate arrives and of the other berth, so the three are drawn apart.
      Assert::IsFalse(Neuron::Overlaps(Game::ShipBoundsWorld(berthWorld, halfExtentTiles), Game::ShipBoundsWorld(Game::SHIP_START_WORLD)));
      const Neuron::WorldVector otherWorld = Game::MinerDockWorld(index + 1);
      Assert::IsFalse(
        Neuron::Overlaps(Game::ShipBoundsWorld(berthWorld, halfExtentTiles), Game::ShipBoundsWorld(otherWorld, halfExtentTiles)));
      // A straight haul from anywhere in the belt passes no station within a tile of the Miner's square.
      const int alongSteps = static_cast<int>(Game::MVP_BELT.lengthTiles / 0.5f);
      const int acrossSteps = static_cast<int>(Game::MVP_BELT.widthTiles / 0.5f);
      for (int along = 0; along <= alongSteps; ++along)
      {
        for (int across = 0; across <= acrossSteps; ++across)
        {
          const float alongTiles = 0.5f * static_cast<float>(along);
          const float acrossTiles = 0.5f * static_cast<float>(across) - Game::MVP_BELT.widthTiles / 2.0f;
          const Neuron::WorldVector fromWorld = Game::BeltPointWorld(Game::MVP_BELT, alongTiles, acrossTiles);
          const Neuron::WorldVector legWorld = berthWorld - fromWorld;
          const int steps = static_cast<int>(Neuron::Length(legWorld) / 0.1f) + 1;
          for (int step = 0; step <= steps; ++step)
          {
            const Neuron::WorldVector pointWorld = fromWorld + legWorld * (static_cast<float>(step) / static_cast<float>(steps));
            for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
            {
              const Neuron::WorldRect station = Game::FootprintWorld(placement);
              const Neuron::WorldRect nearWorld{station.minX - 1.0f, station.minY - 1.0f, station.maxX + 1.0f, station.maxY + 1.0f};
              Assert::IsFalse(Neuron::Overlaps(Game::ShipBoundsWorld(pointWorld, halfExtentTiles), nearWorld));
            }
          }
        }
      }
    }
  }

  TEST_METHOD(AMinerCutsARockHaulsTheOreHomeUnloadsItAndGoesBack)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(2));
    server.Tick();
    pilot.Drain();
    const std::vector<Game::EntityId> minerIds = server.MinerShips(pilot.playerId);
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerIds[0], Game::MineOrder{1}));

    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Mining); });
    const Game::SensedShip* cutting = SensedShip(pilot.latest, minerIds[0]);
    Assert::IsNotNull(cutting);
    Assert::IsTrue(cutting->mining);
    Assert::IsTrue(cutting->minerPhase == Game::MinerPhase::Mining);
    const Game::Rock* rock = server.Belt().FindRock(1);
    const Neuron::WorldVector rockWorld = Game::RockPositionWorld(*rock, static_cast<double>(server.CurrentTick()));
    Assert::IsTrue(Neuron::Length(rockWorld - cutting->positionWorld) - Game::RockRadiusTiles(rock->size) <= Game::MINING_RANGE_TILES);
    // Facing the rock, to within a step: the rock drifts, and the Miner keeps turning to it while it cuts.
    Assert::IsTrue(Game::DegreesOffNose(cutting->facing, rockWorld - cutting->positionWorld) <= 1.5f * 360.0f / Neuron::DIRECTION_COUNT);

    // A full hold, cut at MINING_ORE_PER_SECOND, and only then home; nothing reaches the stockpile before it is unloaded.
    const std::uint32_t cutStartTick = server.CurrentTick();
    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Hauling); });
    Assert::AreEqual(Game::MINER_CAPACITY, KeptMiner(server, pilot.playerId, 0).cargoOre);
    Assert::AreEqual(Game::ROCK_ORE_LARGE - Game::MINER_CAPACITY, server.Belt().FindRock(1)->oreLeft);
    const std::uint32_t cutTicks = server.CurrentTick() - cutStartTick;
    Assert::IsTrue(cutTicks >= static_cast<std::uint32_t>(Game::MINER_CAPACITY * Game::MINING_CUT_TICKS - Game::MINING_CUT_TICKS));
    Assert::AreEqual(0u, server.StockpileOre(pilot.playerId));
    const Game::SensedShip* hauling = SensedShip(pilot.latest, minerIds[0]);
    Assert::IsFalse(hauling->mining);
    Assert::AreEqual(Game::MINER_CAPACITY, static_cast<int>(hauling->cargoOre));

    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Docked); });
    Assert::AreEqual(static_cast<std::uint32_t>(Game::MINER_CAPACITY), server.StockpileOre(pilot.playerId));
    const Game::MinerRecord unloaded = KeptMiner(server, pilot.playerId, 0);
    Assert::AreEqual(0, unloaded.cargoOre);
    Assert::IsTrue(Neuron::Length(unloaded.ship.flight.positionWorld - Game::MinerDockWorld(0)) <= Game::ARRIVE_TILES);
    // The stockpile message follows the snapshot of the tick it rose in: once after the Hello, once now.
    Assert::AreEqual(std::size_t{2}, pilot.stockpiles.size());
    Assert::AreEqual(static_cast<std::uint32_t>(Game::MINER_CAPACITY), pilot.stockpiles.back());

    // And back to the same rock, while the other Miner, with no order, never left its berth.
    TickUntil(server, pilot, 2, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::ToRock); });
    Assert::AreEqual(Game::RockId{1}, KeptMiner(server, pilot.playerId, 0).orderRockId);
    const Game::MinerRecord idle = KeptMiner(server, pilot.playerId, 1);
    Assert::IsTrue(idle.phase == Game::MinerPhase::Docked);
    Assert::AreEqual(Game::MinerDockWorld(1).x, idle.ship.flight.positionWorld.x);
    Assert::AreEqual(Game::MinerDockWorld(1).y, idle.ship.flight.positionWorld.y);
  }

  TEST_METHOD(TheFirstDeliveryIsNotedForTheStoryOfANewcomer)
  {
    // The delivery ends a newcomer's protection even ahead of Done (ADR-035), so the server has to note it, whatever the goal.
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(7), Game::SHIP_START_WORLD, Game::PLAYER_FACTION, true);
    server.Tick();
    pilot.Drain();
    Assert::IsTrue(server.OrderMiner(pilot.playerId, server.MinerShips(pilot.playerId)[0], Game::MineOrder{1}));
    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Hauling); });
    Assert::IsFalse(server.Capture().players[0].story.deliveredOre);
    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Docked); });
    const Game::StoryRecord story = server.Capture().players[0].story;
    Assert::IsTrue(story.deliveredOre);
    Assert::IsTrue(story.minerSent[0]);
    Assert::IsTrue(story.step == Game::StoryStep::Contact); // the goal is where it was: nothing else moved it on
    // The delivery lights the Starbase ahead of chapter 3, and the player is told on the tick it did (Design/Story.md §5).
    pilot.Drain();
    Assert::IsTrue(pilot.stories.front() == Game::StoryStatus{Game::StoryStep::Contact, false});
    Assert::IsTrue(pilot.stories.back() == Game::StoryStatus{Game::StoryStep::Contact, true});
    Assert::AreEqual(std::size_t{2}, pilot.stories.size());
  }

  TEST_METHOD(ARockGoneMidCutSendsTheMinerHomeWithWhatItCutAndThenToTheNextRock)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, 30, 0, ROCK_WORLD), RockAt(2, Game::ROCK_ORE_LARGE, 0, {52.0f, -3.0f})}));
    MiningPilot pilot(server, MiningPlayerId(3));
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));

    TickUntil(server, pilot, 2 * LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Hauling); });
    Assert::IsNull(server.Belt().FindRock(1));
    Assert::AreEqual(30, KeptMiner(server, pilot.playerId, 0).cargoOre);
    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Docked); });
    Assert::AreEqual(30u, server.StockpileOre(pilot.playerId));
    TickUntil(server, pilot, 2, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::ToRock); });
    Assert::AreEqual(Game::RockId{2}, KeptMiner(server, pilot.playerId, 0).orderRockId);
  }

  TEST_METHOD(ARockGoneBeforeTheMinerReachesItTurnsItToTheNearest)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD), RockAt(2, Game::ROCK_ORE_LARGE, 0, {52.0f, -3.0f})}));
    MiningPilot pilot(server, MiningPlayerId(4));
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));
    TickTimes(server, pilot, 60);
    Assert::IsTrue(InPhase(server, pilot, 0, Game::MinerPhase::ToRock));

    Assert::AreEqual(Game::ROCK_ORE_LARGE, server.Belt().Mine(1, Game::ROCK_ORE_LARGE)); // someone else's Miner, say
    TickTimes(server, pilot, 1);
    const Game::MinerRecord kept = KeptMiner(server, pilot.playerId, 0);
    Assert::IsTrue(kept.phase == Game::MinerPhase::ToRock);
    Assert::AreEqual(Game::RockId{2}, kept.orderRockId);
    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Mining); });
  }

  TEST_METHOD(WithTheBeltEmptyAMinerWaitsDockedUntilARockEnters)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, 10, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(5));
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));
    TickUntil(server, pilot, 2 * LEG_TICKS, [&] { return server.StockpileOre(pilot.playerId) == 10u; });
    Assert::IsTrue(server.Belt().Rocks().empty());

    TickTimes(server, pilot, 10 * Game::TICKS_PER_SECOND);
    Game::MinerRecord kept = KeptMiner(server, pilot.playerId, 0);
    Assert::IsTrue(kept.phase == Game::MinerPhase::Docked);
    Assert::AreEqual(0, kept.cargoOre);
    Assert::IsTrue(Neuron::Length(kept.ship.flight.positionWorld - Game::MinerDockWorld(0)) <= Game::ARRIVE_TILES);

    // A rock entering the empty belt is the nearest there is: it sets out for it.
    Game::BeltState refilled = server.Belt().Capture();
    refilled.rocks.push_back(RockAt(refilled.nextRockId, Game::ROCK_ORE_LARGE, server.CurrentTick(), ROCK_WORLD));
    const Game::RockId enteredId = refilled.nextRockId++;
    server.Belt().Restore(refilled);
    TickTimes(server, pilot, 2);
    kept = KeptMiner(server, pilot.playerId, 0);
    Assert::IsTrue(kept.phase == Game::MinerPhase::ToRock);
    Assert::AreEqual(enteredId, kept.orderRockId);
  }

  TEST_METHOD(ADockOrderBringsAMinerHomeToUnloadAndWait)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(6));
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));
    TickUntil(server, pilot, 2 * LEG_TICKS, [&] { return KeptMiner(server, pilot.playerId, 0).cargoOre >= 20; });

    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::DockOrder{}));
    TickTimes(server, pilot, 1);
    const Game::MinerRecord leaving = KeptMiner(server, pilot.playerId, 0);
    Assert::IsTrue(leaving.phase == Game::MinerPhase::Hauling);
    Assert::AreEqual(Game::RockId{0}, leaving.orderRockId);
    Assert::IsTrue(leaving.cargoOre < Game::MINER_CAPACITY);

    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Docked); });
    Assert::AreEqual(static_cast<std::uint32_t>(leaving.cargoOre), server.StockpileOre(pilot.playerId));
    TickTimes(server, pilot, 5 * Game::TICKS_PER_SECOND);
    const Game::MinerRecord waiting = KeptMiner(server, pilot.playerId, 0);
    Assert::IsTrue(waiting.phase == Game::MinerPhase::Docked);
    Assert::AreEqual(0, waiting.cargoOre);
    Assert::IsTrue(Neuron::Length(waiting.ship.flight.positionWorld - Game::MinerDockWorld(0)) <= Game::ARRIVE_TILES);
  }

  TEST_METHOD(AMinerHeldUpOnItsWayTurnsToTheNextNearestRock)
  {
    // Rock 1 is straight up from the first berth, with rock 2 across the line before it: the Miner flies into rock 2 and
    // stops there, short of rock 1's range, until STALL_TICKS have passed.
    const float berthXWorld = Game::MinerDockWorld(0).x;
    Game::FlightServer server(1);
    server.Belt().Restore(
      BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, {berthXWorld, -4.6f}), RockAt(2, Game::ROCK_ORE_LARGE, 0, {berthXWorld, -0.4f})}));
    MiningPilot pilot(server, MiningPlayerId(7));
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();
    Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));

    TickUntil(server, pilot, LEG_TICKS, [&] { return KeptMiner(server, pilot.playerId, 0).orderRockId != 1; });
    const Game::MinerRecord turned = KeptMiner(server, pilot.playerId, 0);
    Assert::AreEqual(Game::RockId{2}, turned.orderRockId);
    Assert::AreEqual(0, turned.cargoOre); // it never reached rock 1
    Assert::IsTrue(turned.ship.flight.positionWorld.y > 0.0f);
    TickUntil(server, pilot, LEG_TICKS, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::Mining); });
    Assert::AreEqual(Game::RockId{2}, KeptMiner(server, pilot.playerId, 0).orderRockId);
  }

  TEST_METHOD(BothMinersWorkOneRockAndBothUnloadAtTheirOwnBerths)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(8));
    server.Tick();
    pilot.Drain();
    for (const Game::EntityId minerId : server.MinerShips(pilot.playerId))
    {
      Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));
    }
    bool bothCut = false;
    TickUntil(server, pilot, 3 * LEG_TICKS,
              [&]
              {
                bothCut =
                  bothCut || (InPhase(server, pilot, 0, Game::MinerPhase::Mining) && InPhase(server, pilot, 1, Game::MinerPhase::Mining));
                return server.StockpileOre(pilot.playerId) == static_cast<std::uint32_t>(2 * Game::MINER_CAPACITY);
              });
    Assert::IsTrue(bothCut);
    Assert::AreEqual(Game::ROCK_ORE_LARGE - 2 * Game::MINER_CAPACITY, server.Belt().FindRock(1)->oreLeft);
    // Neither held the other up at the dock: each unloaded at its own berth.
    for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
    {
      TickUntil(server, pilot, LEG_TICKS, [&] { return true; });
      const Game::MinerRecord kept = KeptMiner(server, pilot.playerId, index);
      Assert::AreEqual(0, kept.cargoOre);
    }
    for (const Game::SectorSnapshot& snapshot : pilot.snapshots)
    {
      Assert::IsTrue(snapshot.collisions.empty());
    }
  }

  TEST_METHOD(TheMinersOfTwoPlayersShareTheBerthsWithoutJamming)
  {
    Game::FlightServer server(1);
    MiningPilot first(server, MiningPlayerId(9));
    MiningPilot second(server, MiningPlayerId(10), Game::SHIP_START_WORLD, Game::Faction{2});
    TickTimes(server, first, 2 * Game::TICKS_PER_SECOND);
    second.Drain();
    Assert::AreEqual(std::size_t{2} * (1 + Game::MINERS_PER_PLAYER), server.ShipCount());
    for (const MiningPilot* pilot : {&first, &second})
    {
      for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
      {
        const Game::MinerRecord kept = KeptMiner(server, pilot->playerId, index);
        Assert::AreEqual(Game::MinerDockWorld(index).x, kept.ship.flight.positionWorld.x);
        Assert::AreEqual(Game::MinerDockWorld(index).y, kept.ship.flight.positionWorld.y);
      }
      for (const Game::SectorSnapshot& snapshot : pilot->snapshots)
      {
        Assert::IsTrue(snapshot.collisions.empty());
      }
    }
  }

  TEST_METHOD(OwnersSeeTheirMinersHoldAndPhaseAndOthersOnlyThatTheyMine)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot owner(server, MiningPlayerId(11));
    MiningPilot rival(server, MiningPlayerId(12), {ROCK_WORLD.x, -10.0f}, Game::Faction{2}); // beyond the belt, in sensor reach
    server.Tick();
    owner.Drain();
    rival.Drain();
    const Game::EntityId minerId = server.MinerShips(owner.playerId).front();
    Assert::IsTrue(server.OrderMiner(owner.playerId, minerId, Game::MineOrder{1}));
    TickUntil(server, owner, LEG_TICKS, [&] { return KeptMiner(server, owner.playerId, 0).cargoOre >= 5; });
    rival.Drain();

    const int cargoOre = KeptMiner(server, owner.playerId, 0).cargoOre;
    const Game::SensedShip* ownView = SensedShip(owner.latest, minerId);
    Assert::IsNotNull(ownView);
    Assert::IsTrue(ownView->ownedByYou);
    Assert::IsTrue(ownView->mining);
    Assert::AreEqual(cargoOre, static_cast<int>(ownView->cargoOre));
    Assert::IsTrue(ownView->minerPhase == Game::MinerPhase::Mining);

    const Game::SensedShip* rivalView = SensedShip(rival.latest, minerId);
    Assert::IsNotNull(rivalView);
    Assert::IsFalse(rivalView->ownedByYou);
    Assert::IsTrue(rivalView->mining);
    Assert::AreEqual(0, static_cast<int>(rivalView->cargoOre));
    Assert::IsTrue(rivalView->minerPhase == Game::MinerPhase::Docked);
    // Nobody else's ship is theirs, and the rival is sent only their own stockpile.
    std::vector<Game::EntityId> rivalShips = server.MinerShips(rival.playerId);
    rivalShips.push_back(rival.latest.ownShipId);
    for (const Game::SensedShip& ship : rival.latest.ships)
    {
      Assert::AreEqual(std::ranges::find(rivalShips, ship.id) != rivalShips.end(), ship.ownedByYou);
    }
    Assert::AreEqual(std::size_t{1}, rival.stockpiles.size());
  }

  TEST_METHOD(AMinerTakesOnlyItsOwnersOrdersAndOnlyAMinersOrders)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot owner(server, MiningPlayerId(13));
    MiningPilot other(server, MiningPlayerId(14));
    server.Tick();
    owner.Drain();
    other.Drain();
    const Game::EntityId minerId = server.MinerShips(owner.playerId).front();
    Assert::IsFalse(server.OrderMiner(other.playerId, minerId, Game::MineOrder{1}));
    Assert::IsFalse(server.OrderMiner(MiningPlayerId(99), minerId, Game::MineOrder{1}));
    Assert::IsFalse(server.OrderMiner(owner.playerId, owner.latest.ownShipId, Game::MineOrder{1})); // their Frigate
    Assert::IsFalse(server.OrderMiner(owner.playerId, minerId, Game::MineOrder{2}));                // no such rock
    Assert::IsFalse(server.OrderMiner(owner.playerId, minerId, Game::MoveToOrder{ROCK_WORLD}));
    Assert::IsTrue(KeptMiner(server, owner.playerId, 0).orderRockId == 0);
    Assert::IsTrue(server.OrderMiner(owner.playerId, minerId, Game::MineOrder{1}));
    Assert::IsTrue(server.OrderMiner(owner.playerId, minerId, Game::DockOrder{}));
    Assert::IsTrue(server.MinerShips(MiningPlayerId(99)).empty());
  }

  TEST_METHOD(TheMinersAreSensorsForTheirSide)
  {
    // The player's Frigate is far from the dock; a drone near the dock is sensed by the Miners.
    constexpr std::array<Neuron::WorldVector, 2> NEAR_DOCK = {{{47.0f, 33.0f}, {47.0f, 34.0f}}};
    Game::FlightServer server(1);
    const Game::EntityId droneId = server.AddDrone(NEAR_DOCK);
    MiningPilot pilot(server, MiningPlayerId(15), {-40.0f, -40.0f});
    server.Tick();
    pilot.Drain();
    Assert::IsTrue(Neuron::Length(pilot.latest.ownShip.positionWorld - NEAR_DOCK[0]) > 2.0f * Game::SENSOR_RANGE_TILES);
    Assert::IsNotNull(SensedShip(pilot.latest, droneId));
  }

  TEST_METHOD(InTheSafeZoneAMinerTakesNoDamage)
  {
    // A rival Frigate inside the Starbase's zone, facing the first berth, fires and fires.
    Game::FlightServer server(1);
    MiningPilot owner(server, MiningPlayerId(16));
    MiningPilot rival(server, MiningPlayerId(17), {Game::MinerDockWorld(0).x, Game::MinerDockWorld(0).y - 6.0f}, Game::Faction{2});
    server.Tick();
    owner.Drain();
    rival.Drain();
    Assert::IsTrue(Game::MvpSafeZones().InSafeZone(rival.latest.ownShip.positionWorld));
    std::uint32_t sequence = 0;
    for (int tick = 0; tick < 5 * Game::TICKS_PER_SECOND; ++tick)
    {
      Assert::IsTrue(
        rival.transport->Send(Game::Encode(Game::ShipCommand{++sequence, Game::ThrottleInput::Hold, Game::TurnInput::None, true})));
      server.Tick();
      owner.Drain();
      rival.Drain();
    }
    bool fired = false;
    for (const Game::SectorSnapshot& snapshot : rival.snapshots)
    {
      fired = fired || !snapshot.shotsFired.empty();
    }
    Assert::IsTrue(fired);
    for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
    {
      const Game::MinerRecord kept = KeptMiner(server, owner.playerId, index);
      Assert::AreEqual(Game::MINER_HULL, kept.ship.hull);
      Assert::AreEqual(Game::MINER_SHIELD, kept.ship.shield);
    }
  }

  TEST_METHOD(OutsideTheSafeZoneADroneAttacksAMiner)
  {
    // No safe zone, and the player's Frigate far away: the nearest ship to the drone is the first Miner, at its berth
    // straight ahead of the drone's patrol.
    const Neuron::WorldVector berthWorld = Game::MinerDockWorld(0);
    const std::array<Neuron::WorldVector, 2> patrolWorld = {{{berthWorld.x, berthWorld.y + 8.0f}, {berthWorld.x, berthWorld.y + 9.0f}}};
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    const Game::EntityId droneId = server.AddDrone(patrolWorld);
    MiningPilot pilot(server, MiningPlayerId(18), {-40.0f, -40.0f});
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();
    TickUntil(
      server, pilot, 20 * Game::TICKS_PER_SECOND, [&]
      { return std::ranges::any_of(pilot.latest.shotsEnded, [&](const Game::ShotEnded& _ended) { return _ended.targetId == minerId; }); });
    const Game::MinerRecord struck = KeptMiner(server, pilot.playerId, 0);
    Assert::IsTrue(struck.ship.shield < Game::MINER_SHIELD);
    Assert::IsTrue(std::ranges::any_of(
      pilot.snapshots, [&](const Game::SectorSnapshot& _snapshot)
      { return std::ranges::any_of(_snapshot.shotsFired, [&](const Game::ShotFired& _shot) { return _shot.shooterId == droneId; }); }));
  }

  TEST_METHOD(ADestroyedMinerLosesItsCargoAndComesBackDockedWithItsOrder)
  {
    // A kept universe: the first Miner is cutting rock 1 with 10 ore aboard, a drone's patrol 8 tiles behind it, and the
    // player's Frigate far away.
    const Game::PlayerId playerId = MiningPlayerId(19);
    const Neuron::WorldVector minerWorld{ROCK_WORLD.x, ROCK_WORLD.y + Game::ROCK_RADIUS_LARGE_TILES + 1.0f};
    const std::array<Neuron::WorldVector, 2> patrolWorld = {{{minerWorld.x, minerWorld.y + 8.0f}, {minerWorld.x, minerWorld.y + 9.0f}}};
    Game::UniverseRecord universe;
    universe.tick = 100;
    Game::PlayerRecord& player = universe.players.emplace_back();
    player.id = playerId;
    player.arrivalWorld = {-40.0f, -40.0f};
    player.frigate = WholeFrigateAt(player.arrivalWorld);
    player.miners[0] = {WholeMinerAt(minerWorld, Neuron::Direction::D33), 10, Game::MinerPhase::Mining, 1};
    player.miners[1] = {WholeMinerAt(Game::MinerDockWorld(1), Game::SHIP_START_FACING), 0, Game::MinerPhase::Docked, 0};
    universe.belt = BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, universe.tick, ROCK_WORLD)});

    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    static_cast<void>(server.AddDrone(patrolWorld));
    server.Restore(universe);
    MiningPilot pilot(server, playerId);
    server.Tick();
    pilot.Drain();
    Assert::AreEqual(std::size_t{2}, server.MinerShips(playerId).size());

    TickUntil(server, pilot, 30 * Game::TICKS_PER_SECOND, [&] { return KeptMiner(server, playerId, 0).ship.destroyed; });
    const std::uint32_t lostTick = server.CurrentTick();
    const Game::MinerRecord lost = KeptMiner(server, playerId, 0);
    Assert::AreEqual(0, lost.cargoOre);
    Assert::AreEqual(Game::RockId{1}, lost.orderRockId);
    Assert::AreEqual(static_cast<std::uint32_t>(Game::MINER_RESPAWN_TICKS), lost.ship.respawnTicks);
    Assert::AreEqual(std::size_t{1}, server.MinerShips(playerId).size());
    Assert::AreEqual(0u, server.StockpileOre(playerId));

    TickUntil(server, pilot, Game::MINER_RESPAWN_TICKS + 1, [&] { return server.MinerShips(playerId).size() == 2; });
    Assert::AreEqual(lostTick + static_cast<std::uint32_t>(Game::MINER_RESPAWN_TICKS), server.CurrentTick());
    const Game::MinerRecord back = KeptMiner(server, playerId, 0);
    Assert::IsFalse(back.ship.destroyed);
    Assert::AreEqual(Game::MINER_HULL, back.ship.hull);
    Assert::AreEqual(Game::MINER_SHIELD, back.ship.shield);
    Assert::AreEqual(Game::RockId{1}, back.orderRockId);
    Assert::AreEqual(0, back.cargoOre);
    const auto arrived = std::ranges::find(pilot.latest.arrived, server.MinerShips(playerId).front(), &Game::ShipArrived::shipId);
    Assert::IsTrue(arrived != pilot.latest.arrived.end());
    Assert::AreEqual(Game::MinerDockWorld(0).x, arrived->positionWorld.x);
    Assert::AreEqual(Game::MinerDockWorld(0).y, arrived->positionWorld.y);
    // Its order stands: it sets out for the rock again.
    TickUntil(server, pilot, 2, [&] { return InPhase(server, pilot, 0, Game::MinerPhase::ToRock); });
  }

  TEST_METHOD(TheOwnerIsToldEachMinersShipAndHowLongADestroyedOneHasLeft)
  {
    // As above: no safe zone, the player's Frigate far away, and a drone whose patrol runs at the first Miner's berth.
    const Neuron::WorldVector berthWorld = Game::MinerDockWorld(0);
    const std::array<Neuron::WorldVector, 2> patrolWorld = {{{berthWorld.x, berthWorld.y + 8.0f}, {berthWorld.x, berthWorld.y + 9.0f}}};
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    static_cast<void>(server.AddDrone(patrolWorld));
    MiningPilot pilot(server, MiningPlayerId(23), {-40.0f, -40.0f});
    server.Tick();
    pilot.Drain();
    const std::vector<Game::EntityId> ships = server.MinerShips(pilot.playerId);
    Assert::AreEqual(static_cast<std::size_t>(Game::MINERS_PER_PLAYER), pilot.latest.minerSlots.size());
    for (std::size_t index = 0; index < ships.size(); ++index)
    {
      Assert::AreEqual(ships[index], pilot.latest.minerSlots[index].shipId);
      Assert::AreEqual(0, static_cast<int>(pilot.latest.minerSlots[index].respawnTicks));
    }

    TickUntil(server, pilot, 60 * Game::TICKS_PER_SECOND, [&] { return KeptMiner(server, pilot.playerId, 0).ship.destroyed; });
    const std::uint32_t lostTick = server.CurrentTick();
    TickUntil(server, pilot, Game::SNAPSHOT_INTERVAL_TICKS + 1, [&] { return pilot.latest.tick >= lostTick; });
    const Game::MinerSlot lost = pilot.latest.minerSlots[0];
    Assert::AreEqual(Game::EntityId{0}, lost.shipId);
    Assert::AreEqual(lostTick + static_cast<std::uint32_t>(Game::MINER_RESPAWN_TICKS) - pilot.latest.tick,
                     static_cast<std::uint32_t>(lost.respawnTicks));
    Assert::AreEqual(ships[1], pilot.latest.minerSlots[1].shipId);
    Assert::IsNull(SensedShip(pilot.latest, ships[0]));

    // Back at its berth as a new ship, in the same slot.
    TickUntil(server, pilot, Game::MINER_RESPAWN_TICKS + Game::SNAPSHOT_INTERVAL_TICKS,
              [&] { return pilot.latest.minerSlots[0].shipId != 0; });
    Assert::AreEqual(server.MinerShips(pilot.playerId).front(), pilot.latest.minerSlots[0].shipId);
    Assert::AreEqual(0, static_cast<int>(pilot.latest.minerSlots[0].respawnTicks));
    Assert::IsTrue(pilot.latest.minerSlots[0].shipId != ships[0]);
  }

  TEST_METHOD(APlayerWhoLeavesTakesTheirMinersAndFindsThemAsTheyWere)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    const Game::PlayerId playerId = MiningPlayerId(20);
    std::optional<MiningPilot> pilot;
    pilot.emplace(server, playerId);
    server.Tick();
    pilot->Drain();
    Assert::IsTrue(server.OrderMiner(playerId, server.MinerShips(playerId).front(), Game::MineOrder{1}));
    TickUntil(server, *pilot, LEG_TICKS, [&] { return KeptMiner(server, playerId, 0).cargoOre >= 10; });
    const Game::MinerRecord before = KeptMiner(server, playerId, 0);

    pilot.reset();
    server.Tick();
    Assert::AreEqual(std::size_t{0}, server.ShipCount());
    Assert::IsTrue(server.MinerShips(playerId).empty());
    for (int tick = 0; tick < 2 * Game::TICKS_PER_SECOND; ++tick)
    {
      server.Tick();
    }
    const Game::MinerRecord away = KeptMiner(server, playerId, 0);
    Assert::IsTrue(away.phase == before.phase);
    Assert::AreEqual(before.cargoOre, away.cargoOre);
    Assert::AreEqual(before.ship.flight.positionWorld.x, away.ship.flight.positionWorld.x);
    Assert::AreEqual(before.ship.flight.positionWorld.y, away.ship.flight.positionWorld.y);

    pilot.emplace(server, playerId, Neuron::WorldVector{-40.0f, -40.0f}, Game::Faction{2}); // its own are kept, not these
    server.Tick();
    pilot->Drain();
    Assert::AreEqual(std::size_t{2}, server.MinerShips(playerId).size());
    const Game::SensedShip* back = SensedShip(pilot->latest, server.MinerShips(playerId).front());
    Assert::IsNotNull(back);
    Assert::IsTrue(back->faction == Game::PLAYER_FACTION);
    Assert::AreEqual(before.cargoOre, static_cast<int>(back->cargoOre));
    TickUntil(server, *pilot, 2 * LEG_TICKS,
              [&] { return server.StockpileOre(playerId) == static_cast<std::uint32_t>(Game::MINER_CAPACITY); });
  }

  TEST_METHOD(ARestoredServerCarriesOnWithAMinersCycle)
  {
    const Game::PlayerId playerId = MiningPlayerId(21);
    Game::UniverseRecord universe;
    {
      Game::FlightServer server(1);
      server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
      MiningPilot pilot(server, playerId);
      server.Tick();
      pilot.Drain();
      Assert::IsTrue(server.OrderMiner(playerId, server.MinerShips(playerId).front(), Game::MineOrder{1}));
      TickUntil(server, pilot, 3 * LEG_TICKS,
                [&]
                {
                  return server.StockpileOre(playerId) == static_cast<std::uint32_t>(Game::MINER_CAPACITY) &&
                         KeptMiner(server, playerId, 0).cargoOre >= 10;
                });
      universe = server.Capture();
    }
    const auto keptPlayer = std::ranges::find(universe.players, playerId, &Game::PlayerRecord::id);
    Assert::IsTrue(keptPlayer != universe.players.end());
    Assert::AreEqual(static_cast<std::uint32_t>(Game::MINER_CAPACITY), keptPlayer->stockpileOre);
    const Game::MinerRecord kept = keptPlayer->miners[0];

    Game::FlightServer restored(1);
    restored.Restore(universe);
    Assert::AreEqual(static_cast<std::uint32_t>(Game::MINER_CAPACITY), restored.StockpileOre(playerId)); // before the Hello
    MiningPilot pilot(restored, playerId);
    restored.Tick();
    pilot.Drain();
    const Game::MinerRecord back = KeptMiner(restored, playerId, 0);
    Assert::IsTrue(back.phase == kept.phase);
    Assert::AreEqual(kept.cargoOre, back.cargoOre);
    Assert::AreEqual(kept.orderRockId, back.orderRockId);
    Assert::AreEqual(std::size_t{1}, pilot.stockpiles.size());
    Assert::AreEqual(static_cast<std::uint32_t>(Game::MINER_CAPACITY), pilot.stockpiles.front());
    TickUntil(restored, pilot, 2 * LEG_TICKS,
              [&] { return restored.StockpileOre(playerId) == static_cast<std::uint32_t>(2 * Game::MINER_CAPACITY); });
  }

  TEST_METHOD(AnOrderRequestTakesEffectOnTheNextTick)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(22));
    server.Tick();
    pilot.Drain();
    const Game::EntityId minerId = server.MinerShips(pilot.playerId).front();

    Assert::IsTrue(pilot.transport->Send(Game::Encode(Game::OrderRequest{minerId, {Game::OrderKind::Mine, 1u}})));
    Assert::AreEqual(0u, KeptMiner(server, pilot.playerId, 0).orderRockId); // nothing until the server reads it
    server.Tick();
    pilot.Drain();
    Assert::AreEqual(1u, KeptMiner(server, pilot.playerId, 0).orderRockId);
    Assert::IsTrue(InPhase(server, pilot, 0, Game::MinerPhase::ToRock));    // and it set out in that same tick
    Assert::AreEqual(0u, KeptMiner(server, pilot.playerId, 1).orderRockId); // the other Miner was not ordered

    Assert::IsTrue(pilot.transport->Send(Game::Encode(Game::OrderRequest{minerId, {Game::OrderKind::Dock, 0u}})));
    server.Tick();
    pilot.Drain();
    Assert::AreEqual(0u, KeptMiner(server, pilot.playerId, 0).orderRockId);
    Assert::AreEqual(std::uint64_t{0}, server.DroppedOrders());
    Assert::IsTrue(pilot.transport->IsOpen());
  }

  TEST_METHOD(AnOrderRequestThePlayerMayNotGiveIsDroppedAndCounted)
  {
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot owner(server, MiningPlayerId(23));
    MiningPilot other(server, MiningPlayerId(24));
    server.Tick();
    owner.Drain();
    other.Drain();
    const Game::EntityId minerId = server.MinerShips(owner.playerId).front();
    const Game::OrderRequest mineRock{minerId, {Game::OrderKind::Mine, 1u}};

    // Each of these is well formed and not the sender's to give: each is dropped, counted, and changes nothing.
    const std::array<std::pair<MiningPilot*, Game::OrderRequest>, 5> refused = {{
      {&other, mineRock},                                              // another player's Miner
      {&owner, {owner.latest.ownShipId, {Game::OrderKind::Mine, 1u}}}, // their Frigate, which is not a Miner
      {&owner, {minerId + 1000u, {Game::OrderKind::Dock, 0u}}},        // a ship that is not in the sector
      {&owner, {minerId, {Game::OrderKind::Mine, 2u}}},                // a rock that is not in the belt
      {&owner, {0u, {Game::OrderKind::Mine, 1u}}},                     // no ship at all
    }};
    std::uint64_t dropped = 0;
    for (const auto& [sender, request] : refused)
    {
      Assert::IsTrue(sender->transport->Send(Game::Encode(request)));
      server.Tick();
      owner.Drain();
      other.Drain();
      Assert::AreEqual(++dropped, server.DroppedOrders());
      Assert::AreEqual(0u, KeptMiner(server, owner.playerId, 0).orderRockId);
      Assert::IsTrue(InPhase(server, owner, 0, Game::MinerPhase::Docked));
      Assert::IsTrue(sender->transport->IsOpen()); // dropped, not a reason to close the connection
    }

    // The owner's own order still goes through.
    Assert::IsTrue(owner.transport->Send(Game::Encode(mineRock)));
    server.Tick();
    Assert::AreEqual(1u, KeptMiner(server, owner.playerId, 0).orderRockId);
    Assert::AreEqual(dropped, server.DroppedOrders());
  }

  TEST_METHOD(AMalformedOrderRequestClosesTheConnection)
  {
    Game::FlightServer server(1);
    MiningPilot pilot(server, MiningPlayerId(25));
    server.Tick();
    pilot.Drain();
    std::vector<std::byte> malformed = Game::Encode(Game::OrderRequest{server.MinerShips(pilot.playerId).front(), {}});
    malformed[5] = std::byte{7}; // no such order kind
    Assert::IsTrue(pilot.transport->Send(malformed));
    server.Tick();
    Assert::IsFalse(pilot.transport->IsOpen());
    Assert::AreEqual(std::uint64_t{0}, server.DroppedOrders());
  }

  TEST_METHOD(AnotherPlayersDockedMinerIsNotSentAndAppearsOnceItUndocks)
  {
    // Two players in rival factions, both at the start: their Miners share the berths and each side senses the other's Frigate.
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot mine(server, MiningPlayerId(30));
    MiningPilot rival(server, MiningPlayerId(31), Game::SHIP_START_WORLD, Game::Faction{2});
    TickTimes(server, mine, 2);
    rival.Drain();
    const std::vector<Game::EntityId> rivalMiners = server.MinerShips(rival.playerId);
    const std::vector<Game::EntityId> myMiners = server.MinerShips(mine.playerId);
    Assert::AreEqual(std::size_t{Game::MINERS_PER_PLAYER}, rivalMiners.size());
    // Docked, the rival's Miners are not in my snapshot, though their Frigate is; mine are, and are mine.
    Assert::IsNotNull(SensedShip(mine.latest, rival.latest.ownShipId));
    for (const Game::EntityId minerId : rivalMiners)
    {
      Assert::IsNull(SensedShip(mine.latest, minerId));
    }
    for (const Game::EntityId minerId : myMiners)
    {
      const Game::SensedShip* own = SensedShip(mine.latest, minerId);
      Assert::IsNotNull(own);
      Assert::IsTrue(own->ownedByYou);
    }
    for (const Game::EntityId minerId : rivalMiners)
    {
      Assert::IsNotNull(SensedShip(rival.latest, minerId)); // the rival is sent their own
    }

    // The rival sends one out: it is in my snapshot once it is under way, and leaves it when it is docked again.
    const Game::EntityId sentOut = rivalMiners.front();
    Assert::IsTrue(server.OrderMiner(rival.playerId, sentOut, Game::MineOrder{1}));
    TickUntil(server, mine, LEG_TICKS, [&] { return SensedShip(mine.latest, sentOut) != nullptr; });
    Assert::IsFalse(InPhase(server, rival, 0, Game::MinerPhase::Docked));
    Assert::IsNull(SensedShip(mine.latest, rivalMiners.back())); // the other is still docked
    Assert::IsTrue(server.OrderMiner(rival.playerId, sentOut, Game::DockOrder{}));
    TickUntil(server, mine, LEG_TICKS, [&] { return InPhase(server, rival, 0, Game::MinerPhase::Docked); });
    TickTimes(server, mine, 1);
    Assert::IsNull(SensedShip(mine.latest, sentOut));
  }

  TEST_METHOD(ADockedMinerStillSensesForItsSideAndIsSentToItsOwnersSide)
  {
    // The Frigate is far from the dock; a drone near it is sensed through the docked Miners, which stay observers, and a
    // player of the same side sees none of them: only their owner is sent a docked Miner.
    constexpr std::array<Neuron::WorldVector, 2> NEAR_DOCK = {{{47.0f, 33.0f}, {47.0f, 34.0f}}};
    Game::FlightServer server(1);
    const Game::EntityId droneId = server.AddDrone(NEAR_DOCK);
    MiningPilot owner(server, MiningPlayerId(32), {-40.0f, -40.0f});
    MiningPilot ally(server, MiningPlayerId(33), {-40.0f, -43.0f});
    server.Tick();
    owner.Drain();
    ally.Drain();
    Assert::IsNotNull(SensedShip(owner.latest, droneId));
    Assert::IsNotNull(SensedShip(ally.latest, droneId)); // the allies' Miners at the dock are observers for both
    for (const Game::EntityId minerId : server.MinerShips(owner.playerId))
    {
      Assert::IsNotNull(SensedShip(owner.latest, minerId));
      Assert::IsNull(SensedShip(ally.latest, minerId));
    }
  }

  TEST_METHOD(TwoPlayersMinersPassThroughEachOtherAndTakeNoDamage)
  {
    // No safe zone, so nothing but the Miners' own rule keeps them from ramming: they are on top of each other at the berths
    // and then converge on one rock.
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot first(server, MiningPlayerId(34), {-40.0f, -40.0f});
    MiningPilot second(server, MiningPlayerId(35), {-40.0f, -43.0f}, Game::Faction{2});
    TickTimes(server, first, 2);
    second.Drain();
    for (const MiningPilot* pilot : {&first, &second})
    {
      for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
      {
        // Not pushed apart where they entered.
        const Game::MinerRecord kept = KeptMiner(server, pilot->playerId, index);
        Assert::AreEqual(Game::MinerDockWorld(index).x, kept.ship.flight.positionWorld.x);
        Assert::AreEqual(Game::MinerDockWorld(index).y, kept.ship.flight.positionWorld.y);
      }
    }
    for (const MiningPilot* pilot : {&first, &second})
    {
      for (const Game::EntityId minerId : server.MinerShips(pilot->playerId))
      {
        Assert::IsTrue(server.OrderMiner(pilot->playerId, minerId, Game::MineOrder{1}));
      }
    }
    for (int tick = 0; tick < 40 * Game::TICKS_PER_SECOND; ++tick)
    {
      server.Tick();
      first.Drain();
      second.Drain();
    }
    for (MiningPilot* pilot : {&first, &second})
    {
      for (const Game::SectorSnapshot& snapshot : pilot->snapshots)
      {
        Assert::IsTrue(snapshot.collisions.empty());
        Assert::IsTrue(snapshot.destroyed.empty());
      }
      for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
      {
        const Game::MinerRecord kept = KeptMiner(server, pilot->playerId, index);
        Assert::AreEqual(Game::MINER_HULL, kept.ship.hull);
        Assert::AreEqual(Game::MINER_SHIELD, kept.ship.shield);
      }
    }
  }

  TEST_METHOD(AFrigateStillRamsAndDamagesAnotherPlayersMiner)
  {
    // The rival's Frigate arrives south of the first berth, facing north, and flies into the Miner docked there.
    const Neuron::WorldVector berthWorld = Game::MinerDockWorld(0);
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    MiningPilot owner(server, MiningPlayerId(36), {-40.0f, -40.0f});
    MiningPilot rammer(server, MiningPlayerId(37), {berthWorld.x, berthWorld.y - 8.0f}, Game::Faction{2});
    server.Tick();
    owner.Drain();
    rammer.Drain();
    Assert::IsTrue(rammer.transport->Send(Game::Encode(Game::ShipCommand{1, Game::ThrottleInput::Raise, Game::TurnInput::None, false})));
    const std::vector<Game::EntityId> miners = server.MinerShips(owner.playerId);
    TickUntil(server, rammer, 20 * Game::TICKS_PER_SECOND,
              [&]
              {
                return std::ranges::any_of(rammer.latest.collisions,
                                           [&](const Game::ShipsCollided& _collision)
                                           {
                                             return std::ranges::find(miners, _collision.secondId) != miners.end() ||
                                                    std::ranges::find(miners, _collision.firstId) != miners.end();
                                           });
              });
    const Game::MinerRecord struck = KeptMiner(server, owner.playerId, 0);
    Assert::IsTrue(struck.ship.shield < Game::MINER_SHIELD);
  }

  TEST_METHOD(APlayersOwnMinersPassThroughEachOther)
  {
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot pilot(server, MiningPlayerId(38), {-40.0f, -40.0f});
    server.Tick();
    pilot.Drain();
    for (const Game::EntityId minerId : server.MinerShips(pilot.playerId))
    {
      Assert::IsTrue(server.OrderMiner(pilot.playerId, minerId, Game::MineOrder{1}));
    }
    TickTimes(server, pilot, 40 * Game::TICKS_PER_SECOND);
    for (const Game::SectorSnapshot& snapshot : pilot.snapshots)
    {
      Assert::IsTrue(snapshot.collisions.empty());
    }
    for (std::size_t index = 0; index < static_cast<std::size_t>(Game::MINERS_PER_PLAYER); ++index)
    {
      Assert::AreEqual(Game::MINER_SHIELD, KeptMiner(server, pilot.playerId, index).ship.shield);
    }
  }

  TEST_METHOD(AFrigateMadeBeforeTheMinerItRamsStillRamsIt)
  {
    // AFrigateStillRamsAndDamagesAnotherPlayersMiner with the rammer made first: the pair is found from the Frigate's side,
    // among every ship, where that test finds it from the Miner's, among the ships that are not Miners.
    const Neuron::WorldVector berthWorld = Game::MinerDockWorld(0);
    Game::FlightServer server(1, Game::ZoneKind::PvP, NoSafeZones());
    MiningPilot rammer(server, MiningPlayerId(39), {berthWorld.x, berthWorld.y - 8.0f}, Game::Faction{2});
    MiningPilot owner(server, MiningPlayerId(40), {-40.0f, -40.0f});
    server.Tick();
    owner.Drain();
    rammer.Drain();
    Assert::IsTrue(rammer.latest.ownShipId < owner.latest.ownShipId);
    Assert::IsTrue(rammer.transport->Send(Game::Encode(Game::ShipCommand{1, Game::ThrottleInput::Raise, Game::TurnInput::None, false})));
    const std::vector<Game::EntityId> miners = server.MinerShips(owner.playerId);
    TickUntil(server, rammer, 20 * Game::TICKS_PER_SECOND,
              [&]
              {
                return std::ranges::any_of(rammer.latest.collisions,
                                           [&](const Game::ShipsCollided& _collision) {
                                             return _collision.firstId == rammer.latest.ownShipId &&
                                                    std::ranges::find(miners, _collision.secondId) != miners.end();
                                           });
              });
    Assert::IsTrue(KeptMiner(server, owner.playerId, 0).ship.shield < Game::MINER_SHIELD);
  }

  TEST_METHOD(ASnapshotListsItsShipsInIdOrderWithTheOwnDockedMinersAmongThem)
  {
    // One side, so every ship is in range of its sensors. My first Miner is under way and my second is docked; the other
    // player's are both docked. My snapshot holds my Frigate, both my Miners and the other Frigate, in id order, so my docked
    // Miner is between ships everyone is sent; the other player's holds every ship but the docked Miners that are not theirs.
    Game::FlightServer server(1);
    server.Belt().Restore(BeltOf({RockAt(1, Game::ROCK_ORE_LARGE, 0, ROCK_WORLD)}));
    MiningPilot mine(server, MiningPlayerId(41), {-40.0f, -40.0f});
    MiningPilot other(server, MiningPlayerId(42), {-40.0f, -43.0f});
    server.Tick();
    mine.Drain();
    other.Drain();
    const std::vector<Game::EntityId> myMiners = server.MinerShips(mine.playerId);
    const std::vector<Game::EntityId> otherMiners = server.MinerShips(other.playerId);
    Assert::IsTrue(server.OrderMiner(mine.playerId, myMiners.front(), Game::MineOrder{1}));
    TickTimes(server, mine, 2);
    other.Drain();
    Assert::IsTrue(InPhase(server, mine, 0, Game::MinerPhase::ToRock));
    Assert::IsTrue(InPhase(server, mine, 1, Game::MinerPhase::Docked));

    const auto idsOf = [](const Game::SectorSnapshot& _snapshot)
    {
      std::vector<Game::EntityId> ids;
      ids.reserve(_snapshot.ships.size());
      for (const Game::SensedShip& ship : _snapshot.ships)
      {
        ids.push_back(ship.id);
      }
      return ids;
    };
    const Game::EntityId myFrigate = mine.latest.ownShipId;
    const Game::EntityId otherFrigate = other.latest.ownShipId;
    Assert::IsTrue(myFrigate < myMiners[0] && myMiners[0] < myMiners[1] && myMiners[1] < otherFrigate);
    Assert::IsTrue(idsOf(mine.latest) == std::vector<Game::EntityId>{myFrigate, myMiners[0], myMiners[1], otherFrigate});
    Assert::IsTrue(idsOf(other.latest) ==
                   std::vector<Game::EntityId>{myFrigate, myMiners[0], otherFrigate, otherMiners[0], otherMiners[1]});
  }
};

} // namespace GameLogicTests
