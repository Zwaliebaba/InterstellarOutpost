#include "pch.h"

#include "Camera.h"
#include "FlightTuning.h"
#include "ShipEngineAnimation.h"
#include "Starfield.h"
#include "StationField.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameTests
{

namespace
{

using Engine::Direction;
using Game::EnginePhase;

constexpr int IDLE_FRAMES = 1;
constexpr int START_FRAMES = 4;
constexpr int LOOP_FRAMES = 13;
constexpr int STOP_FRAMES = 4;
constexpr int FRAMES_PER_DIRECTION = IDLE_FRAMES + START_FRAMES + LOOP_FRAMES + STOP_FRAMES;
constexpr std::uint64_t FRAME_MS = 100;

/// A ship sidecar shaped like the Frigate's: per direction, Idle (1 frame), Start (4), Loop (13), Stop (4), 100 ms each.
std::string ShipSidecar()
{
  std::string frames;
  std::string tags;
  for (int index = 0; index < Engine::DIRECTION_COUNT; ++index)
  {
    const Direction direction = Engine::DirectionFromIndex(index);
    const int first = index * FRAMES_PER_DIRECTION;
    const auto tag = [&tags](const std::string& _name, int _from, int _to)
    {
      tags += (tags.empty() ? "" : ",") + std::string("{\"name\":\"") + _name + "\",\"from\":" + std::to_string(_from) +
              ",\"to\":" + std::to_string(_to) + ",\"direction\":\"forward\"}";
    };
    tag(Engine::DirectionName("Idle", direction), first, first);
    tag(Engine::DirectionName("Engine", direction, "Start"), first + 1, first + START_FRAMES);
    tag(Engine::DirectionName("Engine", direction, "Loop"), first + 1 + START_FRAMES, first + START_FRAMES + LOOP_FRAMES);
    tag(Engine::DirectionName("Engine", direction, "Stop"), first + 1 + START_FRAMES + LOOP_FRAMES, first + FRAMES_PER_DIRECTION - 1);
  }
  for (int frame = 0; frame < Engine::DIRECTION_COUNT * FRAMES_PER_DIRECTION; ++frame)
  {
    frames +=
      (frame == 0 ? "" : ",") + std::string("{\"cell\":0,\"offsetX\":0,\"offsetY\":0,\"durationMs\":") + std::to_string(FRAME_MS) + "}";
  }
  return R"({"version":1,"texture":"Ship.dds","textureFormat":"B8G8R8A8_UNORM","textureWidth":1,"textureHeight":1,)"
         R"("canvasWidth":64,"canvasHeight":64,"cells":[{"x":0,"y":0,"width":1,"height":1}],"frames":[)" +
         frames + "],\"tags\":[" + tags + "],\"slices\":[]}";
}

struct AnimationFixture
{
  Engine::SpriteSheet sheet;
  Game::ShipEngineAnimation animation;

  AnimationFixture()
  {
    std::string error;
    Assert::IsTrue(Engine::SpriteSheet::Parse(ShipSidecar(), sheet, error));
    Assert::IsTrue(Game::ShipEngineAnimation::Create(sheet, Direction::D1, animation, error));
  }

  [[nodiscard]] std::uint32_t FirstFrameOf(const std::string& _tag) const
  {
    return sheet.FindTag(_tag)->firstFrame;
  }
};

} // namespace

TEST_CLASS(ShipEngineAnimationTests)
{
public:
  TEST_METHOD(IdleIsAStill)
  {
    AnimationFixture fixture;
    fixture.animation.Update(Direction::D1, false, 5000);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Idle);
    Assert::AreEqual(fixture.FirstFrameOf("Idle_D1"), fixture.animation.FrameIndex());
  }

  TEST_METHOD(StartRunsIntoLoopThenStopIntoIdle)
  {
    AnimationFixture fixture;
    fixture.animation.Update(Direction::D1, true, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Start);
    Assert::AreEqual(fixture.FirstFrameOf("Engine_D1_Start"), fixture.animation.FrameIndex());

    fixture.animation.Update(Direction::D1, true, START_FRAMES * FRAME_MS + 50);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);
    Assert::AreEqual(50, static_cast<int>(fixture.animation.PhaseElapsedMs()));

    fixture.animation.Update(Direction::D1, true, FRAME_MS * LOOP_FRAMES * 10);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);

    fixture.animation.Update(Direction::D1, false, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Stop);
    Assert::AreEqual(fixture.FirstFrameOf("Engine_D1_Stop"), fixture.animation.FrameIndex());

    fixture.animation.Update(Direction::D1, false, STOP_FRAMES * FRAME_MS);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Idle);
  }

  TEST_METHOD(TurningWhileRunningKeepsTheLoopGoing)
  {
    AnimationFixture fixture;
    fixture.animation.Update(Direction::D1, true, 0);
    fixture.animation.Update(Direction::D1, true, START_FRAMES * FRAME_MS + 250);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);

    fixture.animation.Update(Direction::D2, true, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);
    Assert::IsTrue(fixture.animation.Facing() == Direction::D2);
    Assert::AreEqual(250, static_cast<int>(fixture.animation.PhaseElapsedMs()));
    Assert::AreEqual(fixture.FirstFrameOf("Engine_D2_Loop") + 2, fixture.animation.FrameIndex());
  }

  TEST_METHOD(TurningDuringStartGoesToTheNewLoopNotANewStart)
  {
    AnimationFixture fixture;
    fixture.animation.Update(Direction::D1, true, 0);
    fixture.animation.Update(Direction::D1, true, 150);
    fixture.animation.Update(Direction::D2, true, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);
  }

  TEST_METHOD(TurningWhileIdleOrStoppingShowsTheNewIdleOrStart)
  {
    AnimationFixture idle;
    idle.animation.Update(Direction::D3, false, 0);
    Assert::IsTrue(idle.animation.Phase() == EnginePhase::Idle);
    Assert::AreEqual(idle.FirstFrameOf("Idle_D3"), idle.animation.FrameIndex());

    AnimationFixture stopping;
    stopping.animation.Update(Direction::D1, true, 0);
    stopping.animation.Update(Direction::D1, true, 1000);
    stopping.animation.Update(Direction::D1, false, 100);
    Assert::IsTrue(stopping.animation.Phase() == EnginePhase::Stop);
    stopping.animation.Update(Direction::D4, false, 0);
    Assert::IsTrue(stopping.animation.Phase() == EnginePhase::Idle);
    Assert::AreEqual(stopping.FirstFrameOf("Idle_D4"), stopping.animation.FrameIndex());

    AnimationFixture restarting;
    restarting.animation.Update(Direction::D1, true, 0);
    restarting.animation.Update(Direction::D1, true, 1000);
    restarting.animation.Update(Direction::D1, false, 100);
    restarting.animation.Update(Direction::D5, true, 0);
    Assert::IsTrue(restarting.animation.Phase() == EnginePhase::Start);
    Assert::AreEqual(restarting.FirstFrameOf("Engine_D5_Start"), restarting.animation.FrameIndex());
  }

  TEST_METHOD(ThrustReturningDuringStopRestartsStart)
  {
    AnimationFixture fixture;
    fixture.animation.Update(Direction::D1, true, 0);
    fixture.animation.Update(Direction::D1, true, 1000);
    fixture.animation.Update(Direction::D1, false, 150);
    fixture.animation.Update(Direction::D1, true, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Start);
    Assert::AreEqual(fixture.FirstFrameOf("Engine_D1_Start"), fixture.animation.FrameIndex());
  }

  TEST_METHOD(AMissingTagIsNamed)
  {
    std::string json = ShipSidecar();
    json.replace(json.find("Engine_D7_Loop"), 14, "Engine_D7_Lop_");
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Engine::SpriteSheet::Parse(json, sheet, error));
    Game::ShipEngineAnimation animation;
    Assert::IsFalse(Game::ShipEngineAnimation::Create(sheet, Direction::D1, animation, error));
    Assert::IsTrue(error.find("Engine_D7_Loop") != std::string::npos);
  }
};

TEST_CLASS(StationFieldTests)
{
public:
  TEST_METHOD(PlacementsAreInsideTheFieldApartAndClearOfTheShip)
  {
    const Engine::WorldRect field = Game::FieldWorld();
    const Engine::WorldRect ship{Game::SHIP_START_WORLD.x - 1.0f, Game::SHIP_START_WORLD.y - 1.0f, Game::SHIP_START_WORLD.x + 1.0f,
                                 Game::SHIP_START_WORLD.y + 1.0f};
    for (std::size_t i = 0; i < Game::STATION_PLACEMENTS.size(); ++i)
    {
      const Engine::WorldRect footprint = Game::FootprintWorld(Game::STATION_PLACEMENTS[i]);
      Assert::IsTrue(footprint.minX >= field.minX && footprint.maxX <= field.maxX && footprint.minY >= field.minY &&
                     footprint.maxY <= field.maxY);
      Assert::IsFalse(Engine::Overlaps(footprint, ship));
      for (std::size_t j = i + 1; j < Game::STATION_PLACEMENTS.size(); ++j)
      {
        Assert::IsFalse(Engine::Overlaps(footprint, Game::FootprintWorld(Game::STATION_PLACEMENTS[j])));
      }
    }
  }

  TEST_METHOD(EveryFootprintSizeIsExercised)
  {
    bool one = false;
    bool two = false;
    bool five = false;
    for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
    {
      one = one || placement.sizeXTiles == 1;
      two = two || placement.sizeXTiles == 2;
      five = five || placement.sizeXTiles == 5;
    }
    Assert::IsTrue(one && two && five);
  }

  TEST_METHOD(TheFootprintSliceGivesTheTopCorner)
  {
    // A 2 x 1 footprint: 16 * 3 = 48 px wide, 24 px high, top corner 16 * 1 px in from the left.
    constexpr std::string_view SIDECAR =
      R"({"version":1,"texture":"T.dds","textureFormat":"B8G8R8A8_UNORM","textureWidth":1,"textureHeight":1,"canvasWidth":64,)"
      R"("canvasHeight":64,"cells":[{"x":0,"y":0,"width":1,"height":1}],"frames":[{"cell":0,"offsetX":0,"offsetY":0,"durationMs":100}],)"
      R"("tags":[],"slices":[{"name":"Footprint_2x1","keys":[{"frame":0,"x":8,"y":30,"width":48,"height":24}]}]})";
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Engine::SpriteSheet::Parse(SIDECAR, sheet, error));
    const std::optional<Game::FootprintSlice> read = Game::ReadFootprint(sheet);
    Assert::IsTrue(read.has_value());
    const Game::FootprintSlice footprint = read.value_or(Game::FootprintSlice{});
    Assert::AreEqual(2, footprint.sizeXTiles);
    Assert::AreEqual(1, footprint.sizeYTiles);
    Assert::IsTrue(footprint.topCornerPixels == Engine::PixelPoint{24, 30});

    // The footprint's corners, projected from the top corner, land on the slice rectangle's edges.
    const Engine::PixelPoint top = Engine::ProjectTile(0, 0) + footprint.topCornerPixels;
    const Engine::PixelPoint left = Engine::ProjectTile(0, 1) + footprint.topCornerPixels;
    const Engine::PixelPoint right = Engine::ProjectTile(2, 0) + footprint.topCornerPixels;
    const Engine::PixelPoint bottom = Engine::ProjectTile(2, 1) + footprint.topCornerPixels;
    Assert::AreEqual(30, top.y);
    Assert::AreEqual(8, left.x);
    Assert::AreEqual(8 + 48, right.x);
    Assert::AreEqual(30 + 24, bottom.y);
  }

  TEST_METHOD(AMismatchedFootprintIsRejected)
  {
    constexpr std::string_view SIDECAR =
      R"({"version":1,"texture":"T.dds","textureFormat":"B8G8R8A8_UNORM","textureWidth":1,"textureHeight":1,"canvasWidth":64,)"
      R"("canvasHeight":64,"cells":[{"x":0,"y":0,"width":1,"height":1}],"frames":[{"cell":0,"offsetX":0,"offsetY":0,"durationMs":100}],)"
      R"("tags":[],"slices":[{"name":"Footprint_2x2","keys":[{"frame":0,"x":8,"y":30,"width":48,"height":24}]}]})";
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Engine::SpriteSheet::Parse(SIDECAR, sheet, error));
    Assert::IsFalse(Game::ReadFootprint(sheet).has_value());
  }
};

TEST_CLASS(CameraTests)
{
public:
  TEST_METHOD(AtRestTheShipIsCentered)
  {
    Game::Camera camera;
    const Engine::PixelPoint anchor{0, 384};
    Assert::IsTrue(anchor - camera.TopLeftPixels(anchor) == Engine::PixelPoint{320, 180});
  }

  TEST_METHOD(AtConstantVelocityTheShipStopsMovingOnScreen)
  {
    // Whatever the ship's sub-pixel position, its screen position is centre minus the rounded lookahead: once the
    // lookahead settles, the ship holds still while the world scrolls.
    Game::Camera camera;
    const Engine::WorldVector velocity{2.0f, 0.0f};
    for (int frame = 0; frame < 5 * 144; ++frame)
    {
      camera.Update(velocity, 1.0f / 144.0f);
    }
    const auto onScreen = [&camera](int _frame)
    {
      const Engine::WorldVector world{24.0f + 2.0f * static_cast<float>(_frame) / 144.0f, 24.0f};
      const Engine::PixelPoint anchor = Engine::RoundToPixel(Engine::Project(world));
      return anchor - camera.TopLeftPixels(anchor);
    };
    const Engine::PixelPoint settled = onScreen(0);
    for (int frame = 1; frame < 144; ++frame)
    {
      camera.Update(velocity, 1.0f / 144.0f);
      Assert::IsTrue(onScreen(frame) == settled);
    }
    // Leading the ship: it sits up-left of centre when flying down-right.
    Assert::IsTrue(settled.x < 320 && settled.y < 180);
  }

  TEST_METHOD(TheCameraStaysWithinTheFieldAndHalfAScreen)
  {
    Game::Camera camera;
    const Engine::PixelPoint farOut{5000, -5000};
    const Engine::PixelPoint topLeft = camera.TopLeftPixels(farOut);
    Assert::AreEqual(Game::FIELD_SIZE_TILES * 16 - 320, topLeft.x);
    Assert::AreEqual(-180, topLeft.y);
  }
};

TEST_CLASS(StarfieldTests)
{
public:
  TEST_METHOD(EveryStarIsOnScreenOnceForAnyCamera)
  {
    const Game::Starfield starfield;
    for (const Engine::PixelPoint camera : {Engine::PixelPoint{0, 0}, Engine::PixelPoint{-1001, 377}, Engine::PixelPoint{12345, -678}})
    {
      const std::vector<Game::VisibleStar> visible = starfield.Visible(camera);
      Assert::AreEqual(static_cast<int>(starfield.Stars().size()), static_cast<int>(visible.size()));
      for (const Game::VisibleStar& star : visible)
      {
        Assert::IsTrue(star.screenPixels.x >= 0 && star.screenPixels.x < Engine::INTERNAL_WIDTH_PIXELS);
        Assert::IsTrue(star.screenPixels.y >= 0 && star.screenPixels.y < Engine::INTERNAL_HEIGHT_PIXELS);
      }
    }
  }

  TEST_METHOD(TheNearLayerMovesTwiceAsFastAsTheFar)
  {
    const Game::Starfield starfield;
    const std::vector<Game::VisibleStar> before = starfield.Visible({0, 0});
    const std::vector<Game::VisibleStar> after = starfield.Visible({8, 0});
    for (std::size_t i = 0; i < before.size(); ++i)
    {
      const int movedPixels =
        (before[i].screenPixels.x - after[i].screenPixels.x + Engine::INTERNAL_WIDTH_PIXELS) % Engine::INTERNAL_WIDTH_PIXELS;
      Assert::AreEqual(starfield.Stars()[i].layer == 0 ? 2 : 4, movedPixels);
    }
  }

  TEST_METHOD(TheSkyIsTheSameEveryRun)
  {
    const Game::Starfield first;
    const Game::Starfield second;
    Assert::IsTrue(first.Stars().size() == second.Stars().size());
    for (std::size_t i = 0; i < first.Stars().size(); ++i)
    {
      Assert::IsTrue(first.Stars()[i].positionPixels == second.Stars()[i].positionPixels);
    }
  }
};

} // namespace GameTests
