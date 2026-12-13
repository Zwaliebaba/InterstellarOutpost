#include "pch.h"

#include "FactionColors.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(FactionColorsTests)
{
public:
  TEST_METHOD(TheHullStepsAreThoseOfDesignMd)
  {
    const std::array<std::uint32_t, 4> expected{0x555555u, 0x55AAAAu, 0xAAAAAAu, 0xAAFFFFu};
    Assert::IsTrue(Game::HULL_RAMP.stepsRgb == expected);
  }

  TEST_METHOD(TheEightRampsMatchDesignMdInOrder)
  {
    // Design.md, "Faction ramps", darkest first: Gray, Navy, Cyan, Green, Brown, Red, Purple, Pink.
    const std::array<std::array<std::uint32_t, 4>, 8> expected{{{0x555555u, 0x55AAAAu, 0xAAAAAAu, 0xAAFFFFu},
                                                                {0x000055u, 0x0000AAu, 0x0055AAu, 0x0055FFu},
                                                                {0x0055AAu, 0x0055FFu, 0x55AAFFu, 0x55FFFFu},
                                                                {0x005500u, 0x00AA00u, 0x55AA55u, 0x55FF55u},
                                                                {0x550055u, 0x550000u, 0xAA5500u, 0xFFAA55u},
                                                                {0x550000u, 0xAA0000u, 0xFF0000u, 0xFF5555u},
                                                                {0x000055u, 0x550055u, 0xAA00AAu, 0xAA55AAu},
                                                                {0xAA00AAu, 0xAA55AAu, 0xFF55AAu, 0xFFAAFFu}}};
    for (std::size_t ramp = 0; ramp < Game::FACTION_RAMP_COUNT; ++ramp)
    {
      Assert::IsTrue(Game::FACTION_RAMPS[ramp].stepsRgb == expected[ramp]);
    }
  }

  TEST_METHOD(GrayIsTheHullAsDrawnAtIndexZero)
  {
    Assert::AreEqual(0, static_cast<int>(Game::FactionRamp::Gray));
    Assert::IsTrue(Game::FACTION_RAMPS[0].stepsRgb == Game::HULL_RAMP.stepsRgb);
    Assert::AreEqual(0, static_cast<int>(Game::RampIndexFor(200)));
  }

  TEST_METHOD(ReplacementRampsAreOffByOneFromTheIndex)
  {
    const std::span<const Neuron::ColorRamp> replacements = Game::ReplacementRamps();
    Assert::AreEqual(Game::FACTION_RAMP_COUNT - 1, replacements.size());
    Assert::IsTrue(replacements.size() <= Neuron::MAX_REPLACEMENT_RAMPS);
    for (std::size_t index = 1; index < Game::FACTION_RAMP_COUNT; ++index)
    {
      Assert::IsTrue(replacements[index - 1].stepsRgb == Game::FACTION_RAMPS[index].stepsRgb);
    }
  }

  TEST_METHOD(ThePlayerIsNavyAndTheEnemyIsRed)
  {
    Assert::AreEqual(static_cast<int>(Game::FactionRamp::Navy), static_cast<int>(Game::RampIndexFor(Game::PLAYER_FACTION)));
    Assert::AreEqual(static_cast<int>(Game::FactionRamp::Red), static_cast<int>(Game::RampIndexFor(Game::ENEMY_FACTION)));
  }

  TEST_METHOD(TheHullSwapsToTheFactionsRamp)
  {
    const std::uint8_t navy = Game::RampIndexFor(Game::PLAYER_FACTION);
    for (std::uint32_t step = 0; step < Neuron::RAMP_STEPS; ++step)
    {
      Assert::AreEqual(Game::FACTION_RAMPS[navy].stepsRgb[step],
                       Neuron::SwapRampColor(Game::HULL_RAMP.stepsRgb[step], Game::HULL_RAMP, Game::ReplacementRamps()[navy - 1u]));
    }
  }
};

} // namespace GameAppTests
