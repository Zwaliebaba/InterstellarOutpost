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
    const std::array<std::uint32_t, 4> expected{0x394A50u, 0x819796u, 0xA8B5B2u, 0xC7CFCCu};
    Assert::IsTrue(Game::HULL_RAMP.stepsRgb == expected);
  }

  TEST_METHOD(TheEightRampsMatchDesignMdInOrder)
  {
    // Design.md, "Faction ramps", darkest first: Gray, Navy, Cyan, Green, Brown, Red, Purple, Pink.
    const std::array<std::array<std::uint32_t, 4>, 8> expected{{{0x394A50u, 0x819796u, 0xA8B5B2u, 0xC7CFCCu},
                                                                {0x172038u, 0x253A5Eu, 0x3C5E8Bu, 0x4F8FBAu},
                                                                {0x3C5E8Bu, 0x4F8FBAu, 0x73BED3u, 0xA4DDDBu},
                                                                {0x19332Du, 0x25562Eu, 0x468232u, 0x75A743u},
                                                                {0x341C27u, 0x4D2B32u, 0x7A4841u, 0xAD7757u},
                                                                {0x411D31u, 0x752438u, 0xA53030u, 0xCF573Cu},
                                                                {0x1E1D39u, 0x402751u, 0x7A367Bu, 0xA23E8Cu},
                                                                {0x7A367Bu, 0xA23E8Cu, 0xC65197u, 0xDF84A5u}}};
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
