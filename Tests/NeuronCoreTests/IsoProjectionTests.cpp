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
    // Screen x and y signs for D1 (SW) round to D8 (S), +y down.
    constexpr std::array<std::array<int, 2>, 8> EXPECTED = {{{-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}}};
    for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
    {
      const Neuron::PixelVector projected = Neuron::Project(Neuron::DirectionVector(Neuron::DirectionFromIndex(index)));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][0], Sign(projected.x));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][1], Sign(projected.y));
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
  TEST_METHOD(TurnsTakeTheShortWay)
  {
    Assert::IsTrue(Neuron::TurnToward(Neuron::Direction::D1, Neuron::Direction::D3) == Neuron::Direction::D2);
    Assert::IsTrue(Neuron::TurnToward(Neuron::Direction::D1, Neuron::Direction::D7) == Neuron::Direction::D8);
    Assert::IsTrue(Neuron::TurnToward(Neuron::Direction::D8, Neuron::Direction::D2) == Neuron::Direction::D1);
    Assert::IsTrue(Neuron::TurnToward(Neuron::Direction::D4, Neuron::Direction::D4) == Neuron::Direction::D4);
  }

  TEST_METHOD(ExactReversalsTurnClockwise)
  {
    // D1 -> D5 passes D2, D3 and D4.
    Neuron::Direction facing = Neuron::Direction::D1;
    for (const Neuron::Direction expected : {Neuron::Direction::D2, Neuron::Direction::D3, Neuron::Direction::D4, Neuron::Direction::D5})
    {
      facing = Neuron::TurnToward(facing, Neuron::Direction::D5);
      Assert::IsTrue(facing == expected);
    }
    Assert::IsTrue(Neuron::TurnToward(Neuron::Direction::D6, Neuron::Direction::D2) == Neuron::Direction::D7);
  }

  TEST_METHOD(ScreenStepsNameTheirDirection)
  {
    Assert::IsFalse(Neuron::DirectionFromScreen(0, 0).has_value());
    Assert::IsTrue(Neuron::DirectionFromScreen(-1, 1) == Neuron::Direction::D1);
    Assert::IsTrue(Neuron::DirectionFromScreen(0, -1) == Neuron::Direction::D4);
    Assert::IsTrue(Neuron::DirectionFromScreen(1, 0) == Neuron::Direction::D6);
    Assert::IsTrue(Neuron::DirectionFromScreen(1, 1) == Neuron::Direction::D7);
  }

  TEST_METHOD(NamesFollowTheArt)
  {
    Assert::AreEqual(std::string("Idle_D3"), Neuron::DirectionName("Idle", Neuron::Direction::D3));
    Assert::AreEqual(std::string("Engine_D8_Loop"), Neuron::DirectionName("Engine", Neuron::Direction::D8, "Loop"));
  }
};

} // namespace NeuronCoreTests
