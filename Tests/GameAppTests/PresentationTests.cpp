#include "pch.h"

#include "Camera.h"
#include "LaserArt.h"
#include "FlightTuning.h"
#include "ShipEngineAnimation.h"
#include "Starfield.h"
#include "StationField.h"
#include "FootprintSlice.h"
#include "ViewLayout.h"
#include "ViewZoom.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

using Game::EnginePhase;
using Neuron::Direction;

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
  for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
  {
    const Direction direction = Neuron::DirectionFromIndex(index);
    const int first = index * FRAMES_PER_DIRECTION;
    const auto tag = [&tags](const std::string& _name, int _from, int _to)
    {
      tags += (tags.empty() ? "" : ",") + std::string("{\"name\":\"") + _name + "\",\"from\":" + std::to_string(_from) +
              ",\"to\":" + std::to_string(_to) + ",\"direction\":\"forward\"}";
    };
    tag(Neuron::DirectionName("Idle", direction), first, first);
    tag(Neuron::DirectionName("Engine", direction, "Start"), first + 1, first + START_FRAMES);
    tag(Neuron::DirectionName("Engine", direction, "Loop"), first + 1 + START_FRAMES, first + START_FRAMES + LOOP_FRAMES);
    tag(Neuron::DirectionName("Engine", direction, "Stop"), first + 1 + START_FRAMES + LOOP_FRAMES, first + FRAMES_PER_DIRECTION - 1);
  }
  for (int frame = 0; frame < Neuron::DIRECTION_COUNT * FRAMES_PER_DIRECTION; ++frame)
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
  Neuron::SpriteSheet sheet;
  Game::ShipEngineAnimation animation;

  AnimationFixture()
  {
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(ShipSidecar(), sheet, error));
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

    fixture.animation.Update(Direction::D5, true, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);
    Assert::IsTrue(fixture.animation.Facing() == Direction::D5);
    Assert::AreEqual(250, static_cast<int>(fixture.animation.PhaseElapsedMs()));
    Assert::AreEqual(fixture.FirstFrameOf("Engine_D5_Loop") + 2, fixture.animation.FrameIndex());
  }

  TEST_METHOD(TurningDuringStartGoesToTheNewLoopNotANewStart)
  {
    AnimationFixture fixture;
    fixture.animation.Update(Direction::D1, true, 0);
    fixture.animation.Update(Direction::D1, true, 150);
    fixture.animation.Update(Direction::D5, true, 0);
    Assert::IsTrue(fixture.animation.Phase() == EnginePhase::Loop);
  }

  TEST_METHOD(TurningWhileIdleOrStoppingShowsTheNewIdleOrStart)
  {
    AnimationFixture idle;
    idle.animation.Update(Direction::D9, false, 0);
    Assert::IsTrue(idle.animation.Phase() == EnginePhase::Idle);
    Assert::AreEqual(idle.FirstFrameOf("Idle_D9"), idle.animation.FrameIndex());

    AnimationFixture stopping;
    stopping.animation.Update(Direction::D1, true, 0);
    stopping.animation.Update(Direction::D1, true, 1000);
    stopping.animation.Update(Direction::D1, false, 100);
    Assert::IsTrue(stopping.animation.Phase() == EnginePhase::Stop);
    stopping.animation.Update(Direction::D13, false, 0);
    Assert::IsTrue(stopping.animation.Phase() == EnginePhase::Idle);
    Assert::AreEqual(stopping.FirstFrameOf("Idle_D13"), stopping.animation.FrameIndex());

    AnimationFixture restarting;
    restarting.animation.Update(Direction::D1, true, 0);
    restarting.animation.Update(Direction::D1, true, 1000);
    restarting.animation.Update(Direction::D1, false, 100);
    restarting.animation.Update(Direction::D17, true, 0);
    Assert::IsTrue(restarting.animation.Phase() == EnginePhase::Start);
    Assert::AreEqual(restarting.FirstFrameOf("Engine_D17_Start"), restarting.animation.FrameIndex());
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
    json.replace(json.find("Engine_D25_Loop"), 15, "Engine_D25_Lop_");
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(json, sheet, error));
    Game::ShipEngineAnimation animation;
    Assert::IsFalse(Game::ShipEngineAnimation::Create(sheet, Direction::D1, animation, error));
    Assert::IsTrue(error.find("Engine_D25_Loop") != std::string::npos);
  }
};

TEST_CLASS(FootprintSliceTests)
{
public:
  TEST_METHOD(TheFootprintSliceGivesTheTopCorner)
  {
    // A 2 x 1 footprint: 16 * 3 = 48 px wide, 24 px high, top corner 16 * 1 px in from the left.
    constexpr std::string_view SIDECAR =
      R"({"version":1,"texture":"T.dds","textureFormat":"B8G8R8A8_UNORM","textureWidth":1,"textureHeight":1,"canvasWidth":64,)"
      R"("canvasHeight":64,"cells":[{"x":0,"y":0,"width":1,"height":1}],"frames":[{"cell":0,"offsetX":0,"offsetY":0,"durationMs":100}],)"
      R"("tags":[],"slices":[{"name":"Footprint_2x1","keys":[{"frame":0,"x":8,"y":30,"width":48,"height":24}]}]})";
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
    const std::optional<Game::FootprintSlice> read = Game::ReadFootprint(sheet);
    Assert::IsTrue(read.has_value());
    const Game::FootprintSlice footprint = read.value_or(Game::FootprintSlice{});
    Assert::AreEqual(2, footprint.sizeXTiles);
    Assert::AreEqual(1, footprint.sizeYTiles);
    Assert::IsTrue(footprint.topCornerPixels == Neuron::PixelPoint{24, 30});

    // The footprint's corners, projected from the top corner, land on the slice rectangle's edges.
    const Neuron::PixelPoint top = Neuron::ProjectTile(0, 0) + footprint.topCornerPixels;
    const Neuron::PixelPoint left = Neuron::ProjectTile(0, 1) + footprint.topCornerPixels;
    const Neuron::PixelPoint right = Neuron::ProjectTile(2, 0) + footprint.topCornerPixels;
    const Neuron::PixelPoint bottom = Neuron::ProjectTile(2, 1) + footprint.topCornerPixels;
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
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
    Assert::IsFalse(Game::ReadFootprint(sheet).has_value());
  }
};

TEST_CLASS(LaserArtTests)
{
public:
  TEST_METHOD(CompassPointsUseTheirOwnFlyArt)
  {
    // The art's 8-direction n is the heading D(8n - 7).
    for (int number = 1; number <= Game::LASER_FLY_DIRECTIONS; ++number)
    {
      Assert::AreEqual(number, Game::LaserFlyNumber(Neuron::DirectionFromIndex(8 * (number - 1))));
    }
  }

  TEST_METHOD(InBetweenHeadingsBorrowTheNeighborNearerOnScreen)
  {
    // WSW and WNW sit nearer W on screen than SW or NW; NNW and SSW nearer NW and SW than N and S.
    Assert::AreEqual(2, Game::LaserFlyNumber(Neuron::Direction::D5));  // WSW: W
    Assert::AreEqual(2, Game::LaserFlyNumber(Neuron::Direction::D13)); // WNW: W
    Assert::AreEqual(3, Game::LaserFlyNumber(Neuron::Direction::D21)); // NNW: NW
    Assert::AreEqual(5, Game::LaserFlyNumber(Neuron::Direction::D29)); // NNE: NE
    Assert::AreEqual(6, Game::LaserFlyNumber(Neuron::Direction::D37)); // ENE: E
    Assert::AreEqual(6, Game::LaserFlyNumber(Neuron::Direction::D45)); // ESE: E
    Assert::AreEqual(7, Game::LaserFlyNumber(Neuron::Direction::D53)); // SSE: SE
    Assert::AreEqual(1, Game::LaserFlyNumber(Neuron::Direction::D61)); // SSW: SW
  }
};

TEST_CLASS(CameraTests)
{
public:
  TEST_METHOD(AtRestTheShipIsCentered)
  {
    Game::Camera camera;
    const Neuron::PixelPoint anchor{0, 384};
    Assert::IsTrue(anchor - camera.TopLeftPixels(anchor, Neuron::MIN_VIEW_PIXELS) == Neuron::PixelPoint{320, 180});
    // A larger view is centred the same way: 1920 x 1200 at x3 is 640 x 400.
    Assert::IsTrue(anchor - camera.TopLeftPixels(anchor, {640, 400}) == Neuron::PixelPoint{320, 200});
  }

  TEST_METHOD(AtConstantVelocityTheShipStopsMovingOnScreen)
  {
    // Whatever the ship's sub-pixel position, its screen position is centre minus the rounded lookahead: once the
    // lookahead settles, the ship holds still while the world scrolls.
    Game::Camera camera;
    const Neuron::WorldVector velocity{2.0f, 0.0f};
    for (int frame = 0; frame < 5 * 144; ++frame)
    {
      camera.Update(velocity, 1.0f / 144.0f);
    }
    const auto onScreen = [&camera](int _frame)
    {
      const Neuron::WorldVector world{24.0f + 2.0f * static_cast<float>(_frame) / 144.0f, 24.0f};
      const Neuron::PixelPoint anchor = Neuron::RoundToPixel(Neuron::Project(world));
      return anchor - camera.TopLeftPixels(anchor, Neuron::MIN_VIEW_PIXELS);
    };
    const Neuron::PixelPoint settled = onScreen(0);
    for (int frame = 1; frame < 144; ++frame)
    {
      camera.Update(velocity, 1.0f / 144.0f);
      Assert::IsTrue(onScreen(frame) == settled);
    }
    // Leading the ship: it sits up-left of centre when flying down-right.
    Assert::IsTrue(settled.x < 320 && settled.y < 180);
  }

  TEST_METHOD(TheCameraFollowsTheShipFarPastTheField)
  {
    // Space has no edge, so neither does the camera: a ship far outside the field is still at the centre of the view.
    Game::Camera camera;
    const Neuron::PixelPoint farOut{50000, -50000};
    Assert::IsTrue(farOut - camera.TopLeftPixels(farOut, Neuron::MIN_VIEW_PIXELS) == Neuron::PixelPoint{320, 180});
    Assert::IsTrue(farOut - camera.TopLeftPixels(farOut, {860, 360}) == Neuron::PixelPoint{430, 180});
  }

  TEST_METHOD(AllTheWayOutFromTheCenterTheWholeFieldIsInView)
  {
    Game::Camera camera;
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, Game::FieldZoom({1920, 1080}));
    // The ship is at the field's centre, as it was when it started there: the start is now beside the Starbase, which is
    // not the centre, and a view centred on the ship from there shows less of the far side.
    const Neuron::WorldRect field = Game::FieldWorld();
    const Neuron::PixelPoint ship =
      Neuron::RoundToPixel(Neuron::Project({(field.minX + field.maxX) / 2.0f, (field.minY + field.maxY) / 2.0f}));
    const Neuron::PixelPoint topLeft = camera.TopLeftPixels(ship, layout.viewPixels);
    // The field's corners are at x = +-768, y = 0 and y = 768.
    Assert::IsTrue(topLeft.x <= -768 && topLeft.x + layout.viewPixels.widthPixels >= 768);
    Assert::IsTrue(topLeft.y <= 0 && topLeft.y + layout.viewPixels.heightPixels >= 768);
  }
};

TEST_CLASS(ViewZoomTests)
{
public:
  TEST_METHOD(TheWholeFieldFitsAtTheFurthestZoom)
  {
    // At 16:9 the field's 1536 x 768 pixels and their margin set the width: 1.2 window pixels to an art pixel at
    // 1920 x 1080, which is zoom 0.4 of the standard x3, and the same zoom at every 16:9 size.
    Assert::AreEqual(0.4f, Game::FieldZoom({1920, 1080}), 1e-5f);
    Assert::AreEqual(0.4f, Game::FieldZoom({3840, 2160}), 1e-5f);
    Assert::AreEqual(0.4f, Game::FieldZoom({640, 360}), 1e-5f);
    // 21:9 is held by its height: 1440 / 832 window pixels to an art pixel, against the standard x4.
    Assert::AreEqual(1440.0f / 832.0f / 4.0f, Game::FieldZoom({3440, 1440}), 1e-5f);
  }

  TEST_METHOD(FourNotchesHalveOrDoubleTheZoom)
  {
    Game::ViewZoom zoom;
    zoom.SetFurthest(0.1f);
    zoom.Scroll(-4.0f);
    Assert::AreEqual(0.5f, zoom.Target(), 1e-5f);
    zoom.Scroll(-4.0f);
    Assert::AreEqual(0.25f, zoom.Target(), 1e-5f);
    zoom.Scroll(4.0f);
    Assert::AreEqual(0.5f, zoom.Target(), 1e-5f);
  }

  TEST_METHOD(TheWheelStopsAtTheStandardLevelAndTheFurthest)
  {
    Game::ViewZoom zoom;
    zoom.SetFurthest(0.4f);
    zoom.Scroll(10.0f);
    Assert::AreEqual(1.0f, zoom.Target());
    zoom.Scroll(-100.0f);
    Assert::AreEqual(0.4f, zoom.Target());
  }

  TEST_METHOD(TheZoomEasesThereWithoutOvershooting)
  {
    Game::ViewZoom zoom;
    zoom.SetFurthest(0.4f);
    zoom.Scroll(-4.0f);
    Assert::AreEqual(1.0f, zoom.Current());
    float previous = zoom.Current();
    for (int frame = 0; frame < 60; ++frame)
    {
      zoom.Update(1.0f / 144.0f);
      Assert::IsTrue(zoom.Current() <= previous && zoom.Current() >= zoom.Target());
      previous = zoom.Current();
    }
    // After one smoothing time the gap, measured as a ratio, is down to about a third of what it was.
    Game::ViewZoom timed;
    timed.SetFurthest(0.4f);
    timed.Scroll(-4.0f);
    timed.Update(Game::ZOOM_SMOOTHING_SECONDS);
    Assert::AreEqual(std::exp(-1.0f) * std::log(2.0f), std::log(timed.Current() / timed.Target()), 1e-4f);
    // And it arrives, exactly, rather than creeping forever.
    timed.Update(1.0f);
    Assert::AreEqual(timed.Target(), timed.Current());
  }

  TEST_METHOD(ANewWindowHoldsTheZoomInItsRange)
  {
    Game::ViewZoom zoom;
    zoom.SetFurthest(0.25f);
    zoom.Scroll(-8.0f);
    zoom.Update(1.0f);
    Assert::AreEqual(0.25f, zoom.Current(), 1e-5f);
    zoom.SetFurthest(0.4f);
    Assert::AreEqual(0.4f, zoom.Current());
    Assert::AreEqual(0.4f, zoom.Target());
  }
};

TEST_CLASS(StarfieldTests)
{
public:
  TEST_METHOD(EveryStarIsOnScreenOnceForAnyCamera)
  {
    const Game::Starfield starfield;
    for (const Neuron::PixelPoint camera : {Neuron::PixelPoint{0, 0}, Neuron::PixelPoint{-1001, 377}, Neuron::PixelPoint{12345, -678}})
    {
      const std::vector<Game::VisibleStar> visible = starfield.Visible(camera, Neuron::MIN_VIEW_PIXELS);
      Assert::AreEqual(static_cast<int>(starfield.Stars().size()), static_cast<int>(visible.size()));
      for (const Game::VisibleStar& star : visible)
      {
        Assert::IsTrue(star.screenPixels.x >= 0 && star.screenPixels.x < Neuron::MIN_VIEW_WIDTH_PIXELS);
        Assert::IsTrue(star.screenPixels.y >= 0 && star.screenPixels.y < Neuron::MIN_VIEW_HEIGHT_PIXELS);
      }
    }
  }

  TEST_METHOD(ALargerViewRepeatsTheSkyWithNoGaps)
  {
    // 1280 x 720 is exactly four periods: every star four times, each copy a whole period from the others.
    const Game::Starfield starfield;
    const Neuron::PixelSize view{1280, 720};
    const std::vector<Game::VisibleStar> visible = starfield.Visible({-77, 1234}, view);
    Assert::AreEqual(4 * static_cast<int>(starfield.Stars().size()), static_cast<int>(visible.size()));
    for (const Game::VisibleStar& star : visible)
    {
      Assert::IsTrue(star.screenPixels.x >= 0 && star.screenPixels.x < view.widthPixels);
      Assert::IsTrue(star.screenPixels.y >= 0 && star.screenPixels.y < view.heightPixels);
    }
    // And a view between whole periods still has every part of it covered: more than one copy, fewer than four.
    const std::size_t partial = starfield.Visible({0, 0}, {700, 400}).size();
    Assert::IsTrue(partial > starfield.Stars().size() && partial < 4 * starfield.Stars().size());
  }

  TEST_METHOD(TheNearLayerMovesTwiceAsFastAsTheFar)
  {
    const Game::Starfield starfield;
    const std::vector<Game::VisibleStar> before = starfield.Visible({0, 0}, Neuron::MIN_VIEW_PIXELS);
    const std::vector<Game::VisibleStar> after = starfield.Visible({8, 0}, Neuron::MIN_VIEW_PIXELS);
    for (std::size_t i = 0; i < before.size(); ++i)
    {
      const int movedPixels =
        (before[i].screenPixels.x - after[i].screenPixels.x + Neuron::MIN_VIEW_WIDTH_PIXELS) % Neuron::MIN_VIEW_WIDTH_PIXELS;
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

} // namespace GameAppTests
