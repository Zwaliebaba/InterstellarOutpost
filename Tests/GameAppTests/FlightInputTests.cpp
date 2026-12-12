#include "pch.h"

#include "FlightInput.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(FlightInputTests)
{
public:
  TEST_METHOD(EachKeyAsksForItsOwnThing)
  {
    Assert::IsTrue(Game::CommandFromKeys({.speedUp = true}).throttle == Game::ThrottleInput::Raise);
    Assert::IsTrue(Game::CommandFromKeys({.slowDown = true}).throttle == Game::ThrottleInput::Lower);
    Assert::IsTrue(Game::CommandFromKeys({.turnLeft = true}).turn == Game::TurnInput::Left);
    Assert::IsTrue(Game::CommandFromKeys({.turnRight = true}).turn == Game::TurnInput::Right);
    Assert::IsTrue(Game::CommandFromKeys({.fire = true}).fire);

    const Game::ShipCommand nothing = Game::CommandFromKeys({});
    Assert::IsTrue(nothing.throttle == Game::ThrottleInput::Hold);
    Assert::IsTrue(nothing.turn == Game::TurnInput::None);
    Assert::IsFalse(nothing.fire);
  }

  TEST_METHOD(OppositeKeysCancelAndTheRestCombine)
  {
    const Game::ShipCommand both = Game::CommandFromKeys({.speedUp = true, .slowDown = true, .turnLeft = true, .turnRight = true});
    Assert::IsTrue(both.throttle == Game::ThrottleInput::Hold);
    Assert::IsTrue(both.turn == Game::TurnInput::None);

    const Game::ShipCommand all = Game::CommandFromKeys({.speedUp = true, .turnRight = true, .fire = true});
    Assert::IsTrue(all.throttle == Game::ThrottleInput::Raise);
    Assert::IsTrue(all.turn == Game::TurnInput::Right);
    Assert::IsTrue(all.fire);
  }
};

} // namespace GameAppTests
