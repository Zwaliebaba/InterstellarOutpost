#include "pch.h"

#include "ViewLayout.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

namespace
{

/// Whatever the window and the zoom, the scaled view covers it, overhanging by less than one art pixel, split evenly to a
/// whole window pixel.
void AssertCovers(const Neuron::ViewLayout& _layout, int _windowWidthPixels, int _windowHeightPixels)
{
  const double scale = _layout.windowPixelsPerArtPixel;
  const double overhangX = _layout.viewPixels.widthPixels * scale - _windowWidthPixels;
  const double overhangY = _layout.viewPixels.heightPixels * scale - _windowHeightPixels;
  Assert::IsTrue(overhangX > -1e-3 && overhangX < scale + 1e-3);
  Assert::IsTrue(overhangY > -1e-3 && overhangY < scale + 1e-3);
  // The left and top overhang is at most half of it, and the right and bottom still reach the window's edge.
  Assert::IsTrue(_layout.offsetXPixels <= 0 && -_layout.offsetXPixels <= overhangX / 2.0 + 1e-3);
  Assert::IsTrue(_layout.offsetYPixels <= 0 && -_layout.offsetYPixels <= overhangY / 2.0 + 1e-3);
  Assert::IsTrue(overhangX + _layout.offsetXPixels > -1e-3);
  Assert::IsTrue(overhangY + _layout.offsetYPixels > -1e-3);
}

} // namespace

TEST_CLASS(ViewLayoutTests)
{
public:
  TEST_METHOD(AtZoomOneSixteenByNineDisplaysShowTheMinimumView)
  {
    constexpr std::array<std::array<int, 3>, 3> CASES = {{{1920, 1080, 3}, {2560, 1440, 4}, {3840, 2160, 6}}};
    for (const std::array<int, 3>& item : CASES)
    {
      const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(item[0], item[1], 1.0f);
      Assert::AreEqual(item[2], layout.standardScale);
      Assert::AreEqual(static_cast<float>(item[2]), layout.windowPixelsPerArtPixel);
      Assert::IsTrue(layout.viewPixels == Neuron::MIN_VIEW_PIXELS);
      Assert::AreEqual(0, layout.offsetXPixels);
      Assert::AreEqual(0, layout.offsetYPixels);
    }
  }

  TEST_METHOD(AtZoomOneOtherShapesShowMoreAtTheSameScale)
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
      const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(item.windowWidthPixels, item.windowHeightPixels, 1.0f);
      Assert::AreEqual(item.scale, layout.standardScale);
      Assert::IsTrue(layout.viewPixels == item.viewPixels);
      AssertCovers(layout, item.windowWidthPixels, item.windowHeightPixels);
    }
  }

  TEST_METHOD(AnOddWindowOverhangsByLessThanAnArtPixel)
  {
    // 1921 x 1081 at x3: a 641 x 361 view is 1923 x 1083, one pixel over on each side.
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1921, 1081, 1.0f);
    Assert::AreEqual(3, layout.standardScale);
    Assert::IsTrue(layout.viewPixels == Neuron::PixelSize{641, 361});
    Assert::AreEqual(-1, layout.offsetXPixels);
    Assert::AreEqual(-1, layout.offsetYPixels);
  }

  TEST_METHOD(EveryWindowAndZoomIsCovered)
  {
    for (int width = 640; width < 4000; width += 37)
    {
      for (int height = 360; height < 2400; height += 41)
      {
        for (const float zoom : {1.0f, 0.9f, 0.73f, 0.5f, 0.4f, 0.31f, 0.2f, 0.1f})
        {
          AssertCovers(Neuron::ComputeViewLayout(width, height, zoom), width, height);
        }
      }
    }
  }

  TEST_METHOD(ZoomingOutShowsMoreArtPixels)
  {
    // The laptop's display, zoomed out until the whole 48 x 48 field fits: 1.2 window pixels to an art pixel.
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, 0.4f);
    Assert::AreEqual(1.2f, layout.windowPixelsPerArtPixel, 1e-5f);
    Assert::IsTrue(layout.viewPixels == Neuron::PixelSize{1600, 900});
    // Far enough out, an art pixel is smaller than a window pixel.
    const Neuron::ViewLayout distant = Neuron::ComputeViewLayout(1920, 1080, 0.1f);
    Assert::AreEqual(0.3f, distant.windowPixelsPerArtPixel, 1e-5f);
    Assert::IsTrue(distant.viewPixels == Neuron::PixelSize{6400, 3600});
  }

  TEST_METHOD(TheZoomStopsAtTheStandardLevelAndAtTheLargestTexture)
  {
    const Neuron::ViewLayout closer = Neuron::ComputeViewLayout(1920, 1080, 2.0f);
    Assert::AreEqual(1.0f, closer.zoom);
    Assert::IsTrue(closer.viewPixels == Neuron::MIN_VIEW_PIXELS);
    const Neuron::ViewLayout furthest = Neuron::ComputeViewLayout(1920, 1080, 0.001f);
    Assert::IsTrue(furthest.zoom > 0.001f);
    Assert::IsTrue(furthest.viewPixels.widthPixels <= Neuron::MAX_VIEW_SIDE_PIXELS);
    Assert::IsTrue(furthest.viewPixels.heightPixels <= Neuron::MAX_VIEW_SIDE_PIXELS);
    AssertCovers(furthest, 1920, 1080);
  }

  TEST_METHOD(TheStandardScaleIsNeverBelowOne)
  {
    Assert::AreEqual(1, Neuron::StandardScale(100, 100));
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(100, 100, 1.0f);
    Assert::IsTrue(layout.viewPixels == Neuron::PixelSize{100, 100});
  }
};

} // namespace NeuronClientTests
