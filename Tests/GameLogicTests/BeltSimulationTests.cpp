#include "pch.h"

#include "AsteroidBelt.h"
#include "BeltSimulation.h"
#include "ByteReader.h"
#include "ByteWriter.h"
#include "CombatTuning.h"
#include "DroneRoutes.h"
#include "FlightTuning.h"
#include "MiningTuning.h"
#include "SafeZones.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

constexpr std::uint32_t CROSSING_TICKS = 240u * 60u; // the belt's 24 tiles at 0.1 a second

/// True when the two rocks are the same, to the bit.
[[nodiscard]] bool SameRock(const Game::Rock& _a, const Game::Rock& _b)
{
  return _a.id == _b.id && _a.size == _b.size && _a.oreLeft == _b.oreLeft && _a.entryTick == _b.entryTick &&
         std::bit_cast<std::uint32_t>(_a.entryWorld.x) == std::bit_cast<std::uint32_t>(_b.entryWorld.x) &&
         std::bit_cast<std::uint32_t>(_a.entryWorld.y) == std::bit_cast<std::uint32_t>(_b.entryWorld.y);
}

[[nodiscard]] bool SameRocks(const std::vector<Game::Rock>& _a, const std::vector<Game::Rock>& _b)
{
  return std::ranges::equal(_a, _b, SameRock);
}

/// A belt state of _count Large rocks, all entered at the upstream end on tick 0, a tile apart across, with nothing due.
[[nodiscard]] Game::BeltState CraftedState(int _count)
{
  Game::BeltState state;
  for (int index = 0; index < _count; ++index)
  {
    state.rocks.push_back({state.nextRockId++, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 0u,
                           Game::BeltPointWorld(Game::MVP_BELT, 0.0f, static_cast<float>(index % 5) - 2.0f)});
  }
  state.nextRefillTick = static_cast<std::uint32_t>(Game::BELT_REFILL_TICKS);
  state.randomState = 42u;
  return state;
}

/// How far _pointWorld is from the closed loop _routeWorld.
[[nodiscard]] float DistanceToRouteTiles(Neuron::WorldVector _pointWorld, std::span<const Neuron::WorldVector> _routeWorld)
{
  float nearestTiles = 1.0e9f;
  for (std::size_t index = 0; index < _routeWorld.size(); ++index)
  {
    const Neuron::WorldVector fromWorld = _routeWorld[index];
    const Neuron::WorldVector legWorld = _routeWorld[(index + 1) % _routeWorld.size()] - fromWorld;
    const Neuron::WorldVector offsetWorld = _pointWorld - fromWorld;
    const float legSquared = legWorld.x * legWorld.x + legWorld.y * legWorld.y;
    const float along = std::clamp((offsetWorld.x * legWorld.x + offsetWorld.y * legWorld.y) / legSquared, 0.0f, 1.0f);
    nearestTiles = std::min(nearestTiles, Neuron::Length(offsetWorld - legWorld * along));
  }
  return nearestTiles;
}

} // namespace

TEST_CLASS(BeltSimulationTests)
{
public:
  TEST_METHOD(AFreshBeltHoldsItsStartRocksSpreadAlongItsLength)
  {
    Game::BeltSimulation belt(7u, 100u);
    const std::vector<Game::Rock>& rocks = belt.Rocks();
    Assert::AreEqual(static_cast<std::size_t>(Game::BELT_START_ROCKS), rocks.size());
    const float stretchTiles = Game::BELT_LENGTH_TILES / static_cast<float>(Game::BELT_START_ROCKS);
    for (std::size_t index = 0; index < rocks.size(); ++index)
    {
      const Game::Rock& rock = rocks[index];
      Assert::AreEqual(100u, rock.entryTick);
      Assert::AreEqual(Game::RockFullOre(rock.size), rock.oreLeft);
      const float alongTiles = Game::AlongBeltTiles(Game::MVP_BELT, rock.entryWorld);
      Assert::IsTrue(alongTiles >= stretchTiles * static_cast<float>(index) - 1.0e-4f);
      Assert::IsTrue(alongTiles <= stretchTiles * static_cast<float>(index + 1) + 1.0e-4f);
      // The whole rock lies inside the band's width.
      Assert::IsTrue(std::abs(rock.entryWorld.y - Game::MVP_BELT.upstreamWorld.y) + Game::RockRadiusTiles(rock.size) <=
                     Game::BELT_WIDTH_TILES / 2.0f + 1.0e-4f);
    }
    // The start rocks count as entered, for whoever is told of the belt first.
    Assert::AreEqual(rocks.size(), belt.TakeEvents().entered.size());
    Assert::IsTrue(belt.TakeEvents().entered.empty());
  }

  TEST_METHOD(OneSeedGivesOneBelt)
  {
    Game::BeltSimulation first(123u);
    Game::BeltSimulation second(123u);
    Game::BeltSimulation other(124u);
    Assert::IsFalse(SameRocks(first.Rocks(), other.Rocks()));
    for (std::uint32_t tick = 1; tick <= 3u * CROSSING_TICKS; ++tick)
    {
      first.Step(tick);
      second.Step(tick);
      if (tick % 1000u == 0u)
      {
        Assert::IsTrue(SameRocks(first.Rocks(), second.Rocks()));
      }
    }
  }

  TEST_METHOD(ARockEntersEveryRefillAtTheUpstreamEnd)
  {
    Game::BeltSimulation belt(5u);
    static_cast<void>(belt.TakeEvents());
    std::vector<Game::Rock> entered;
    const std::uint32_t lastTick = 10u * static_cast<std::uint32_t>(Game::BELT_REFILL_TICKS);
    for (std::uint32_t tick = 1; tick <= lastTick; ++tick)
    {
      belt.Step(tick);
      for (const Game::RockEntered& record : belt.TakeEvents().entered)
      {
        Assert::AreEqual(tick, record.rock.entryTick); // on the tick it is due, and sent that tick
        entered.push_back(record.rock);
      }
    }
    // The belt is under its cap all the while: one rock each refill, at the upstream end, inside the width.
    Assert::AreEqual(std::size_t{10}, entered.size());
    for (std::size_t index = 0; index < entered.size(); ++index)
    {
      const Game::Rock& rock = entered[index];
      Assert::AreEqual(static_cast<std::uint32_t>(Game::BELT_REFILL_TICKS) * static_cast<std::uint32_t>(index + 1), rock.entryTick);
      Assert::AreEqual(0.0f, Game::AlongBeltTiles(Game::MVP_BELT, rock.entryWorld), 1.0e-4f);
      Assert::IsTrue(std::abs(rock.entryWorld.y - Game::MVP_BELT.upstreamWorld.y) + Game::RockRadiusTiles(rock.size) <=
                     Game::BELT_WIDTH_TILES / 2.0f + 1.0e-4f);
      Assert::AreEqual(Game::RockFullOre(rock.size), rock.oreLeft);
    }
  }

  TEST_METHOD(NoRockEntersABeltThatIsFull)
  {
    Game::BeltSimulation belt;
    belt.Restore(CraftedState(Game::BELT_MAX_ROCKS));
    for (std::uint32_t tick = 1; tick <= 3u * static_cast<std::uint32_t>(Game::BELT_REFILL_TICKS); ++tick)
    {
      belt.Step(tick);
    }
    Assert::AreEqual(static_cast<std::size_t>(Game::BELT_MAX_ROCKS), belt.Rocks().size());
    Assert::IsTrue(belt.TakeEvents().entered.empty());
    // One mined out, and the next refill fills its place.
    const Game::RockId first = belt.Rocks().front().id;
    Assert::AreEqual(Game::ROCK_ORE_LARGE, belt.Mine(first, Game::ROCK_ORE_LARGE));
    for (std::uint32_t tick = 3u * static_cast<std::uint32_t>(Game::BELT_REFILL_TICKS) + 1u;
         tick <= 4u * static_cast<std::uint32_t>(Game::BELT_REFILL_TICKS); ++tick)
    {
      belt.Step(tick);
    }
    Assert::AreEqual(static_cast<std::size_t>(Game::BELT_MAX_ROCKS), belt.Rocks().size());
    Assert::AreEqual(std::size_t{1}, belt.TakeEvents().entered.size());
  }

  TEST_METHOD(ARockIsGoneWhenItPassesTheDownstreamEnd)
  {
    Game::BeltSimulation belt(9u);
    std::vector<Game::RockId> startIds;
    for (const Game::Rock& rock : belt.Rocks())
    {
      startIds.push_back(rock.id);
    }
    static_cast<void>(belt.TakeEvents());
    std::vector<Game::RockId> goneIds;
    for (std::uint32_t tick = 1; tick <= CROSSING_TICKS + 10u; ++tick)
    {
      belt.Step(tick);
      for (const Game::RockGone& gone : belt.TakeEvents().gone)
      {
        goneIds.push_back(gone.id);
      }
      // Nothing in the belt has passed its end.
      for (const Game::Rock& rock : belt.Rocks())
      {
        Assert::IsTrue(Game::AlongBeltTiles(Game::MVP_BELT, Game::RockPositionWorld(rock, tick)) < Game::BELT_LENGTH_TILES);
      }
    }
    // Every start rock has drifted out by the time a rock takes to cross the whole belt, and each was reported once.
    for (const Game::RockId id : startIds)
    {
      Assert::AreEqual(std::ptrdiff_t{1}, std::ranges::count(goneIds, id));
      Assert::IsNull(belt.FindRock(id));
    }
    // Twelve refills in that time, the first of which is about to leave too: the belt settles near twelve rocks.
    Assert::IsTrue(belt.Rocks().size() >= 11u && belt.Rocks().size() <= 13u);
  }

  TEST_METHOD(MiningShrinksARockThroughTheSizesAndRemovesIt)
  {
    Game::BeltSimulation belt;
    belt.Restore(CraftedState(1));
    const Game::RockId id = belt.Rocks().front().id;

    Assert::AreEqual(100, belt.Mine(id, 100)); // 200 left: still Large
    Assert::IsTrue(belt.FindRock(id)->size == Game::RockSize::Large);
    Assert::IsTrue(belt.TakeEvents().changed.empty());

    Assert::AreEqual(1, belt.Mine(id, 1)); // 199: Medium
    Game::BeltEvents events = belt.TakeEvents();
    Assert::AreEqual(std::size_t{1}, events.changed.size());
    Assert::AreEqual(id, events.changed[0].id);
    Assert::IsTrue(events.changed[0].size == Game::RockSize::Medium);
    Assert::AreEqual(199, events.changed[0].oreLeft);

    Assert::AreEqual(100, belt.Mine(id, 100)); // 99: Small
    Assert::IsTrue(belt.FindRock(id)->size == Game::RockSize::Small);
    Assert::AreEqual(99, belt.Mine(id, 500)); // only what is left, and then it is gone
    events = belt.TakeEvents();
    Assert::AreEqual(std::size_t{1}, events.changed.size());
    Assert::AreEqual(std::size_t{1}, events.gone.size());
    Assert::AreEqual(id, events.gone[0].id);
    Assert::IsNull(belt.FindRock(id));
    Assert::IsTrue(belt.Rocks().empty());

    // Nothing to mine: a rock gone, a rock that never was, or nothing asked for.
    Assert::AreEqual(0, belt.Mine(id, 10));
    Assert::AreEqual(0, belt.Mine(999u, 10));
    belt.Restore(CraftedState(1));
    Assert::AreEqual(0, belt.Mine(belt.Rocks().front().id, 0));
    Assert::AreEqual(0, belt.Mine(belt.Rocks().front().id, -5));
    Assert::AreEqual(Game::ROCK_ORE_LARGE, belt.Rocks().front().oreLeft);
  }

  TEST_METHOD(RockIdsAreNeverReused)
  {
    Game::BeltSimulation belt(11u);
    Game::RockId lastId = 0;
    const auto check = [&lastId](const Game::BeltEvents& _events)
    {
      for (const Game::RockEntered& entered : _events.entered)
      {
        Assert::IsTrue(entered.rock.id > lastId);
        lastId = entered.rock.id;
      }
    };
    check(belt.TakeEvents());
    for (std::uint32_t tick = 1; tick <= 2u * CROSSING_TICKS; ++tick)
    {
      belt.Step(tick);
      if (tick % 600u == 0u && !belt.Rocks().empty())
      {
        static_cast<void>(belt.Mine(belt.Rocks().back().id, Game::ROCK_ORE_LARGE)); // mined out, so more room to refill
      }
      check(belt.TakeEvents());
    }
    Assert::IsTrue(lastId > static_cast<Game::RockId>(Game::BELT_START_ROCKS + 20));
  }

  TEST_METHOD(ARestoredBeltGoesOnAsTheOneCaptured)
  {
    Game::BeltSimulation original(77u);
    for (std::uint32_t tick = 1; tick <= 5000u; ++tick)
    {
      original.Step(tick);
    }
    static_cast<void>(original.Mine(original.Rocks()[3].id, 150));

    // Through the bytes the universe store keeps.
    Neuron::ByteWriter writer;
    Game::EncodeBelt(writer, original.Capture());
    Neuron::ByteReader reader(writer.Bytes());
    Game::BeltState decoded;
    Assert::IsTrue(Game::DecodeBelt(reader, decoded));
    Assert::IsTrue(reader.IsComplete());
    Assert::IsTrue(SameRocks(original.Rocks(), decoded.rocks));
    Assert::AreEqual(original.Capture().randomState, decoded.randomState);
    Assert::AreEqual(original.Capture().nextRockId, decoded.nextRockId);
    Assert::AreEqual(original.Capture().nextRefillTick, decoded.nextRefillTick);

    Game::BeltSimulation restored(1u);
    restored.Restore(decoded);
    Assert::IsTrue(restored.TakeEvents().entered.empty()); // a restore is no news
    for (std::uint32_t tick = 5001u; tick <= 5000u + 2u * CROSSING_TICKS; ++tick)
    {
      original.Step(tick);
      restored.Step(tick);
      if (tick % 500u == 0u)
      {
        Assert::IsTrue(SameRocks(original.Rocks(), restored.Rocks()));
      }
    }
  }

  TEST_METHOD(ABeltThatDoesNotReadSoundIsRefused)
  {
    Neuron::ByteWriter writer;
    Game::EncodeBelt(writer, CraftedState(2));
    const std::vector<std::byte> whole = writer.Bytes();
    const auto decodes = [](const std::vector<std::byte>& _bytes)
    {
      Neuron::ByteReader reader(_bytes);
      Game::BeltState state;
      return Game::DecodeBelt(reader, state);
    };
    Assert::IsTrue(decodes(whole));
    // The header is 20 bytes; each rock is id, size, ore, entry tick and entry position, 21.
    const std::size_t secondRock = 20 + 21;
    const auto with = [&whole](std::size_t _offset, std::uint8_t _value)
    {
      std::vector<std::byte> bytes = whole;
      bytes.at(_offset) = std::byte{_value};
      return bytes;
    };
    Assert::IsFalse(decodes(with(secondRock + 4, 3)));    // a fourth size
    Assert::IsFalse(decodes(with(secondRock + 4, 2)));    // Small, with a Large rock's ore
    Assert::IsFalse(decodes(with(secondRock + 0, 1)));    // the same id as the first rock
    Assert::IsFalse(decodes(with(secondRock + 3, 0xFF))); // an id past the next one
    Assert::IsFalse(decodes(with(16 + 3, 0xFF)));         // a count of rocks that are not there
    std::vector<std::byte> noOre = whole;
    std::fill_n(noOre.begin() + static_cast<std::ptrdiff_t>(secondRock + 5), 4, std::byte{0});
    Assert::IsFalse(decodes(noOre)); // a rock with nothing left in it
    const auto withFloat = [&whole](std::size_t _offset, std::uint32_t _bits)
    {
      std::vector<std::byte> bytes = whole;
      for (std::size_t index = 0; index < 4; ++index)
      {
        bytes.at(_offset + index) = static_cast<std::byte>((_bits >> (index * 8)) & 0xFFu);
      }
      return bytes;
    };
    Assert::IsFalse(decodes(withFloat(secondRock + 13, 0x7FC00000u))); // an entry point that is not a number
    Assert::IsFalse(decodes(withFloat(secondRock + 17, 0x7F800000u))); // or is infinitely far away
    const std::vector<std::byte> shorter(whole.begin(), whole.end() - 1);
    Assert::IsFalse(decodes(shorter));
  }

  TEST_METHOD(TheBeltIsOutsideTheSafeZoneAndInReachOfDroneRouteB)
  {
    const Game::SafeZones zones = Game::MvpSafeZones();
    const auto& routeB = Game::DRONE_ROUTES[1];
    constexpr float STEP_TILES = 0.25f;
    const int acrossSteps = static_cast<int>(Game::BELT_WIDTH_TILES / STEP_TILES);
    const int alongSteps = static_cast<int>((Game::BELT_LENGTH_TILES + 2.0f * Game::ROCK_RADIUS_LARGE_TILES) / STEP_TILES);
    for (int along = 0; along <= alongSteps; ++along)
    {
      for (int across = 0; across <= acrossSteps; ++across)
      {
        const float alongTiles = STEP_TILES * static_cast<float>(along) - Game::ROCK_RADIUS_LARGE_TILES;
        const float acrossTiles = STEP_TILES * static_cast<float>(across) - Game::BELT_WIDTH_TILES / 2.0f;
        // Every rock, the largest at the band's very ends included, is outside the zone, by more than the largest radius.
        const Neuron::WorldVector pointWorld = Game::BeltPointWorld(Game::MVP_BELT, alongTiles, acrossTiles);
        Assert::IsFalse(zones.InSafeZone(pointWorld));
        for (const float offsetX : {-Game::ROCK_RADIUS_LARGE_TILES, Game::ROCK_RADIUS_LARGE_TILES})
        {
          for (const float offsetY : {-Game::ROCK_RADIUS_LARGE_TILES, Game::ROCK_RADIUS_LARGE_TILES})
          {
            Assert::IsFalse(zones.InSafeZone({pointWorld.x + offsetX, pointWorld.y + offsetY}));
          }
        }
      }
    }
    // Route B's drones can chase a ship anywhere among the rocks: every rock's center is inside their leash.
    const int bandAlongSteps = static_cast<int>(Game::BELT_LENGTH_TILES / STEP_TILES);
    for (int along = 0; along <= bandAlongSteps; ++along)
    {
      for (int across = 0; across <= acrossSteps; ++across)
      {
        const float alongTiles = STEP_TILES * static_cast<float>(along);
        const float acrossTiles = STEP_TILES * static_cast<float>(across) - Game::BELT_WIDTH_TILES / 2.0f;
        Assert::IsTrue(DistanceToRouteTiles(Game::BeltPointWorld(Game::MVP_BELT, alongTiles, acrossTiles), routeB) <
                       Game::DRONE_LEASH_TILES);
      }
    }
    // Some of it is within a drone's aggro range of the route itself, so a drone on patrol notices a ship mining there.
    Assert::IsTrue(DistanceToRouteTiles(Game::BeltPointWorld(Game::MVP_BELT, Game::BELT_LENGTH_TILES / 2.0f, 0.0f), routeB) <
                   Game::DRONE_AGGRO_TILES);
  }
};

} // namespace GameLogicTests
