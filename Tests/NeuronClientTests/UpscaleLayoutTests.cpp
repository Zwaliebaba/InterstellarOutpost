#include "pch.h"

#include "SpriteRenderer.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

TEST_CLASS(UpscaleLayoutTests)
{
public:
  TEST_METHOD(CommonDisplaysScaleExactly)
  {
    constexpr std::array<std::array<int, 3>, 3> CASES = {{{1920, 1080, 3}, {2560, 1440, 4}, {3840, 2160, 6}}};
    for (const std::array<int, 3>& item : CASES)
    {
      const Neuron::UpscaleLayout layout = Neuron::ComputeUpscaleLayout(item[0], item[1]);
      Assert::AreEqual(item[2], layout.scale);
      Assert::AreEqual(0, layout.offsetXPixels);
      Assert::AreEqual(0, layout.offsetYPixels);
    }
  }

  TEST_METHOD(OtherSizesAreCenteredWithBars)
  {
    const Neuron::UpscaleLayout layout = Neuron::ComputeUpscaleLayout(1366, 768);
    Assert::AreEqual(2, layout.scale);
    Assert::AreEqual(43, layout.offsetXPixels);
    Assert::AreEqual(24, layout.offsetYPixels);
  }

  TEST_METHOD(NeverBelowOne)
  {
    Assert::AreEqual(1, Neuron::ComputeUpscaleLayout(100, 100).scale);
  }
};

} // namespace NeuronClientTests
