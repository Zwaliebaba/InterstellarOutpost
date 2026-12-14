#include "pch.h"

#include "CombatTuning.h"
#include "PoseHistory.h"

#include <array>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// Where ship _id stands at the end of _tick in these tests: x is the tick, y the id, so a pose names its frame.
[[nodiscard]] Game::HullPose PoseOf(Game::EntityId _id, std::uint32_t _tick)
{
  return {{static_cast<float>(_tick), static_cast<float>(_id)}, Neuron::Direction::D49};
}

/// Records ticks _first to _last, each with _ids (sorted) standing where PoseOf has them.
void RecordTicks(Game::PoseHistory& _history, std::uint32_t _first, std::uint32_t _last, const std::vector<Game::EntityId>& _ids)
{
  for (std::uint32_t tick = _first; tick <= _last; ++tick)
  {
    std::vector<Game::ShipPose> ships;
    ships.reserve(_ids.size());
    for (const Game::EntityId id : _ids)
    {
      ships.push_back({id, PoseOf(id, tick)});
    }
    _history.Record(tick, ships);
  }
}

/// The pose, failing the test when there is none.
[[nodiscard]] Game::HullPose Known(const std::optional<Game::HullPose>& _pose)
{
  Assert::IsTrue(_pose.has_value());
  return _pose.value_or(Game::HullPose{{-1000.0f, -1000.0f}, Neuron::Direction::D1});
}

/// The tick a pose from PoseOf stands for.
[[nodiscard]] std::uint32_t TickOf(const std::optional<Game::HullPose>& _pose)
{
  return static_cast<std::uint32_t>(Known(_pose).positionWorld.x);
}

} // namespace

TEST_CLASS(PoseHistoryTests)
{
public:
  TEST_METHOD(APoseIsWhereTheShipStoodAtTheEndOfThatTick)
  {
    Game::PoseHistory history;
    Assert::IsFalse(history.PoseAt(7, 1).has_value());
    RecordTicks(history, 1, 5, {3, 7});
    Assert::AreEqual(3u, TickOf(history.PoseAt(7, 3)));
    Assert::AreEqual(7.0f, Known(history.PoseAt(7, 3)).positionWorld.y);
    Assert::AreEqual(5u, TickOf(history.PoseAt(3, 5)));
    Assert::IsTrue(Known(history.PoseAt(3, 5)).facing == Neuron::Direction::D49);
  }

  TEST_METHOD(ATickOutsideTheFramesIsTheOldestOrTheNewest)
  {
    Game::PoseHistory history;
    RecordTicks(history, 10, 14, {7});
    Assert::AreEqual(10u, TickOf(history.PoseAt(7, 2)));
    Assert::AreEqual(10u, TickOf(history.PoseAt(7, 0)));
    Assert::AreEqual(14u, TickOf(history.PoseAt(7, 15)));
    Assert::AreEqual(14u, TickOf(history.PoseAt(7, 4000000000u)));
  }

  TEST_METHOD(AnUnknownShipHasNoPose)
  {
    Game::PoseHistory history;
    RecordTicks(history, 1, 3, {3, 7});
    Assert::IsFalse(history.PoseAt(5, 2).has_value());
    Assert::IsFalse(history.PoseAt(0, 2).has_value());
    // A ship that has left: the frames from then on do not hold it.
    RecordTicks(history, 4, 6, {3});
    Assert::IsFalse(history.PoseAt(7, 6).has_value());
    Assert::AreEqual(3u, TickOf(history.PoseAt(7, 3)));
  }

  TEST_METHOD(OnlyTheFramesARewindCanReachAreKept)
  {
    Game::PoseHistory history;
    const std::uint32_t oldestTick = 60u - static_cast<std::uint32_t>(Game::REWIND_MAX_TICKS);
    RecordTicks(history, 1, 60, {7});
    Assert::AreEqual(oldestTick, history.OldestTick().value_or(0));
    Assert::AreEqual(60u, history.NewestTick().value_or(0));
    Assert::AreEqual(oldestTick, TickOf(history.PoseAt(7, 10)));
    Assert::AreEqual(oldestTick, TickOf(history.PoseAt(7, oldestTick - 1u)));
    Assert::AreEqual(oldestTick + 1u, TickOf(history.PoseAt(7, oldestTick + 1u)));
    // A shot fired in the next tick, rewound as far as it can be, is tested against the oldest frame kept.
    Assert::AreEqual(60u + 1u - 1u - static_cast<std::uint32_t>(Game::REWIND_MAX_TICKS), history.OldestTick().value_or(0));
  }

  TEST_METHOD(AShipThatAppearsLateStandsWhereItAppearedBeforeThat)
  {
    Game::PoseHistory history;
    RecordTicks(history, 1, 5, {3});
    // Ship 9 is placed between ticks 5 and 6, at the far end of the field.
    const Game::HullPose arrivalPose{{90.0f, 9.0f}, Neuron::Direction::D17};
    history.Appear(9, arrivalPose);
    Assert::AreEqual(90.0f, Known(history.PoseAt(9, 5)).positionWorld.x); // where it stands before tick 6's flying
    Assert::AreEqual(90.0f, Known(history.PoseAt(9, 2)).positionWorld.x); // and for any tick before that
    Assert::IsTrue(Known(history.PoseAt(9, 2)).facing == Neuron::Direction::D17);
    Assert::AreEqual(90.0f, Known(history.PoseAt(9, 6)).positionWorld.x); // newer than the newest frame: still there
    RecordTicks(history, 6, 8, {3, 9});
    Assert::AreEqual(7u, TickOf(history.PoseAt(9, 7)));
    Assert::AreEqual(90.0f, Known(history.PoseAt(9, 5)).positionWorld.x);
    // Once the oldest frame is after it appeared, the oldest frame stands for every tick before.
    RecordTicks(history, 9, 60, {3, 9});
    Assert::AreEqual(60u - static_cast<std::uint32_t>(Game::REWIND_MAX_TICKS), TickOf(history.PoseAt(9, 1)));

    // A ship the frames show only from some tick on, and never said to have appeared, has no pose before that.
    Game::PoseHistory unannounced;
    RecordTicks(unannounced, 1, 3, {3});
    RecordTicks(unannounced, 4, 5, {3, 9});
    Assert::IsFalse(unannounced.PoseAt(9, 2).has_value());
    Assert::AreEqual(4u, TickOf(unannounced.PoseAt(9, 4)));
  }

  TEST_METHOD(AShipPlacedAgainStartsItsHistoryAgain)
  {
    // Ship 7 flies for ten ticks, then is placed somewhere else, as a respawn or an FTL arrival places a ship: none of where it
    // flew before is ever given again, at any tick.
    Game::PoseHistory history;
    RecordTicks(history, 1, 10, {7});
    const Game::HullPose arrivalPose{{-50.0f, -50.0f}, Neuron::Direction::D33};
    history.Appear(7, arrivalPose);
    for (std::uint32_t tick = 0; tick <= 12; ++tick)
    {
      Assert::AreEqual(-50.0f, Known(history.PoseAt(7, tick)).positionWorld.x);
    }
    RecordTicks(history, 11, 13, {7});
    Assert::AreEqual(12u, TickOf(history.PoseAt(7, 12)));
    Assert::AreEqual(-50.0f, Known(history.PoseAt(7, 10)).positionWorld.x);
    Assert::AreEqual(-50.0f, Known(history.PoseAt(7, 1)).positionWorld.x);

    // Placed twice before a frame: the later place.
    history.Appear(7, {{-60.0f, 0.0f}, Neuron::Direction::D1});
    history.Appear(7, {{-70.0f, 0.0f}, Neuron::Direction::D1});
    Assert::AreEqual(-70.0f, Known(history.PoseAt(7, 13)).positionWorld.x);

    // Cleared, as a restored universe clears it: nothing is known until a ship appears or a frame is recorded.
    history.Clear();
    Assert::IsFalse(history.PoseAt(7, 13).has_value());
    Assert::IsFalse(history.NewestTick().has_value());
  }

  TEST_METHOD(ATickThatDoesNotFollowStartsTheFramesAgain)
  {
    Game::PoseHistory history;
    RecordTicks(history, 1, 10, {7});
    RecordTicks(history, 50, 50, {7});
    Assert::AreEqual(50u, history.OldestTick().value_or(0));
    Assert::AreEqual(50u, TickOf(history.PoseAt(7, 9)));
  }

  TEST_METHOD(ARewindRunsFromTheFrameBeforeTheTickToTheViewHeldToTheCap)
  {
    Assert::AreEqual(0, Game::RewindTicks(100, 0));  // no snapshot yet when the command was made
    Assert::AreEqual(0, Game::RewindTicks(100, 99)); // the frame before tick 100: where the ships stand now
    Assert::AreEqual(6, Game::RewindTicks(100, 93));
    Assert::AreEqual(Game::REWIND_MAX_TICKS, Game::RewindTicks(100, 99 - Game::REWIND_MAX_TICKS));
    Assert::AreEqual(Game::REWIND_MAX_TICKS, Game::RewindTicks(100, 1)); // held to the cap
    Assert::AreEqual(0, Game::RewindTicks(100, 100));                    // a view of the future is the present
    Assert::AreEqual(0, Game::RewindTicks(100, 4000000000u));
    Assert::AreEqual(0, Game::RewindTicks(0, 5));
  }
};

} // namespace GameLogicTests
