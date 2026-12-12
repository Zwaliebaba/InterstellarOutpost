#include "pch.h"

#include "FlightInput.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(FlightInputTests)
{
public:
  TEST_METHOD(AllSixteenKeyCombinations)
  {
    using Neuron::Direction;
    for (int mask = 0; mask < 16; ++mask)
    {
      Game::FlightKeys keys;
      keys.up = (mask & 1) != 0;
      keys.right = (mask & 2) != 0;
      keys.down = (mask & 4) != 0;
      keys.left = (mask & 8) != 0;
      const int screenX = (keys.right ? 1 : 0) - (keys.left ? 1 : 0);
      const int screenY = (keys.down ? 1 : 0) - (keys.up ? 1 : 0);

      // Indexed by [screenY + 1][screenX + 1], +y down.
      const std::array<std::array<std::optional<Direction>, 3>, 3> expected = {{
        {Direction::D3, Direction::D4, Direction::D5},
        {Direction::D2, std::nullopt, Direction::D6},
        {Direction::D1, Direction::D8, Direction::D7},
      }};
      const int row = screenY + 1;
      const int column = screenX + 1;
      Assert::IsTrue(Game::DirectionFromKeys(keys) == expected[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)]);
    }
  }

  TEST_METHOD(OppositeKeysCancel)
  {
    Assert::IsFalse(Game::DirectionFromKeys({true, false, true, false}).has_value());
    Assert::IsFalse(Game::DirectionFromKeys({true, true, true, true}).has_value());
    Assert::IsTrue(Game::DirectionFromKeys({true, true, true, false}) == Neuron::Direction::D6);
  }
};

} // namespace GameAppTests
