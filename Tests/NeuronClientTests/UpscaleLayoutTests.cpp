#include "pch.h"

#include "SpriteRenderer.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

namespace
{

/// Whatever the window, the scaled view covers it exactly, overhanging by less than one scaled pixel, split evenly.
void AssertCovers(const Neuron::UpscaleLayout& _layout, int _windowWidthPixels, int _windowHeightPixels)
{
  const int overhangX = _layout.viewPixels.widthPixels * _layout.scale - _windowWidthPixels;
  const int overhangY = _layout.viewPixels.heightPixels * _layout.scale - _windowHeightPixels;
  Assert::IsTrue(overhangX >= 0 && overhangX < _layout.scale);
  Assert::IsTrue(overhangY >= 0 && overhangY < _layout.scale);
  Assert::AreEqual(-(overhangX / 2), _layout.offsetXPixels);
  Assert::AreEqual(-(overhangY / 2), _layout.offsetYPixels);
  Assert::IsTrue(_layout.viewPixels.widthPixels >= Neuron::MIN_VIEW_WIDTH_PIXELS || _layout.scale == 1);
  Assert::IsTrue(_layout.viewPixels.heightPixels >= Neuron::MIN_VIEW_HEIGHT_PIXELS || _layout.scale == 1);
}

} // namespace

TEST_CLASS(UpscaleLayoutTests)
{
public:
  TEST_METHOD(SixteenByNineDisplaysShowTheMinimumView)
  {
    constexpr std::array<std::array<int, 3>, 3> CASES = {{{1920, 1080, 3}, {2560, 1440, 4}, {3840, 2160, 6}}};
    for (const std::array<int, 3>& item : CASES)
    {
      const Neuron::UpscaleLayout layout = Neuron::ComputeUpscaleLayout(item[0], item[1]);
      Assert::AreEqual(item[2], layout.scale);
      Assert::IsTrue(layout.viewPixels == Neuron::MIN_VIEW_PIXELS);
      Assert::AreEqual(0, layout.offsetXPixels);
      Assert::AreEqual(0, layout.offsetYPixels);
    }
  }

  TEST_METHOD(OtherShapesShowMoreAtTheSameScale)
  {
    struct Case
    {
      int windowWidthPixels;
      int windowHeightPixels;
      int scale;
      Neuron::PixelSize viewPixels;
    };
    constexpr std::array<Case, 4> CASES = {{
      {1920, 1200, 3, {640, 400}}, // 16:10: more space above and below
      {3440, 1440, 4, {860, 360}}, // 21:9: more space to the sides
      {1366, 768, 2, {683, 384}},  // not a multiple of anything
      {1280, 1024, 2, {640, 512}}, // 5:4
    }};
    for (const Case& item : CASES)
    {
      const Neuron::UpscaleLayout layout = Neuron::ComputeUpscaleLayout(item.windowWidthPixels, item.windowHeightPixels);
      Assert::AreEqual(item.scale, layout.scale);
      Assert::IsTrue(layout.viewPixels == item.viewPixels);
      AssertCovers(layout, item.windowWidthPixels, item.windowHeightPixels);
    }
  }

  TEST_METHOD(AnOddWindowOverhangsByLessThanAScaledPixel)
  {
    // 1921 x 1081 at x3: a 641 x 361 view is 1923 x 1083, one pixel over on each side.
    const Neuron::UpscaleLayout layout = Neuron::ComputeUpscaleLayout(1921, 1081);
    Assert::AreEqual(3, layout.scale);
    Assert::IsTrue(layout.viewPixels == Neuron::PixelSize{641, 361});
    Assert::AreEqual(-1, layout.offsetXPixels);
    Assert::AreEqual(-1, layout.offsetYPixels);
    for (int width = 640; width < 4000; width += 37)
    {
      for (int height = 360; height < 2400; height += 41)
      {
        AssertCovers(Neuron::ComputeUpscaleLayout(width, height), width, height);
      }
    }
  }

  TEST_METHOD(NeverBelowOne)
  {
    const Neuron::UpscaleLayout layout = Neuron::ComputeUpscaleLayout(100, 100);
    Assert::AreEqual(1, layout.scale);
    Assert::IsTrue(layout.viewPixels == Neuron::PixelSize{100, 100});
  }
};

} // namespace NeuronClientTests
