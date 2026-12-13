#include "pch.h"

#include "SnapshotTimeline.h"

#include <algorithm>
#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

Game::SensedShip Ship(Game::EntityId _id, Neuron::WorldVector _positionWorld, Neuron::Direction _facing = Neuron::Direction::D1)
{
  Game::SensedShip ship;
  ship.id = _id;
  ship.positionWorld = _positionWorld;
  ship.facing = _facing;
  return ship;
}

Game::SectorSnapshot Snapshot(std::uint32_t _tick, std::vector<Game::SensedShip> _ships)
{
  Game::SectorSnapshot snapshot;
  snapshot.tick = _tick;
  snapshot.ownShipId = 1;
  snapshot.ships = std::move(_ships);
  return snapshot;
}

const Game::SensedShip* Find(const std::vector<Game::SensedShip>& _ships, Game::EntityId _id)
{
  const auto found = std::ranges::find(_ships, _id, &Game::SensedShip::id);
  return found != _ships.end() ? &*found : nullptr;
}

// The ships must outlive the pointer: a temporary would leave it dangling.
const Game::SensedShip* Find(const std::vector<Game::SensedShip>&& _ships, Game::EntityId _id) = delete;

} // namespace

TEST_CLASS(SnapshotTimelineTests)
{
public:
  TEST_METHOD(AShipIsDrawnBetweenTheSnapshotsEitherSideWithTheEarlierFacing)
  {
    Game::SnapshotTimeline timeline;
    timeline.Add(Snapshot(3, {Ship(1, {}), Ship(2, {0.0f, 0.0f}, Neuron::Direction::D1)}));
    timeline.Add(Snapshot(6, {Ship(1, {}), Ship(2, {3.0f, 0.0f}, Neuron::Direction::D17)}));

    const std::vector<Game::SensedShip> between = timeline.ShipsAt(4.0);
    Assert::IsNull(Find(between, 1)); // the own ship is the prediction's, not the timeline's
    const Game::SensedShip* ship = Find(between, 2);
    Assert::IsNotNull(ship);
    Assert::AreEqual(1.0f, ship->positionWorld.x, 1e-5f);
    Assert::IsTrue(ship->facing == Neuron::Direction::D1);

    const std::vector<Game::SensedShip> pastShips = timeline.ShipsAt(9.5);
    const Game::SensedShip* past = Find(pastShips, 2);
    Assert::AreEqual(3.0f, past->positionWorld.x); // held at the newest, never run on
    Assert::IsTrue(past->facing == Neuron::Direction::D17);
    const std::vector<Game::SensedShip> earlyShips = timeline.ShipsAt(1.0);
    Assert::AreEqual(0.0f, Find(earlyShips, 2)->positionWorld.x);
  }

  TEST_METHOD(AShipGoneLaterHoldsAndOneNewLaterWaits)
  {
    Game::SnapshotTimeline timeline;
    timeline.Add(Snapshot(3, {Ship(2, {1.0f, 1.0f})}));
    timeline.Add(Snapshot(6, {Ship(3, {5.0f, 5.0f})}));
    const std::vector<Game::SensedShip> between = timeline.ShipsAt(5.0);
    Assert::AreEqual(std::size_t{1}, between.size());
    Assert::AreEqual(1.0f, Find(between, 2)->positionWorld.x);
    const std::vector<Game::SensedShip> later = timeline.ShipsAt(6.0);
    Assert::IsNull(Find(later, 2));
    Assert::IsNotNull(Find(later, 3));
  }

  TEST_METHOD(EventsAreHandedOutOnceWhenTheClockReachesThem)
  {
    Game::SnapshotTimeline timeline;
    Game::SectorSnapshot first = Snapshot(3, {});
    first.shotsFired.push_back({2, 10, 5, 0, {}, Neuron::Direction::D1});
    first.shotsFired.push_back({3, 11, 5, 0, {}, Neuron::Direction::D1});
    first.destroyed.push_back({3, 5, {}, {}});
    timeline.Add(first);
    Game::SectorSnapshot second = Snapshot(6, {});
    second.shotsEnded.push_back({5, 10, {}, Game::ShotEndReason::Station, 0});
    timeline.Add(second);

    Assert::IsTrue(timeline.Release(1.5).shotsFired.empty());
    Game::TimelineEvents events = timeline.Release(2.5);
    Assert::AreEqual(std::size_t{1}, events.shotsFired.size());
    Assert::AreEqual(10u, events.shotsFired[0].shotId);
    events = timeline.Release(4.0);
    Assert::AreEqual(std::size_t{1}, events.shotsFired.size());
    Assert::AreEqual(11u, events.shotsFired[0].shotId);
    Assert::AreEqual(std::size_t{1}, events.destroyed.size());
    Assert::IsTrue(events.shotsEnded.empty());
    events = timeline.Release(5.0);
    Assert::AreEqual(std::size_t{1}, events.shotsEnded.size());
    events = timeline.Release(100.0);
    Assert::IsTrue(events.shotsFired.empty() && events.shotsEnded.empty() && events.destroyed.empty());
  }

  TEST_METHOD(TheClockRunsTheDelayBehindTheServerAndEasesTowardIt)
  {
    Game::SnapshotTimeline timeline;
    Assert::AreEqual(0.0, timeline.DrawTick(0.5f));
    timeline.Add(Snapshot(30, {}));
    Assert::AreEqual(30.0, timeline.ServerTickEstimate());
    // A tick behind, as the own ship is drawn, and the delay behind that.
    Assert::AreEqual(30.0 - 1.0 - Game::INTERPOLATION_DELAY_TICKS + 0.5, timeline.DrawTick(0.5f));

    for (int tick = 0; tick < 3; ++tick)
    {
      timeline.AdvanceTick();
    }
    timeline.Add(Snapshot(33, {}));
    Assert::AreEqual(33.0, timeline.ServerTickEstimate());

    // A snapshot early by three ticks pulls the estimate a little; one far off resets it.
    timeline.Add(Snapshot(36, {}));
    Assert::AreEqual(33.0 + 3.0 * Game::TICK_ESTIMATE_EASE, timeline.ServerTickEstimate(), 1e-9);
    timeline.Add(Snapshot(90, {}));
    Assert::AreEqual(90.0, timeline.ServerTickEstimate());
    // An old snapshot says nothing new.
    timeline.Add(Snapshot(60, {}));
    Assert::AreEqual(90.0, timeline.ServerTickEstimate());
  }

  TEST_METHOD(ACommandsViewTickIsTheDrawTickRounded)
  {
    Game::SnapshotTimeline timeline;
    Assert::AreEqual(0u, Game::ViewTickOf(timeline.DrawTick(0.5f))); // before the first snapshot: no view, no rewind
    timeline.Add(Snapshot(30, {}));
    Assert::AreEqual(30u - 1u - static_cast<std::uint32_t>(Game::INTERPOLATION_DELAY_TICKS), Game::ViewTickOf(timeline.DrawTick(0.4f)));
    Assert::AreEqual(30u - static_cast<std::uint32_t>(Game::INTERPOLATION_DELAY_TICKS), Game::ViewTickOf(timeline.DrawTick(0.6f)));
    Assert::AreEqual(0u, Game::ViewTickOf(0.4));   // before the server's first tick
    Assert::AreEqual(0u, Game::ViewTickOf(-12.0)); // the first snapshots, drawn further back than the server has run
    Assert::AreEqual(0u, Game::ViewTickOf(1.0e12));
  }

  TEST_METHOD(AShipsClassIsKnownWhileASnapshotHoldsIt)
  {
    Game::SnapshotTimeline timeline;
    Game::SensedShip drone = Ship(4, {});
    drone.shipClass = Game::ShipClass::Destroyer;
    timeline.Add(Snapshot(3, {drone}));
    timeline.Add(Snapshot(6, {Ship(5, {})}));
    Assert::IsTrue(timeline.ShipClassOf(4) == Game::ShipClass::Destroyer);
    Assert::IsTrue(timeline.ShipClassOf(5) == Game::ShipClass::Frigate);
    Assert::IsFalse(timeline.ShipClassOf(1).has_value()); // the own ship is never kept
    Assert::IsFalse(timeline.ShipClassOf(9).has_value());
  }

  TEST_METHOD(AShipsFactionIsKnownWhileASnapshotHoldsIt)
  {
    Game::SnapshotTimeline timeline;
    Game::SensedShip drone = Ship(4, {0.0f, 0.0f});
    drone.faction = Game::ENEMY_FACTION;
    timeline.Add(Snapshot(3, {drone}));
    timeline.Add(Snapshot(6, {Ship(5, {})}));
    Assert::IsTrue(timeline.FactionOf(4) == Game::ENEMY_FACTION);
    Assert::IsTrue(timeline.FactionOf(5) == Game::PLAYER_FACTION);
    Assert::IsFalse(timeline.FactionOf(9).has_value());
  }

  TEST_METHOD(SnapshotsTheClockHasPassedAreDropped)
  {
    Game::SnapshotTimeline timeline;
    timeline.Add(Snapshot(3, {Ship(2, {0.0f, 0.0f})}));
    timeline.Add(Snapshot(6, {Ship(2, {3.0f, 0.0f})}));
    timeline.Add(Snapshot(9, {Ship(2, {6.0f, 0.0f})}));
    static_cast<void>(timeline.Release(7.0));
    // The frame at 3 is gone, so before 6 the ship is where the oldest kept frame has it.
    const std::vector<Game::SensedShip> before = timeline.ShipsAt(4.0);
    Assert::AreEqual(3.0f, Find(before, 2)->positionWorld.x);
    const std::vector<Game::SensedShip> between = timeline.ShipsAt(7.0);
    Assert::AreEqual(4.0f, Find(between, 2)->positionWorld.x, 1e-5f);
  }
};

} // namespace GameAppTests
