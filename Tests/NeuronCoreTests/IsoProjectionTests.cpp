#include "pch.h"

#include "Direction.h"
#include "IsoProjection.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

int Sign(float _value)
{
  constexpr float TOLERANCE = 1.0e-4f;
  return _value > TOLERANCE ? 1 : (_value < -TOLERANCE ? -1 : 0);
}

} // namespace

TEST_CLASS(IsoProjectionTests)
{
public:
  TEST_METHOD(EachDirectionProjectsOntoItsScreenDirection)
  {
    // Screen x and y signs for D1 (SW) round to D16 (SSW), +y down.
    constexpr std::array<std::array<int, 2>, 16> EXPECTED = {{{-1, 1},
                                                              {-1, 1},
                                                              {-1, 0},
                                                              {-1, -1},
                                                              {-1, -1},
                                                              {-1, -1},
                                                              {0, -1},
                                                              {1, -1},
                                                              {1, -1},
                                                              {1, -1},
                                                              {1, 0},
                                                              {1, 1},
                                                              {1, 1},
                                                              {1, 1},
                                                              {0, 1},
                                                              {-1, 1}}};
    for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
    {
      const Neuron::PixelVector projected = Neuron::Project(Neuron::DirectionVector(Neuron::DirectionFromIndex(index)));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][0], Sign(projected.x));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][1], Sign(projected.y));
    }
  }

  TEST_METHOD(EachDirectionIsAUnitVectorOneStepClockwiseFromThePrevious)
  {
    for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
    {
      const Neuron::WorldVector vector = Neuron::DirectionVector(Neuron::DirectionFromIndex(index));
      Assert::AreEqual(1.0f, Neuron::Length(vector), 1.0e-5f);

      // On screen, with +y down, a positive cross product means the next direction is clockwise of this one.
      const Neuron::PixelVector here = Neuron::Project(vector);
      const Neuron::PixelVector next = Neuron::Project(Neuron::DirectionVector(Neuron::DirectionFromIndex(index + 1)));
      Assert::IsTrue(here.x * next.y - here.y * next.x > 0.0f);
    }
  }

  TEST_METHOD(TileCornersProjectToWholePixels)
  {
    const Neuron::PixelPoint corner = Neuron::ProjectTile(3, 1);
    Assert::AreEqual(32, corner.x);
    Assert::AreEqual(32, corner.y);
    const Neuron::PixelVector projected = Neuron::Project({3.0f, 1.0f});
    Assert::AreEqual(32.0f, projected.x);
    Assert::AreEqual(32.0f, projected.y);
  }

  TEST_METHOD(UnprojectInvertsProject)
  {
    const Neuron::WorldVector world{12.25f, -3.5f};
    const Neuron::WorldVector back = Neuron::Unproject(Neuron::Project(world));
    Assert::AreEqual(world.x, back.x, 1.0e-5f);
    Assert::AreEqual(world.y, back.y, 1.0e-5f);
  }

  TEST_METHOD(RoundingTakesHalvesUp)
  {
    Assert::IsTrue(Neuron::RoundToPixel({0.5f, -0.5f}) == Neuron::PixelPoint{1, 0});
    Assert::IsTrue(Neuron::RoundToPixel({1.49f, -1.51f}) == Neuron::PixelPoint{1, -2});
  }

  TEST_METHOD(WorldRectanglesThatOnlyTouchDoNotOverlap)
  {
    Assert::IsFalse(Neuron::Overlaps(Neuron::WorldRect{0, 0, 1, 1}, Neuron::WorldRect{1, 0, 2, 1}));
    Assert::IsTrue(Neuron::Overlaps(Neuron::WorldRect{0, 0, 1, 1}, Neuron::WorldRect{0.5f, 0.5f, 2, 2}));
  }
};

TEST_CLASS(DirectionTests)
{
public:
  TEST_METHOD(IndicesWrapRoundTheCircle)
  {
    // A turn is an index step: left from D1 is D16, right from D16 is D1.
    Assert::IsTrue(Neuron::DirectionFromIndex(Neuron::DirectionIndex(Neuron::Direction::D1) - 1) == Neuron::Direction::D16);
    Assert::IsTrue(Neuron::DirectionFromIndex(Neuron::DirectionIndex(Neuron::Direction::D16) + 1) == Neuron::Direction::D1);
    Assert::IsTrue(Neuron::DirectionFromIndex(Neuron::DirectionIndex(Neuron::Direction::D4) + 1) == Neuron::Direction::D5);
  }

  TEST_METHOD(NamesFollowTheArt)
  {
    Assert::AreEqual(std::string("Idle_D3"), Neuron::DirectionName("Idle", Neuron::Direction::D3));
    Assert::AreEqual(std::string("Engine_D8_Loop"), Neuron::DirectionName("Engine", Neuron::Direction::D8, "Loop"));
    Assert::AreEqual(std::string("Pivot_D16"), Neuron::DirectionName("Pivot", Neuron::Direction::D16));
  }
};

} // namespace NeuronCoreTests
