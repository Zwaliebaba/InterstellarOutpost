#include "pch.h"

#include "CombatTuning.h"
#include "SensorRange.h"

#include <array>
#include <cstdint>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

[[nodiscard]] std::uint64_t NextRandom(std::uint64_t& _state) noexcept
{
  _state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = _state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

/// A point inside a square of _sideTiles round the origin.
[[nodiscard]] Neuron::WorldVector RandomPoint(std::uint64_t& _state, float _sideTiles)
{
  const auto unit = [&_state] { return static_cast<float>(NextRandom(_state) >> 40) / 16777216.0f - 0.5f; };
  const float x = unit() * _sideTiles;
  const float y = unit() * _sideTiles;
  return {x, y};
}

} // namespace

TEST_CLASS(SensorRangeTests)
{
public:
  TEST_METHOD(RangeIsMeasuredInAStraightLineAndIncludesTheEdge)
  {
    const std::array<Neuron::WorldVector, 1> observer = {Neuron::WorldVector{0.0f, 0.0f}};
    Assert::IsTrue(Game::InSensorRange({24.0f, 0.0f}, observer, 24.0f));
    Assert::IsFalse(Game::InSensorRange({24.01f, 0.0f}, observer, 24.0f));
    Assert::IsTrue(Game::InSensorRange({16.9f, 16.9f}, observer, 24.0f));  // 23.9 tiles away on the diagonal
    Assert::IsFalse(Game::InSensorRange({17.0f, 17.0f}, observer, 24.0f)); // 24.04
    Assert::IsFalse(Game::InSensorRange({0.0f, 0.0f}, {}, 24.0f));         // no observers, nothing sensed
  }

  TEST_METHOD(AShipComesIntoRangeAndLeavesPastTheHysteresis)
  {
    const std::array<Neuron::WorldVector, 1> observer = {Neuron::WorldVector{0.0f, 0.0f}};
    const float range = Game::SENSOR_RANGE_TILES;
    const float outer = Game::SENSOR_RANGE_TILES + Game::SENSOR_HYSTERESIS_TILES;
    const auto sense = [&observer](std::vector<Game::EntityId> _before, float _distanceTiles)
    {
      const std::array<Game::SensorContact, 1> contact = {Game::SensorContact{5u, {_distanceTiles, 0.0f}}};
      return Game::UpdateSensed(_before, contact, observer);
    };

    // Coming in: not until it is within range.
    Assert::IsTrue(sense({}, range + 1.0f).empty());
    std::vector<Game::EntityId> sensed = sense({}, range);
    Assert::AreEqual(std::size_t{1}, sensed.size());
    // Once in, it stays in past the range, up to the hysteresis...
    sensed = sense(sensed, outer - 0.01f);
    Assert::AreEqual(std::size_t{1}, sensed.size());
    // ...and goes beyond it.
    sensed = sense(sensed, outer + 0.01f);
    Assert::IsTrue(sensed.empty());
    // Then it must come back within range, not the hysteresis, to be picked up again.
    Assert::IsTrue(sense(sensed, outer - 0.01f).empty());
  }

  TEST_METHOD(AlliesShareWhatTheirSensorsReach)
  {
    // A ship far from one observer is sensed by the side when another observer, an ally, is near it.
    const std::array<Neuron::WorldVector, 2> observers = {Neuron::WorldVector{0.0f, 0.0f}, Neuron::WorldVector{100.0f, 0.0f}};
    const std::array<Game::SensorContact, 3> contacts = {Game::SensorContact{1u, {5.0f, 0.0f}}, Game::SensorContact{2u, {95.0f, 0.0f}},
                                                         Game::SensorContact{3u, {50.0f, 0.0f}}};
    const std::vector<Game::EntityId> sensed = Game::UpdateSensed({}, contacts, observers);
    Assert::AreEqual(std::size_t{2}, sensed.size());
    Assert::AreEqual(1u, sensed[0]);
    Assert::AreEqual(2u, sensed[1]); // in the order of the contacts; 3, halfway, is out of everyone's range
  }

  TEST_METHOD(CoverageAnswersAsTestingEveryObserverDoes)
  {
    // The grid only skips observers that are too far to matter: against InSensorRange over all of them, the same answers at
    // both ranges, and the reach is the nearer range a point is within.
    std::uint64_t state = 0x5EED0020u;
    std::vector<Neuron::WorldVector> observers;
    observers.reserve(40);
    for (int index = 0; index < 40; ++index)
    {
      observers.push_back(RandomPoint(state, 200.0f));
    }
    const Game::SensorCoverage coverage(observers);
    const float outer = Game::SENSOR_RANGE_TILES + Game::SENSOR_HYSTERESIS_TILES;
    for (int query = 0; query < 2000; ++query)
    {
      const Neuron::WorldVector point = RandomPoint(state, 260.0f);
      const bool in = Game::InSensorRange(point, observers, Game::SENSOR_RANGE_TILES);
      const bool within = Game::InSensorRange(point, observers, outer);
      Assert::AreEqual(in, coverage.InRange(point, Game::SENSOR_RANGE_TILES));
      Assert::AreEqual(within, coverage.InRange(point, outer));
      const Game::SensorReach expected = in ? Game::SensorReach::In : (within ? Game::SensorReach::Hysteresis : Game::SensorReach::Out);
      Assert::IsTrue(expected == coverage.ReachOf(point));
    }
  }

  TEST_METHOD(CoverageWithNoObserversReachesNothing)
  {
    Assert::IsTrue(Game::SensorCoverage().ReachOf({0.0f, 0.0f}) == Game::SensorReach::Out);
    Assert::IsFalse(Game::SensorCoverage().InRange({0.0f, 0.0f}, 24.0f));
  }

  TEST_METHOD(SharedReachGivesEachPlayerTheirOwnHysteresis)
  {
    // One contact on the edge, 26 tiles out: sensed by the player who had it, not by one who did not, from the same reach.
    const std::array<Neuron::WorldVector, 1> observer = {Neuron::WorldVector{0.0f, 0.0f}};
    const std::array<Game::SensorContact, 1> contact = {Game::SensorContact{5u, {26.0f, 0.0f}}};
    const std::vector<Game::SensorReach> reach = Game::ReachOfContacts(Game::SensorCoverage(observer), contact);
    Assert::IsTrue(reach[0] == Game::SensorReach::Hysteresis);
    const std::vector<Game::EntityId> had = {5u};
    Assert::AreEqual(std::size_t{1}, Game::UpdateSensed(had, contact, reach).size());
    Assert::IsTrue(Game::UpdateSensed({}, contact, reach).empty());
  }

  TEST_METHOD(AnExtraObserverAddsToTheSharedReach)
  {
    // The place a player's ship was lost senses for that player alone.
    const std::array<Neuron::WorldVector, 1> observer = {Neuron::WorldVector{0.0f, 0.0f}};
    const std::array<Neuron::WorldVector, 1> lost = {Neuron::WorldVector{100.0f, 0.0f}};
    const std::array<Game::SensorContact, 3> contacts = {Game::SensorContact{1u, {5.0f, 0.0f}}, Game::SensorContact{2u, {110.0f, 0.0f}},
                                                         Game::SensorContact{3u, {50.0f, 0.0f}}};
    const std::vector<Game::SensorReach> reach = Game::ReachOfContacts(Game::SensorCoverage(observer), contacts);
    const std::vector<Game::EntityId> sensed = Game::UpdateSensed({}, contacts, reach, lost);
    Assert::AreEqual(std::size_t{2}, sensed.size());
    Assert::AreEqual(1u, sensed[0]);
    Assert::AreEqual(2u, sensed[1]);
    // A contact on the edge of the lost place's range is kept by the hysteresis alone when it was sensed before.
    const std::array<Game::SensorContact, 1> edge = {Game::SensorContact{7u, {100.0f + 26.0f, 0.0f}}};
    const std::vector<Game::SensorReach> edgeReach = Game::ReachOfContacts(Game::SensorCoverage(observer), edge);
    const std::vector<Game::EntityId> had = {7u};
    Assert::AreEqual(std::size_t{1}, Game::UpdateSensed(had, edge, edgeReach, lost).size());
    Assert::IsTrue(Game::UpdateSensed({}, edge, edgeReach, lost).empty());
  }

  TEST_METHOD(ASensedListInAnyOrderStillGivesTheHysteresis)
  {
    // The list a server keeps is in contact order, which is sorted, but the answer must not depend on it.
    const std::array<Neuron::WorldVector, 1> observer = {Neuron::WorldVector{0.0f, 0.0f}};
    const std::array<Game::SensorContact, 3> contacts = {Game::SensorContact{9u, {26.0f, 0.0f}}, Game::SensorContact{3u, {26.0f, 1.0f}},
                                                         Game::SensorContact{6u, {26.0f, 2.0f}}};
    const std::vector<Game::EntityId> before = {9u, 3u};
    const std::vector<Game::EntityId> sensed = Game::UpdateSensed(before, contacts, observer);
    Assert::AreEqual(std::size_t{2}, sensed.size());
    Assert::AreEqual(9u, sensed[0]);
    Assert::AreEqual(3u, sensed[1]);
  }
};

} // namespace GameLogicTests
