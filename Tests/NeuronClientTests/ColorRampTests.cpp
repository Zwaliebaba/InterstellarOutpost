#include "pch.h"

#include "ColorRamp.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

namespace
{

// The hull steps of Design.md, and the Navy ramp that replaces them there.
const Neuron::ColorRamp HULL{{0x555555u, 0x55AAAAu, 0xAAAAAAu, 0xAAFFFFu}};
constexpr std::uint32_t RAMP_STEPS_NONE = 99;
const Neuron::ColorRamp NAVY{{0x000055u, 0x0000AAu, 0x0055AAu, 0x0055FFu}};

} // namespace

TEST_CLASS(ColorRampTests)
{
public:
  TEST_METHOD(EachStepOfTheSourceIsFoundAtItsOwnIndex)
  {
    for (std::uint32_t step = 0; step < Neuron::RAMP_STEPS; ++step)
    {
      const std::optional<std::uint32_t> matched = Neuron::MatchRampStep(HULL.stepsRgb[step], HULL);
      Assert::IsTrue(matched.has_value());
      Assert::AreEqual(step, matched.value_or(RAMP_STEPS_NONE));
    }
  }

  TEST_METHOD(EachHullStepBecomesTheSameStepOfTheTarget)
  {
    for (std::uint32_t step = 0; step < Neuron::RAMP_STEPS; ++step)
    {
      Assert::AreEqual(NAVY.stepsRgb[step], Neuron::SwapRampColor(HULL.stepsRgb[step], HULL, NAVY));
    }
  }

  TEST_METHOD(TheOutlineTheStripeAndTheEngineBluesStayAsDrawn)
  {
    for (const std::uint32_t color : {0x000000u, 0xFFAA55u, 0xFFAA00u, 0xFF5500u, 0x0055AAu, 0x0055FFu, 0x55AAFFu, 0xFFFFFFu})
    {
      Assert::IsFalse(Neuron::MatchRampStep(color, HULL).has_value());
      Assert::AreEqual(color, Neuron::SwapRampColor(color, HULL, NAVY));
    }
  }

  TEST_METHOD(AColorOneStepOffInAnyChannelDoesNotMatch)
  {
    // The tolerance is half an 8-bit step, so only an identical 8-bit colour matches: a whole step off is a miss.
    for (const std::uint32_t hull : HULL.stepsRgb)
    {
      for (const std::uint32_t shift : {0u, 8u, 16u})
      {
        for (const int delta : {-1, 1})
        {
          const std::uint32_t channel = (hull >> shift) & 0xFFu;
          const std::uint32_t nearMiss = (hull & ~(0xFFu << shift)) | ((channel + static_cast<std::uint32_t>(delta)) & 0xFFu) << shift;
          Assert::IsFalse(Neuron::MatchRampStep(nearMiss, HULL).has_value());
          Assert::AreEqual(nearMiss, Neuron::SwapRampColor(nearMiss, HULL, NAVY));
        }
      }
    }
  }

  TEST_METHOD(TheTopByteIsIgnored)
  {
    Assert::AreEqual(NAVY.stepsRgb[2], Neuron::SwapRampColor(0xFF000000u | HULL.stepsRgb[2], HULL, NAVY));
    Assert::IsTrue(Neuron::MatchRampStep(0xFF000000u | HULL.stepsRgb[0], HULL).has_value());
  }

  TEST_METHOD(SwappingToTheSourceItselfChangesNothing)
  {
    for (const std::uint32_t color : HULL.stepsRgb)
    {
      Assert::AreEqual(color, Neuron::SwapRampColor(color, HULL, HULL));
    }
  }

  TEST_METHOD(TheShaderRecoversTheSameEightBitValueFromEveryUnormTexel)
  {
    // SpritesPS.hlsl reads a texel as n / 255 in 32-bit float and takes floor(x * 255 + 0.5). That must be n for all 256 n.
    for (std::uint32_t n = 0; n < 256; ++n)
    {
      const float loaded = static_cast<float>(n) / 255.0f;
      Assert::AreEqual(n, static_cast<std::uint32_t>(std::floor(loaded * 255.0f + 0.5f)));
    }
  }
};

} // namespace NeuronClientTests
