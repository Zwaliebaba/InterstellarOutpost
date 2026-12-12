#include "pch.h"

#include "CombatTuning.h"
#include "SensorRange.h"

#include <array>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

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
};

} // namespace GameLogicTests
