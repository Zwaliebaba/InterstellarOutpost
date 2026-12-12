#include "pch.h"

#include "Direction.h"
#include "IsoProjection.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EngineTests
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
    for (int index = 0; index < Engine::DIRECTION_COUNT; ++index)
    {
      const Engine::PixelVector projected = Engine::Project(Engine::DirectionVector(Engine::DirectionFromIndex(index)));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][0], Sign(projected.x));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][1], Sign(projected.y));
    }
  }

  TEST_METHOD(EachDirectionIsAUnitVectorOneStepClockwiseFromThePrevious)
  {
    for (int index = 0; index < Engine::DIRECTION_COUNT; ++index)
    {
      const Engine::WorldVector vector = Engine::DirectionVector(Engine::DirectionFromIndex(index));
      Assert::AreEqual(1.0f, Engine::Length(vector), 1.0e-5f);

      // On screen, with +y down, a positive cross product means the next direction is clockwise of this one.
      const Engine::PixelVector here = Engine::Project(vector);
      const Engine::PixelVector next = Engine::Project(Engine::DirectionVector(Engine::DirectionFromIndex(index + 1)));
      Assert::IsTrue(here.x * next.y - here.y * next.x > 0.0f);
    }
  }

  TEST_METHOD(TileCornersProjectToWholePixels)
  {
    const Engine::PixelPoint corner = Engine::ProjectTile(3, 1);
    Assert::AreEqual(32, corner.x);
    Assert::AreEqual(32, corner.y);
    const Engine::PixelVector projected = Engine::Project({3.0f, 1.0f});
    Assert::AreEqual(32.0f, projected.x);
    Assert::AreEqual(32.0f, projected.y);
  }

  TEST_METHOD(UnprojectInvertsProject)
  {
    const Engine::WorldVector world{12.25f, -3.5f};
    const Engine::WorldVector back = Engine::Unproject(Engine::Project(world));
    Assert::AreEqual(world.x, back.x, 1.0e-5f);
    Assert::AreEqual(world.y, back.y, 1.0e-5f);
  }

  TEST_METHOD(RoundingTakesHalvesUp)
  {
    Assert::IsTrue(Engine::RoundToPixel({0.5f, -0.5f}) == Engine::PixelPoint{1, 0});
    Assert::IsTrue(Engine::RoundToPixel({1.49f, -1.51f}) == Engine::PixelPoint{1, -2});
  }

  TEST_METHOD(WorldRectanglesThatOnlyTouchDoNotOverlap)
  {
    Assert::IsFalse(Engine::Overlaps(Engine::WorldRect{0, 0, 1, 1}, Engine::WorldRect{1, 0, 2, 1}));
    Assert::IsTrue(Engine::Overlaps(Engine::WorldRect{0, 0, 1, 1}, Engine::WorldRect{0.5f, 0.5f, 2, 2}));
  }
};

TEST_CLASS(DirectionTests)
{
public:
  TEST_METHOD(TurnsTakeTheShortWay)
  {
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D1, Engine::Direction::D3) == Engine::Direction::D2);
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D1, Engine::Direction::D13) == Engine::Direction::D16);
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D16, Engine::Direction::D2) == Engine::Direction::D1);
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D7, Engine::Direction::D7) == Engine::Direction::D7);
  }

  TEST_METHOD(ExactReversalsTurnClockwise)
  {
    // D1 -> D9 passes D2 to D8.
    Engine::Direction facing = Engine::Direction::D1;
    for (int number = 2; number <= 9; ++number)
    {
      facing = Engine::TurnToward(facing, Engine::Direction::D9);
      Assert::AreEqual(number, Engine::DirectionNumber(facing));
    }
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D12, Engine::Direction::D4) == Engine::Direction::D13);
  }

  TEST_METHOD(ScreenStepsNameTheirDirection)
  {
    Assert::IsFalse(Engine::DirectionFromScreen(0, 0).has_value());
    Assert::IsTrue(Engine::DirectionFromScreen(-1, 1) == Engine::Direction::D1);
    Assert::IsTrue(Engine::DirectionFromScreen(0, -1) == Engine::Direction::D7);
    Assert::IsTrue(Engine::DirectionFromScreen(1, 0) == Engine::Direction::D11);
    Assert::IsTrue(Engine::DirectionFromScreen(1, 1) == Engine::Direction::D13);
  }

  TEST_METHOD(NamesFollowTheArt)
  {
    Assert::AreEqual(std::string("Idle_D3"), Engine::DirectionName("Idle", Engine::Direction::D3));
    Assert::AreEqual(std::string("Engine_D8_Loop"), Engine::DirectionName("Engine", Engine::Direction::D8, "Loop"));
    Assert::AreEqual(std::string("Pivot_D16"), Engine::DirectionName("Pivot", Engine::Direction::D16));
  }
};

} // namespace EngineTests
