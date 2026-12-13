#include "pch.h"

#include "AsteroidBelt.h"
#include "FactionColors.h"
#include "FlightProtocol.h"
#include "FlightTuning.h"
#include "HullBox.h"
#include "MiningTuning.h"
#include "OverlayBatch.h"
#include "ShotDiagnostics.h"
#include "ViewLayout.h"

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

using Cell = std::pair<int, int>; // column, row

constexpr Game::EntityId OWN_SHIP = 7;
constexpr Game::EntityId EARLIER_OWN_SHIP = 3; // a ship the player flew before this one
constexpr Game::EntityId DRONE = 40;

/// The camera's top-left corner that puts _centerWorld in the middle of _layout's view.
[[nodiscard]] Neuron::PixelPoint CameraOn(const Neuron::ViewLayout& _layout, Neuron::WorldVector _centerWorld)
{
  return Neuron::RoundToPixel(Neuron::Project(_centerWorld)) -
         Neuron::PixelPoint{_layout.viewPixels.widthPixels / 2, _layout.viewPixels.heightPixels / 2};
}

/// The cells _runsPixels cover, each run checked to lie on _grid.
[[nodiscard]] std::set<Cell> CellsOf(const Game::OutlineGrid& _grid, const std::vector<Neuron::PixelRect>& _runsPixels)
{
  std::set<Cell> cells;
  for (const Neuron::PixelRect& run : _runsPixels)
  {
    Assert::AreEqual(_grid.cellPixels, run.height);
    Assert::AreEqual(0, run.width % _grid.cellPixels);
    Assert::AreEqual(0, (run.x - _grid.originPixels.x) % _grid.cellPixels);
    Assert::AreEqual(0, (run.y - _grid.originPixels.y) % _grid.cellPixels);
    const int row = (run.y - _grid.originPixels.y) / _grid.cellPixels;
    const int firstColumn = (run.x - _grid.originPixels.x) / _grid.cellPixels;
    for (int column = firstColumn; column < firstColumn + run.width / _grid.cellPixels; ++column)
    {
      Assert::IsTrue(cells.insert({column, row}).second); // no two runs cover one cell
    }
  }
  return cells;
}

/// The outline worked out the slow way: every cell of the window whose centre, taken back into the world, is _inside, and has
/// a neighbour left, right, above or below that is not.
[[nodiscard]] std::set<Cell> SlowOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraPixels,
                                         const std::function<bool(Neuron::WorldVector)>& _inside)
{
  const Game::OutlineGrid grid = Game::OutlineGridFor(_layout);
  const auto insideCell = [&](int _column, int _row)
  {
    const Neuron::PixelVector centerPixels{static_cast<float>(grid.originPixels.x) + (static_cast<float>(_column) + 0.5f) * grid.cellPixels,
                                           static_cast<float>(grid.originPixels.y) + (static_cast<float>(_row) + 0.5f) * grid.cellPixels};
    return _inside(Neuron::WindowToWorld(_layout, _cameraPixels, centerPixels));
  };
  std::set<Cell> cells;
  for (int row = 0; row < grid.rows; ++row)
  {
    for (int column = 0; column < grid.columns; ++column)
    {
      if (insideCell(column, row) &&
          (!insideCell(column - 1, row) || !insideCell(column + 1, row) || !insideCell(column, row - 1) || !insideCell(column, row + 1)))
      {
        cells.insert({column, row});
      }
    }
  }
  return cells;
}

[[nodiscard]] Game::SectorSnapshot Snapshot(std::uint32_t _tick)
{
  Game::SectorSnapshot snapshot;
  snapshot.tick = _tick;
  snapshot.ownShipId = OWN_SHIP;
  return snapshot;
}

[[nodiscard]] Game::ShotFired Fired(std::uint32_t _shotId, Game::EntityId _shooterId, std::uint32_t _tick)
{
  Game::ShotFired fired;
  fired.tick = _tick;
  fired.shotId = _shotId;
  fired.shooterId = _shooterId;
  return fired;
}

[[nodiscard]] Game::ShotEnded Ended(std::uint32_t _shotId, Game::ShotEndReason _reason, Neuron::WorldVector _positionWorld)
{
  Game::ShotEnded ended;
  ended.shotId = _shotId;
  ended.reason = _reason;
  ended.positionWorld = _positionWorld;
  return ended;
}

/// VGA's default 256 colours, mode 13h, each as 0xRRGGBB: the 16 EGA colours, a 16-step grey ramp, then nine ramps of 24 hues
/// (three brightnesses, each saturated, half and a quarter); the 8 black entries at the end are left out. A 6-bit DAC level v
/// is v * 255 / 63, rounded.
[[nodiscard]] std::vector<std::uint32_t> VgaDefaultPalette()
{
  struct Dac
  {
    int r;
    int g;
    int b;
  };
  std::vector<Dac> dac = {{0, 0, 0},    {0, 0, 42},   {0, 42, 0},   {0, 42, 42},  {42, 0, 0},   {42, 0, 42},  {42, 21, 0},  {42, 42, 42},
                          {21, 21, 21}, {21, 21, 63}, {21, 63, 21}, {21, 63, 63}, {63, 21, 21}, {63, 21, 63}, {63, 63, 21}, {63, 63, 63}};
  for (const int v : {0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63})
  {
    dac.push_back({v, v, v});
  }
  const std::array<std::array<int, 5>, 9> ramps = {{{0, 16, 31, 47, 63},
                                                    {31, 39, 47, 55, 63},
                                                    {45, 49, 54, 58, 63},
                                                    {0, 7, 14, 21, 28},
                                                    {14, 17, 21, 24, 28},
                                                    {20, 22, 24, 26, 28},
                                                    {0, 4, 8, 12, 16},
                                                    {8, 10, 12, 14, 16},
                                                    {11, 12, 13, 15, 16}}};
  for (const auto& [a, b, c, d, e] : ramps)
  {
    for (const Dac hue : std::initializer_list<Dac>{{a, a, e}, {b, a, e}, {c, a, e}, {d, a, e}, {e, a, e}, {e, a, d}, {e, a, c}, {e, a, b},
                                                    {e, a, a}, {e, b, a}, {e, c, a}, {e, d, a}, {e, e, a}, {d, e, a}, {c, e, a}, {b, e, a},
                                                    {a, e, a}, {a, e, b}, {a, e, c}, {a, e, d}, {a, e, e}, {a, d, e}, {a, c, e}, {a, b, e}})
    {
      dac.push_back(hue);
    }
  }
  const auto level = [](int _dac) { return static_cast<std::uint32_t>(std::lround(_dac * 255.0 / 63.0)); };
  std::vector<std::uint32_t> colors;
  colors.reserve(dac.size());
  for (const Dac& entry : dac)
  {
    colors.push_back(level(entry.r) << 16 | level(entry.g) << 8 | level(entry.b));
  }
  return colors;
}

} // namespace

TEST_CLASS(ShotDiagnosticsTests)
{
public:
  TEST_METHOD(TheGridIsAnArtPixelAtTheStandardLevelAndCoversTheWindow)
  {
    for (const auto& [width, height, zoom] : {std::tuple{1920, 1080, 1.0f}, std::tuple{1366, 768, 1.0f}, std::tuple{1366, 768, 0.37f}})
    {
      const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(width, height, zoom);
      const Game::OutlineGrid grid = Game::OutlineGridFor(layout);
      Assert::AreEqual(std::max(1, static_cast<int>(layout.windowPixelsPerArtPixel)), grid.cellPixels);
      Assert::IsTrue(grid.originPixels.x <= 0 && grid.originPixels.x > -grid.cellPixels);
      Assert::IsTrue(grid.originPixels.y <= 0 && grid.originPixels.y > -grid.cellPixels);
      Assert::AreEqual(0, (layout.offsetXPixels - grid.originPixels.x) % grid.cellPixels);
      Assert::AreEqual(0, (layout.offsetYPixels - grid.originPixels.y) % grid.cellPixels);
      Assert::IsTrue(grid.originPixels.x + grid.columns * grid.cellPixels >= width);
      Assert::IsTrue(grid.originPixels.y + grid.rows * grid.cellPixels >= height);
    }
  }

  TEST_METHOD(AShipsSquareIsOutlinedAlongTheEdgeOfItsDiamond)
  {
    const Neuron::WorldRect boundsWorld{20.37f, 30.21f, 21.37f, 31.21f}; // a 1 x 1 tile square, as a ship's
    const auto inside = [&boundsWorld](Neuron::WorldVector _world) {
      return _world.x >= boundsWorld.minX && _world.x <= boundsWorld.maxX && _world.y >= boundsWorld.minY && _world.y <= boundsWorld.maxY;
    };
    for (const float zoom : {1.0f, 0.73f, 0.41f})
    {
      const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, zoom);
      const Neuron::PixelPoint cameraPixels = CameraOn(layout, {20.0f, 30.0f});
      std::vector<Neuron::PixelRect> runsPixels;
      Game::AppendSquareOutline(layout, cameraPixels, boundsWorld, runsPixels);
      const std::set<Cell> cells = CellsOf(Game::OutlineGridFor(layout), runsPixels);
      Assert::IsFalse(cells.empty());
      Assert::IsTrue(cells == SlowOutline(layout, cameraPixels, inside));
    }
  }

  TEST_METHOD(AHullBoxIsOutlinedAlongTheEdgeOfTheQuadItProjectsTo)
  {
    // A Destroyer's hull box at facings along a world axis, between the axes, and in between the compass winds.
    for (const Neuron::Direction facing : {Neuron::Direction::D1, Neuron::Direction::D9, Neuron::Direction::D3, Neuron::Direction::D44})
    {
      const Game::HullPose pose{{20.37f, 30.21f}, facing};
      const Game::HullBox box = Game::DESTROYER_HULL_BOX;
      const Neuron::WorldVector along = Neuron::DirectionVector(facing);
      const auto inside = [&pose, &box, along](Neuron::WorldVector _world)
      {
        const Neuron::WorldVector offset = _world - pose.positionWorld;
        const float alongTiles = offset.x * along.x + offset.y * along.y;
        const float acrossTiles = offset.y * along.x - offset.x * along.y;
        return alongTiles >= -box.backTiles && alongTiles <= box.frontTiles && std::abs(acrossTiles) <= box.halfWidthTiles;
      };
      for (const float zoom : {1.0f, 0.73f, 0.41f})
      {
        const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, zoom);
        const Neuron::PixelPoint cameraPixels = CameraOn(layout, {20.0f, 30.0f});
        std::vector<Neuron::PixelRect> runsPixels;
        Game::AppendQuadOutline(layout, cameraPixels, Game::HullCornersWorld(pose, box), runsPixels);
        const std::set<Cell> cells = CellsOf(Game::OutlineGridFor(layout), runsPixels);
        Assert::IsFalse(cells.empty());
        Assert::IsTrue(cells == SlowOutline(layout, cameraPixels, inside));
      }
    }
  }

  TEST_METHOD(ASquaresOutlineIsTheQuadOfItsCorners)
  {
    const Neuron::WorldRect boundsWorld{20.37f, 30.21f, 21.37f, 31.21f};
    const std::array<Neuron::WorldVector, 4> cornersWorld = Game::RectCornersWorld(boundsWorld);
    Assert::AreEqual(boundsWorld.minX, cornersWorld[0].x);
    Assert::AreEqual(boundsWorld.maxX, cornersWorld[1].x);
    Assert::AreEqual(boundsWorld.maxY, cornersWorld[2].y);
    Assert::AreEqual(boundsWorld.minX, cornersWorld[3].x);
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, 0.73f);
    const Neuron::PixelPoint cameraPixels = CameraOn(layout, {20.0f, 30.0f});
    std::vector<Neuron::PixelRect> squareRuns;
    Game::AppendSquareOutline(layout, cameraPixels, boundsWorld, squareRuns);
    std::vector<Neuron::PixelRect> quadRuns;
    Game::AppendQuadOutline(layout, cameraPixels, cornersWorld, quadRuns);
    const Game::OutlineGrid grid = Game::OutlineGridFor(layout);
    Assert::IsTrue(CellsOf(grid, squareRuns) == CellsOf(grid, quadRuns));
  }

  TEST_METHOD(ARocksCircleIsOutlinedAlongTheEdgeOfItsEllipse)
  {
    const Game::HitCircle circle{{41.63f, -2.29f}, Game::ROCK_RADIUS_LARGE_TILES};
    const auto inside = [&circle](Neuron::WorldVector _world) { return Neuron::Length(_world - circle.centerWorld) <= circle.radiusTiles; };
    for (const float zoom : {1.0f, 0.73f, 0.41f})
    {
      const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, zoom);
      const Neuron::PixelPoint cameraPixels = CameraOn(layout, {41.0f, -2.0f});
      std::vector<Neuron::PixelRect> runsPixels;
      Game::AppendCircleOutline(layout, cameraPixels, circle, runsPixels);
      const std::set<Cell> cells = CellsOf(Game::OutlineGridFor(layout), runsPixels);
      Assert::IsFalse(cells.empty());
      Assert::IsTrue(cells == SlowOutline(layout, cameraPixels, inside));
    }
  }

  TEST_METHOD(AnOutlineIsClippedToTheWindowAndNothingOffIt)
  {
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1280, 720, 1.0f);
    // The camera's top-left corner on the circle's centre: three quarters of it are off the window.
    const Game::HitCircle circle{{10.4f, 5.3f}, 2.0f};
    const Neuron::PixelPoint cameraPixels = Neuron::RoundToPixel(Neuron::Project(circle.centerWorld));
    std::vector<Neuron::PixelRect> runsPixels;
    Game::AppendCircleOutline(layout, cameraPixels, circle, runsPixels);
    Assert::IsFalse(runsPixels.empty());
    const auto inside = [&circle](Neuron::WorldVector _world) { return Neuron::Length(_world - circle.centerWorld) <= circle.radiusTiles; };
    Assert::IsTrue(CellsOf(Game::OutlineGridFor(layout), runsPixels) == SlowOutline(layout, cameraPixels, inside));

    // Far off the window, nothing.
    runsPixels.clear();
    Game::AppendCircleOutline(layout, cameraPixels, {{90.0f, 90.0f}, 2.0f}, runsPixels);
    Game::AppendSquareOutline(layout, cameraPixels, {-60.0f, 40.0f, -59.0f, 41.0f}, runsPixels);
    Assert::IsTrue(runsPixels.empty());
  }

  TEST_METHOD(OwnShotsAreCountedByHowTheyEnded)
  {
    Game::ShotDiagnostics diagnostics;
    diagnostics.Toggle();
    Assert::IsTrue(diagnostics.Shown());
    const std::vector<Game::EntityId> ownShipIds = {EARLIER_OWN_SHIP, OWN_SHIP};
    Game::SectorSnapshot first = Snapshot(100);
    first.shotsFired = {Fired(1, OWN_SHIP, 98),         Fired(2, OWN_SHIP, 99),  Fired(3, DRONE, 99),
                        Fired(4, EARLIER_OWN_SHIP, 97), Fired(5, OWN_SHIP, 100), Fired(6, OWN_SHIP, 100)};
    first.shotsEnded = {Ended(1, Game::ShotEndReason::Hull, {1.0f, 2.0f}), Ended(3, Game::ShotEndReason::Hull, {5.0f, 5.0f})};
    diagnostics.Record(first, ownShipIds, 1000);
    Game::SectorSnapshot second = Snapshot(103);
    second.shotsEnded = {Ended(2, Game::ShotEndReason::Shield, {}), Ended(4, Game::ShotEndReason::Rock, {}),
                         Ended(5, Game::ShotEndReason::Station, {}), Ended(6, Game::ShotEndReason::Expired, {}),
                         Ended(1, Game::ShotEndReason::Hull, {})}; // an end already counted is not counted again
    diagnostics.Record(second, ownShipIds, 1050);

    const Game::ShotCounts& counts = diagnostics.Counts();
    Assert::AreEqual(5u, counts.fired); // the drone's shot is not the player's
    Assert::AreEqual(1u, counts.hull);
    Assert::AreEqual(1u, counts.shield);
    Assert::AreEqual(1u, counts.rock);
    Assert::AreEqual(1u, counts.station);
    Assert::AreEqual(1u, counts.expired);
    Assert::AreEqual(std::size_t{5}, diagnostics.Markers().size());
    Assert::AreEqual(1.0f, diagnostics.Markers()[0].positionWorld.x);
    Assert::AreEqual(2.0f, diagnostics.Markers()[0].positionWorld.y);
    Assert::IsTrue(diagnostics.Markers()[0].reason == Game::ShotEndReason::Hull);
    Assert::AreEqual(std::uint64_t{1000}, diagnostics.Markers()[0].startMs);
    Assert::AreEqual(std::string("shots fired 5: hull 1, shield 1, rock 1, station 1, expired 1 (F9)"), Game::ShotCountsText(counts));
  }

  TEST_METHOD(NothingIsRecordedWhileOffAndTurningOnStartsFromNothing)
  {
    Game::ShotDiagnostics diagnostics;
    Game::SectorSnapshot snapshot = Snapshot(100);
    snapshot.shotsFired = {Fired(1, OWN_SHIP, 100), Fired(2, OWN_SHIP, 100)};
    diagnostics.Record(snapshot, {}, 0);
    Assert::AreEqual(0u, diagnostics.Counts().fired);

    diagnostics.Toggle();
    snapshot.shotsFired = {Fired(3, OWN_SHIP, 100)};
    snapshot.shotsEnded = {Ended(1, Game::ShotEndReason::Hull, {}), Ended(3, Game::ShotEndReason::Rock, {})};
    diagnostics.Record(snapshot, {}, 0);
    Assert::AreEqual(1u, diagnostics.Counts().fired);
    Assert::AreEqual(0u, diagnostics.Counts().hull); // fired before the diagnostics were on
    Assert::AreEqual(1u, diagnostics.Counts().rock);

    diagnostics.Toggle(); // off
    diagnostics.Toggle(); // and on again, from nothing
    Assert::AreEqual(0u, diagnostics.Counts().fired);
    Assert::AreEqual(0u, diagnostics.Counts().rock);
    Assert::IsTrue(diagnostics.Markers().empty());
  }

  TEST_METHOD(AShotWhoseEndNeverCameIsForgottenOnceItWouldHaveExpired)
  {
    Game::ShotDiagnostics diagnostics;
    diagnostics.Toggle();
    Game::SectorSnapshot fired = Snapshot(100);
    fired.shotsFired = {Fired(1, OWN_SHIP, 100), Fired(2, OWN_SHIP, 100)};
    diagnostics.Record(fired, {}, 0);
    // The latest a shot fired on tick 100 can end is LASER_LIFETIME_TICKS later, plus one: until then it is followed.
    const auto lastTick = static_cast<std::uint32_t>(100 + Game::LASER_LIFETIME_TICKS + 1);
    Game::SectorSnapshot onTime = Snapshot(lastTick);
    onTime.shotsEnded = {Ended(1, Game::ShotEndReason::Expired, {})};
    diagnostics.Record(onTime, {}, 0);
    Game::SectorSnapshot late = Snapshot(lastTick + 1);
    diagnostics.Record(late, {}, 0);
    late.shotsEnded = {Ended(2, Game::ShotEndReason::Hull, {})};
    diagnostics.Record(late, {}, 0);
    Assert::AreEqual(1u, diagnostics.Counts().expired);
    Assert::AreEqual(0u, diagnostics.Counts().hull);
  }

  TEST_METHOD(MarkersShowForTwoSecondsInTheirReasonsColor)
  {
    Game::ShotDiagnostics diagnostics;
    diagnostics.Toggle();
    Game::SectorSnapshot snapshot = Snapshot(100);
    snapshot.shotsFired = {Fired(1, OWN_SHIP, 100), Fired(2, OWN_SHIP, 100)};
    snapshot.shotsEnded = {Ended(1, Game::ShotEndReason::Rock, {20.0f, 30.0f})};
    diagnostics.Record(snapshot, {}, 1000);
    snapshot.shotsFired.clear();
    snapshot.shotsEnded = {Ended(2, Game::ShotEndReason::Shield, {20.5f, 30.0f})};
    diagnostics.Record(snapshot, {}, 1500);

    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, 1.0f);
    const Neuron::PixelPoint cameraPixels = CameraOn(layout, {20.0f, 30.0f});
    Neuron::OverlayBatch overlay(layout.standardScale);
    diagnostics.Build(layout, cameraPixels, 1000 + Game::SHOT_END_MARKER_MS - 1, overlay);
    Assert::AreEqual(std::size_t{2}, overlay.Instances().size()); // no hitboxes handed over: the two markers
    const Neuron::PixelRect rockMarker = Game::ShotEndMarkerPixels(layout, cameraPixels, {20.0f, 30.0f});
    Assert::AreEqual(Game::SHOT_END_MARKER_ART_PIXELS * layout.standardScale, rockMarker.width);
    Assert::AreEqual(rockMarker.x, overlay.Instances()[0].xPixels);
    Assert::AreEqual(rockMarker.y, overlay.Instances()[0].yPixels);
    Assert::AreEqual(Game::SHOT_HIT_ROCK_BGRA, overlay.Instances()[0].colorBgra);
    Assert::AreEqual(Game::SHOT_HIT_SHIP_BGRA, overlay.Instances()[1].colorBgra);
    // The marker's centre is where the end lands in the window.
    const Neuron::PixelVector centerPixels = Neuron::WorldToWindowPixels(layout, cameraPixels, {20.0f, 30.0f});
    Assert::IsTrue(std::abs(static_cast<float>(rockMarker.x) + static_cast<float>(rockMarker.width) / 2.0f - centerPixels.x) <= 0.5f);
    Assert::IsTrue(std::abs(static_cast<float>(rockMarker.y) + static_cast<float>(rockMarker.height) / 2.0f - centerPixels.y) <= 0.5f);

    Neuron::OverlayBatch later(layout.standardScale);
    diagnostics.Build(layout, cameraPixels, 1000 + Game::SHOT_END_MARKER_MS, later);
    Assert::AreEqual(std::size_t{1}, later.Instances().size());
    Assert::AreEqual(Game::SHOT_HIT_SHIP_BGRA, later.Instances()[0].colorBgra);
    Assert::AreEqual(std::size_t{1}, diagnostics.Markers().size());
  }

  TEST_METHOD(BuildDrawsTheHitboxesUnderTheMarkersAndNothingWhileOff)
  {
    Game::ShotDiagnostics diagnostics;
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, 1.0f);
    const Neuron::PixelPoint cameraPixels = CameraOn(layout, {20.0f, 30.0f});
    Game::ServerHitboxes hitboxes;
    hitboxes.shipsWorld = {Game::RectCornersWorld({19.5f, 29.5f, 20.5f, 30.5f})};
    hitboxes.rocks = {{{23.0f, 30.0f}, 1.0f}};
    Neuron::OverlayBatch off(layout.standardScale);
    diagnostics.SetServerHitboxes(hitboxes);
    diagnostics.Build(layout, cameraPixels, 0, off);
    Assert::IsTrue(off.Instances().empty());

    diagnostics.Toggle();
    diagnostics.SetServerHitboxes(hitboxes);
    Game::SectorSnapshot snapshot = Snapshot(100);
    snapshot.shotsFired = {Fired(1, OWN_SHIP, 100)};
    snapshot.shotsEnded = {Ended(1, Game::ShotEndReason::Station, {20.0f, 30.0f})};
    diagnostics.Record(snapshot, {}, 0);
    Neuron::OverlayBatch overlay(layout.standardScale);
    diagnostics.Build(layout, cameraPixels, 0, overlay);

    std::vector<Neuron::PixelRect> shipRuns;
    Game::AppendQuadOutline(layout, cameraPixels, hitboxes.shipsWorld[0], shipRuns);
    std::vector<Neuron::PixelRect> rockRuns;
    Game::AppendCircleOutline(layout, cameraPixels, hitboxes.rocks[0], rockRuns);
    const std::span<const Neuron::OverlayInstance> instances = overlay.Instances();
    Assert::AreEqual(shipRuns.size() + rockRuns.size() + 1, instances.size());
    Assert::IsTrue(std::all_of(instances.begin(), instances.begin() + static_cast<std::ptrdiff_t>(shipRuns.size()),
                               [](const Neuron::OverlayInstance& _instance) { return _instance.colorBgra == Game::SHIP_HITBOX_BGRA; }));
    Assert::IsTrue(std::all_of(instances.begin() + static_cast<std::ptrdiff_t>(shipRuns.size()), instances.end() - 1,
                               [](const Neuron::OverlayInstance& _instance) { return _instance.colorBgra == Game::ROCK_HITBOX_BGRA; }));
    Assert::AreEqual(Game::SHOT_HIT_STATION_BGRA, instances.back().colorBgra);
  }

  TEST_METHOD(TheOutlinesGiveWayToTheMarkersAtTheLimit)
  {
    Game::ShotDiagnostics diagnostics;
    diagnostics.Toggle();
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(1920, 1080, 1.0f);
    const Neuron::PixelPoint cameraPixels = CameraOn(layout, {20.0f, 30.0f});
    Game::ServerHitboxes hitboxes;
    hitboxes.rocks.assign(200, {{20.0f, 30.0f}, 3.0f}); // far more outline than the limit allows
    diagnostics.SetServerHitboxes(std::move(hitboxes));
    Game::SectorSnapshot snapshot = Snapshot(100);
    snapshot.shotsFired = {Fired(1, OWN_SHIP, 100)};
    snapshot.shotsEnded = {Ended(1, Game::ShotEndReason::Expired, {20.0f, 30.0f})};
    diagnostics.Record(snapshot, {}, 0);
    Neuron::OverlayBatch overlay(layout.standardScale);
    diagnostics.Build(layout, cameraPixels, 0, overlay);
    Assert::AreEqual(Game::SHOT_DIAGNOSTICS_MAX_RECTS, overlay.Instances().size());
    Assert::AreEqual(Game::SHOT_EXPIRED_BGRA, overlay.Instances().back().colorBgra);
  }

  TEST_METHOD(TheColorsAreVgaDistinctAndNoneIsAHullStep)
  {
    const std::vector<std::uint32_t> colors = {Game::SHIP_HITBOX_BGRA,   Game::ROCK_HITBOX_BGRA,      Game::SHOT_HIT_SHIP_BGRA,
                                               Game::SHOT_HIT_ROCK_BGRA, Game::SHOT_HIT_STATION_BGRA, Game::SHOT_EXPIRED_BGRA};
    const std::vector<std::uint32_t> vga = VgaDefaultPalette();
    Assert::AreEqual(std::size_t{248}, vga.size()); // and the last 8 entries, black
    for (std::size_t index = 0; index < colors.size(); ++index)
    {
      const std::uint32_t color = colors[index];
      Assert::AreEqual(0xFFu, color >> 24);
      Assert::IsTrue(std::ranges::find(vga, color & 0x00FFFFFFu) != vga.end());
      Assert::IsTrue(std::ranges::find(Game::HULL_RAMP.stepsRgb, color & 0x00FFFFFFu) == Game::HULL_RAMP.stepsRgb.end());
      Assert::IsTrue(std::find(colors.begin() + static_cast<std::ptrdiff_t>(index) + 1, colors.end(), color) == colors.end());
    }
    Assert::AreEqual(Game::SHOT_HIT_SHIP_BGRA, Game::ShotEndColorBgra(Game::ShotEndReason::Hull));
    Assert::AreEqual(Game::SHOT_HIT_SHIP_BGRA, Game::ShotEndColorBgra(Game::ShotEndReason::Shield));
    Assert::AreEqual(Game::SHOT_HIT_ROCK_BGRA, Game::ShotEndColorBgra(Game::ShotEndReason::Rock));
    Assert::AreEqual(Game::SHOT_HIT_STATION_BGRA, Game::ShotEndColorBgra(Game::ShotEndReason::Station));
    Assert::AreEqual(Game::SHOT_EXPIRED_BGRA, Game::ShotEndColorBgra(Game::ShotEndReason::Expired));
  }

  TEST_METHOD(RockCirclesAreWhereAndAsLargeAsTheServerSweepsThem)
  {
    const std::vector<Game::Rock> rocks = {{4u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 600u, {40.0f, -3.0f}},
                                           {5u, Game::RockSize::Small, Game::ROCK_ORE_SMALL, 1200u, {32.0f, -1.0f}}};
    const std::vector<Game::HitCircle> circles = Game::RockCircles(rocks, 1800);
    Assert::AreEqual(std::size_t{2}, circles.size());
    for (std::size_t index = 0; index < rocks.size(); ++index)
    {
      const Neuron::WorldVector expected = Game::RockPositionWorld(rocks[index], 1800.0);
      Assert::AreEqual(expected.x, circles[index].centerWorld.x);
      Assert::AreEqual(expected.y, circles[index].centerWorld.y);
      Assert::AreEqual(Game::RockRadiusTiles(rocks[index].size), circles[index].radiusTiles);
    }
  }
};

} // namespace GameAppTests
