#include "pch.h"

#include "AsteroidBelt.h"
#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "MiningTuning.h"
#include "RockView.h"
#include "SpriteSheet.h"

#include <string>
#include <string_view>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr Game::Rock LARGE_ROCK{4u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 600u, {40.0f, -3.0f}};
constexpr Game::Rock SMALL_ROCK{5u, Game::RockSize::Small, Game::ROCK_ORE_SMALL, 1200u, {32.0f, -1.0f}};

/// The first snapshot a player gets: the whole belt.
[[nodiscard]] Game::SectorSnapshot WholeBelt()
{
  Game::SectorSnapshot snapshot;
  snapshot.rocksEntered = {{LARGE_ROCK}, {SMALL_ROCK}};
  return snapshot;
}

/// A sidecar with one frame, its opaque cell _width by _height at _offsetX, _offsetY on a canvas _canvas pixels square.
[[nodiscard]] std::string OneFrameSidecar(int _canvas, int _offsetX, int _offsetY, int _width, int _height)
{
  return R"({"version":1,"texture":"Rock.dds","textureFormat":"B8G8R8A8_UNORM","textureWidth":64,"textureHeight":64,)"
         R"("canvasWidth":)" +
         std::to_string(_canvas) + R"(,"canvasHeight":)" + std::to_string(_canvas) + R"(,"cells":[{"x":0,"y":0,"width":)" +
         std::to_string(_width) + R"(,"height":)" + std::to_string(_height) + R"(}],"frames":[{"cell":0,"offsetX":)" +
         std::to_string(_offsetX) + R"(,"offsetY":)" + std::to_string(_offsetY) + R"(,"durationMs":100}],"tags":[],"slices":[]})";
}

} // namespace

TEST_CLASS(RockViewTests)
{
public:
  TEST_METHOD(RocksAreDrawnWhereTheirEntryPutsThemAtTheTickDrawn)
  {
    Game::RockView view;
    view.Apply(WholeBelt(), 1300.0);
    Assert::IsTrue(view.TakePuffs().empty()); // rocks that entered do not puff
    const std::vector<Game::DrawnRock> drawn = view.RocksAt(1800.5);
    Assert::AreEqual(std::size_t{2}, drawn.size());
    Assert::AreEqual(LARGE_ROCK.id, drawn[0].id);
    Assert::IsTrue(drawn[0].size == Game::RockSize::Large);
    // The same expression as the server's, between ticks too.
    const Neuron::WorldVector expected = Game::RockPositionWorld(LARGE_ROCK, 1800.5);
    Assert::AreEqual(expected.x, drawn[0].positionWorld.x);
    Assert::AreEqual(expected.y, drawn[0].positionWorld.y);
    Assert::AreEqual(40.0f + 1200.5f * Game::BELT_DRIFT_TILES_PER_SECOND * Game::TICK_SECONDS, drawn[0].positionWorld.x, 1.0e-4f);
    // Sorted for drawing by the square round its circle.
    Assert::AreEqual(expected.x - Game::ROCK_RADIUS_LARGE_TILES, drawn[0].footprintWorld.minX);
    Assert::AreEqual(expected.y + Game::ROCK_RADIUS_LARGE_TILES, drawn[0].footprintWorld.maxY);
    Assert::AreEqual(SMALL_ROCK.id, drawn[1].id);
    Assert::AreEqual(SMALL_ROCK.entryWorld.x + Game::ROCK_RADIUS_SMALL_TILES, view.RocksAt(1200.0)[1].footprintWorld.maxX);
  }

  TEST_METHOD(ARockThatShrinksOrGoesPuffsWhereItIsDrawn)
  {
    Game::RockView view;
    view.Apply(WholeBelt(), 1300.0);

    Game::SectorSnapshot mined;
    mined.rocksChanged = {{LARGE_ROCK.id, Game::RockSize::Medium, 150}};
    mined.rocksGone = {{SMALL_ROCK.id}};
    view.Apply(mined, 2400.0);
    const std::vector<Neuron::WorldVector> puffs = view.TakePuffs();
    Assert::AreEqual(std::size_t{2}, puffs.size());
    Assert::AreEqual(Game::RockPositionWorld(LARGE_ROCK, 2400.0).x, puffs[0].x);
    Assert::AreEqual(Game::RockPositionWorld(SMALL_ROCK, 2400.0).x, puffs[1].x); // where it was, though it is gone now
    Assert::IsTrue(view.TakePuffs().empty());

    Assert::AreEqual(std::size_t{1}, view.Rocks().size());
    Assert::IsTrue(view.RocksAt(2400.0)[0].size == Game::RockSize::Medium);
    Assert::AreEqual(150, view.Rocks()[0].oreLeft);
  }

  TEST_METHOD(ARockThatEntersAndGoesInOneSnapshotPuffsWhereItEntered)
  {
    Game::RockView view;
    Game::SectorSnapshot snapshot;
    snapshot.rocksEntered = {{SMALL_ROCK}};
    snapshot.rocksGone = {{SMALL_ROCK.id}, {99u}}; // and a rock the client never knew: nothing to show
    view.Apply(snapshot, 1300.0);
    const std::vector<Neuron::WorldVector> puffs = view.TakePuffs();
    Assert::AreEqual(std::size_t{1}, puffs.size());
    Assert::AreEqual(Game::RockPositionWorld(SMALL_ROCK, 1300.0).x, puffs[0].x);
    Assert::IsTrue(view.Rocks().empty());
  }

  TEST_METHOD(TheWholeBeltSentAgainIsNotDrawnTwice)
  {
    Game::RockView view;
    view.Apply(WholeBelt(), 1300.0);
    view.Apply(WholeBelt(), 1400.0);
    Assert::AreEqual(std::size_t{2}, view.RocksAt(1400.0).size());
  }

  TEST_METHOD(ARockSpriteSitsOnTheMiddleOfItsOpaquePixels)
  {
    // Asteroid-Large as baked: a 57 x 54 cell at (6, 5) on a 64 x 64 canvas.
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(OneFrameSidecar(64, 6, 5, 57, 54), sheet, error));
    const Neuron::PixelPoint anchor = Game::RockAnchorPixels(sheet);
    Assert::AreEqual(6 + 28, anchor.x);
    Assert::AreEqual(5 + 27, anchor.y);
  }

  TEST_METHOD(EachSizeHasItsSprite)
  {
    Assert::IsTrue(Game::RockSpritePath(Game::RockSize::Large) == std::string_view("Environment/Asteroid-Large"));
    Assert::IsTrue(Game::RockSpritePath(Game::RockSize::Medium) == std::string_view("Environment/Asteroid-Medium"));
    Assert::IsTrue(Game::RockSpritePath(Game::RockSize::Small) == std::string_view("Environment/Asteroid-Small"));
  }
};

} // namespace GameAppTests
