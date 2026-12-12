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
    // Screen x and y signs for D1 (SW) round to D8 (S), +y down.
    constexpr std::array<std::array<int, 2>, 8> EXPECTED = {{{-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}}};
    for (int index = 0; index < Engine::DIRECTION_COUNT; ++index)
    {
      const Engine::PixelVector projected = Engine::Project(Engine::DirectionVector(Engine::DirectionFromIndex(index)));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][0], Sign(projected.x));
      Assert::AreEqual(EXPECTED[static_cast<std::size_t>(index)][1], Sign(projected.y));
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
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D1, Engine::Direction::D7) == Engine::Direction::D8);
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D8, Engine::Direction::D2) == Engine::Direction::D1);
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D4, Engine::Direction::D4) == Engine::Direction::D4);
  }

  TEST_METHOD(ExactReversalsTurnClockwise)
  {
    // D1 -> D5 passes D2, D3 and D4.
    Engine::Direction facing = Engine::Direction::D1;
    for (const Engine::Direction expected : {Engine::Direction::D2, Engine::Direction::D3, Engine::Direction::D4, Engine::Direction::D5})
    {
      facing = Engine::TurnToward(facing, Engine::Direction::D5);
      Assert::IsTrue(facing == expected);
    }
    Assert::IsTrue(Engine::TurnToward(Engine::Direction::D6, Engine::Direction::D2) == Engine::Direction::D7);
  }

  TEST_METHOD(ScreenStepsNameTheirDirection)
  {
    Assert::IsFalse(Engine::DirectionFromScreen(0, 0).has_value());
    Assert::IsTrue(Engine::DirectionFromScreen(-1, 1) == Engine::Direction::D1);
    Assert::IsTrue(Engine::DirectionFromScreen(0, -1) == Engine::Direction::D4);
    Assert::IsTrue(Engine::DirectionFromScreen(1, 0) == Engine::Direction::D6);
    Assert::IsTrue(Engine::DirectionFromScreen(1, 1) == Engine::Direction::D7);
  }

  TEST_METHOD(NamesFollowTheArt)
  {
    Assert::AreEqual(std::string("Idle_D3"), Engine::DirectionName("Idle", Engine::Direction::D3));
    Assert::AreEqual(std::string("Engine_D8_Loop"), Engine::DirectionName("Engine", Engine::Direction::D8, "Loop"));
  }
};

} // namespace EngineTests
