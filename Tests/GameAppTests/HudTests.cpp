#include "pch.h"

#include "CombatTuning.h"
#include "FactionColors.h"
#include "Hud.h"
#include "MiningTuning.h"
#include "Minimap.h"
#include "StationField.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr std::uint32_t HUD_SLOT = 5;
constexpr std::uint32_t FONT_SLOT = 6;

// The HUD art's sidecar as the bake writes it for UI-Hud, cut down: the frame trimmed to 48 x 23 at the canvas's corner,
// and every piece the HUD reads.
constexpr std::string_view HUD_SIDECAR = R"({
  "version": 1, "source": "UI/UI-Hud.aseprite", "texture": "UI-Hud.dds", "textureFormat": "B8G8R8A8_UNORM",
  "textureWidth": 48, "textureHeight": 23, "canvasWidth": 48, "canvasHeight": 32,
  "cells": [{"x": 0, "y": 0, "width": 48, "height": 23}],
  "frames": [{"cell": 0, "offsetX": 0, "offsetY": 0, "durationMs": 100}],
  "tags": [],
  "slices": [
    {"name": "Panel", "keys": [{"frame": 0, "x": 0, "y": 0, "width": 7, "height": 7, "center": {"x": 3, "y": 3, "width": 1, "height": 1}}]},
    {"name": "TopBar", "keys": [{"frame": 0, "x": 8, "y": 0, "width": 1, "height": 16}]},
    {"name": "MinimapFrame", "keys": [{"frame": 0, "x": 10, "y": 0, "width": 11, "height": 11, "center": {"x": 4, "y": 4, "width": 3, "height": 3}}]},
    {"name": "Well", "keys": [{"frame": 0, "x": 22, "y": 0, "width": 3, "height": 3, "center": {"x": 1, "y": 1, "width": 1, "height": 1}}]},
    {"name": "HullFill", "keys": [{"frame": 0, "x": 26, "y": 0, "width": 1, "height": 3}]},
    {"name": "ShieldFill", "keys": [{"frame": 0, "x": 28, "y": 0, "width": 1, "height": 3}]},
    {"name": "Separator", "keys": [{"frame": 0, "x": 30, "y": 0, "width": 1, "height": 10}]},
    {"name": "Marker", "keys": [{"frame": 0, "x": 32, "y": 0, "width": 4, "height": 4}]},
    {"name": "BlipOwn", "keys": [{"frame": 0, "x": 37, "y": 0, "width": 3, "height": 3}]},
    {"name": "BlipAlly", "keys": [{"frame": 0, "x": 41, "y": 0, "width": 2, "height": 2}]},
    {"name": "BlipOther", "keys": [{"frame": 0, "x": 44, "y": 0, "width": 2, "height": 2}]},
    {"name": "Emblem", "keys": [{"frame": 0, "x": 22, "y": 12, "width": 13, "height": 11}]},
    {"name": "OreIcon", "keys": [{"frame": 0, "x": 37, "y": 5, "width": 7, "height": 6}]},
    {"name": "HoldFill", "keys": [{"frame": 0, "x": 45, "y": 5, "width": 1, "height": 3}]},
    {"name": "Highlight", "keys": [{"frame": 0, "x": 37, "y": 13, "width": 3, "height": 3, "center": {"x": 1, "y": 1, "width": 1, "height": 1}}]},
    {"name": "BlipMiner", "keys": [{"frame": 0, "x": 41, "y": 13, "width": 2, "height": 2}]},
    {"name": "BlipSelected", "keys": [{"frame": 0, "x": 44, "y": 13, "width": 4, "height": 4}]}
  ]
})";

Game::HudArt ReadTestArt()
{
  Neuron::SpriteSheet sheet;
  std::string error;
  Assert::IsTrue(Neuron::SpriteSheet::Parse(HUD_SIDECAR, sheet, error));
  Game::HudArt art;
  Assert::IsTrue(Game::ReadHudArt(sheet, HUD_SLOT, art, error));
  return art;
}

/// An own Miner, sensed at _world.
Game::SensedShip OwnMiner(Game::EntityId _id, Neuron::WorldVector _world)
{
  Game::SensedShip miner;
  miner.id = _id;
  miner.shipClass = Game::ShipClass::Miner;
  miner.ownedByYou = true;
  miner.positionWorld = _world;
  return miner;
}

/// Two rows: Miner 31 mining with half a hold, and a destroyed Miner 12 s from coming back.
std::vector<Game::MinerRow> TwoMinerRows()
{
  return {{31u, Game::MinerActivity::Mining, std::uint8_t{80}, 50, 0}, {0u, Game::MinerActivity::Destroyed, std::uint8_t{0}, 0, 720}};
}

/// A rock of _size whose center is at _world.
Game::DrawnRock RockAt(Neuron::WorldVector _world, Game::RockSize _size)
{
  Game::DrawnRock rock;
  rock.size = _size;
  rock.positionWorld = _world;
  return rock;
}

/// The instances of _batch drawn from _piece's texels.
std::vector<Neuron::OverlayInstance> InstancesOf(const Neuron::OverlayBatch& _batch, const Neuron::OverlayArt& _piece)
{
  std::vector<Neuron::OverlayInstance> found;
  std::ranges::copy_if(_batch.Instances(), std::back_inserter(found),
                       [&_piece](const Neuron::OverlayInstance& _instance)
                       {
                         return _instance.textureSlot == _piece.textureSlot && static_cast<int>(_instance.texelX) == _piece.texelRect.x &&
                                static_cast<int>(_instance.texelY) == _piece.texelRect.y;
                       });
  return found;
}

/// A font with a 4 x 6 box for every HUD character, advancing 5 pixels.
Neuron::GlyphAtlas TestFont()
{
  std::vector<Neuron::GlyphImage> images;
  for (const char32_t codePoint : Game::HudCodePoints())
  {
    Neuron::GlyphImage& image = images.emplace_back();
    image.codePoint = codePoint;
    image.widthPixels = 4;
    image.heightPixels = 6;
    image.offsetPixels = {0, -6};
    image.advancePixels = 5.0f;
    image.coverage.assign(24, 0xFF);
  }
  return Neuron::GlyphAtlas::Pack(images, {});
}

} // namespace

TEST_CLASS(HudLayoutTests)
{
public:
  TEST_METHOD(PanelsHangFromTheirCornersInWholeArtPixels)
  {
    const Neuron::PixelSize window{1920, 1080};
    const Neuron::PixelPoint bottomRight = Game::AnchorPixels(Game::HudAnchor::BottomRight, window, 3, {4, 4}, {160, 52});
    Assert::AreEqual(1920 - 164 * 3, bottomRight.x);
    Assert::AreEqual(1080 - 56 * 3, bottomRight.y);
    const Neuron::PixelPoint bottomLeft = Game::AnchorPixels(Game::HudAnchor::BottomLeft, window, 3, {4, 4}, {100, 52});
    Assert::AreEqual(12, bottomLeft.x);
    Assert::AreEqual(1080 - 56 * 3, bottomLeft.y);
    // A window that is no whole multiple of the scale: each panel still meets its own edges exactly.
    const Neuron::PixelPoint odd = Game::AnchorPixels(Game::HudAnchor::TopRight, {1366, 768}, 2, {4, 4}, {160, 52});
    Assert::AreEqual(1366 - 164 * 2, odd.x);
    Assert::AreEqual(8, odd.y);
  }

  TEST_METHOD(TheSessionClockCountsTicksAsHoursMinutesAndSeconds)
  {
    Assert::AreEqual(std::string("T+ 00:00:00"), Game::FormatSessionClock(59));
    Assert::AreEqual(std::string("T+ 00:00:01"), Game::FormatSessionClock(60));
    Assert::AreEqual(std::string("T+ 02:14:37"), Game::FormatSessionClock((2 * 3600 + 14 * 60 + 37) * 60));
    Assert::AreEqual(std::string("T+ 100:00:00"), Game::FormatSessionClock(100 * 3600 * 60));
  }

  TEST_METHOD(TheDelaySaysOffOrItsSizeAndJitter)
  {
    Assert::AreEqual(std::string("Delay off (F8)"), Game::FormatDelay(0, 0));
    Assert::AreEqual(std::string("Delay 100 \xC2\xB1 20 ms (F8)"), Game::FormatDelay(100, 20));
    // The plus-minus sign is a character the fonts are drawn with.
    const std::u32string codePoints = Game::HudCodePoints();
    Assert::IsTrue(codePoints.find(U'\u00B1') != std::u32string::npos);
    Assert::IsTrue(codePoints.find(U'~') != std::u32string::npos);
  }

  TEST_METHOD(PointsAreThePercentOfTheClassesFullValues)
  {
    Assert::AreEqual(std::string("100 / 100"), Game::FormatPoints(100, Game::FullHullPoints(Game::ShipClass::Frigate)));
    Assert::AreEqual(std::string("20 / 40"), Game::FormatPoints(50, Game::FullShieldPoints(Game::ShipClass::Frigate)));
    Assert::AreEqual(std::string("35 / 60"), Game::FormatPoints(59, Game::FullHullPoints(Game::ShipClass::Destroyer)));
    Assert::AreEqual(std::string("0 / 0"), Game::FormatPoints(100, Game::FullShieldPoints(Game::ShipClass::Destroyer)));
  }

  TEST_METHOD(AMinerHasItsOwnFullValuesAndName)
  {
    Assert::AreEqual(Game::MINER_HULL, Game::FullHullPoints(Game::ShipClass::Miner));
    Assert::AreEqual(Game::MINER_SHIELD, Game::FullShieldPoints(Game::ShipClass::Miner));
    Assert::AreEqual(std::string("30 / 60"), Game::FormatPoints(50, Game::FullHullPoints(Game::ShipClass::Miner)));
    Assert::IsTrue(Game::ShipClassName(Game::ShipClass::Miner) == "Miner");
    Assert::IsTrue(Game::ShipClassName(Game::ShipClass::Destroyer) == "Destroyer");
    Assert::IsTrue(Game::ShipClassName(Game::ShipClass::Frigate) == "Frigate");
  }

  TEST_METHOD(TheOreReadoutSetsThousandsApartWithASpace)
  {
    Assert::AreEqual(std::string("Ore 0"), Game::FormatOre(0));
    Assert::AreEqual(std::string("Ore 999"), Game::FormatOre(999));
    Assert::AreEqual(std::string("Ore 1 000"), Game::FormatOre(1000));
    Assert::AreEqual(std::string("Ore 1 240"), Game::FormatOre(1240));
    Assert::AreEqual(std::string("Ore 123 456"), Game::FormatOre(123456));
    Assert::AreEqual(std::string("Ore 1 234 567"), Game::FormatOre(1234567));
    Assert::AreEqual(std::string("Ore 4 294 967 295"), Game::FormatOre(0xFFFFFFFFu));
  }

  TEST_METHOD(OnlyAnEmptyBarIsEmptyAndOnlyAFullBarIsFull)
  {
    Assert::AreEqual(0, Game::BarFillArtPixels(0, 44));
    Assert::AreEqual(1, Game::BarFillArtPixels(1, 44));
    Assert::AreEqual(22, Game::BarFillArtPixels(50, 44));
    Assert::AreEqual(44, Game::BarFillArtPixels(99, 44));
    Assert::AreEqual(44, Game::BarFillArtPixels(100, 44));
    Assert::AreEqual(44, Game::BarFillArtPixels(255, 44));
  }

  TEST_METHOD(FontsAreSizedByTheWholeNumberScale)
  {
    Assert::AreEqual(21.0f, Game::HeadingFontRequest(3).emPixels, 0.0f);
    Assert::AreEqual(11.0f, Game::BodyFontRequest(2).emPixels, 0.0f);
    Assert::AreEqual(700, Game::HeadingFontRequest(3).weight);
    Assert::IsTrue(Game::BodyFontRequest(3).familyName == L"Segoe UI");
  }
};

TEST_CLASS(MinimapTests)
{
public:
  TEST_METHOD(TheShipIsInTheMiddleCell)
  {
    for (const Neuron::WorldVector shipWorld : {Neuron::WorldVector{47.0f, 25.0f}, Neuron::WorldVector{-300.5f, 12.25f}})
    {
      const Neuron::PixelPoint origin = Game::MinimapOriginPixels(shipWorld);
      const Neuron::PixelPoint cell = Game::MinimapCell(Neuron::Project(shipWorld), origin);
      Assert::AreEqual(Game::MINIMAP_WIDTH_CELLS / 2, cell.x);
      Assert::AreEqual(Game::MINIMAP_HEIGHT_CELLS / 2, cell.y);
    }
  }

  TEST_METHOD(TheGroundMovesAWholeCellAtATime)
  {
    // Half a tile east of the start the ship is still in the same cell, so the map has not moved.
    Assert::IsTrue(Game::MinimapOriginPixels({47.0f, 25.0f}) == Game::MinimapOriginPixels({47.2f, 25.0f}));
  }

  TEST_METHOD(TheMapCoversTheStationFieldsProjectedSize)
  {
    // 1536 x 768 projected pixels: the area the furthest zoom shows round the ship (ADR-009).
    Assert::AreEqual(48 * Neuron::TILE_WIDTH_PIXELS, Game::MINIMAP_WIDTH_CELLS * Game::MINIMAP_PIXELS_PER_CELL);
    Assert::AreEqual(48 * Neuron::TILE_HEIGHT_PIXELS, Game::MINIMAP_HEIGHT_CELLS * Game::MINIMAP_PIXELS_PER_CELL);
  }

  TEST_METHOD(TheStandardViewIsFortyCellsAcrossRoundTheShip)
  {
    const Neuron::PixelPoint origin = Game::MinimapOriginPixels({});
    const Neuron::PixelRect view = Game::MinimapRect({-320, -180, 640, 360}, origin);
    Assert::AreEqual(40, view.width);
    Assert::AreEqual(24, view.height); // 22.5 cells tall, starting three-quarters into a cell: it touches 24 rows
    Assert::AreEqual(Game::MINIMAP_WIDTH_CELLS / 2 - 20, view.x);
  }

  TEST_METHOD(TheStarbasesZoneHasAnEdgeAndTheStationsShow)
  {
    std::vector<Neuron::WorldRect> stations;
    std::vector<Game::ZoneOutline> zones;
    for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
    {
      stations.push_back(Game::FootprintWorld(placement));
      if (placement.spritePath == Game::STARBASE_SPRITE_PATH)
      {
        zones.push_back({Game::FootprintWorld(placement), Game::SAFE_ZONE_TILES});
      }
    }
    const Neuron::PixelPoint origin = Game::MinimapOriginPixels(Game::SHIP_START_WORLD);
    const std::vector<Game::MinimapGround> ground = Game::ComputeMinimapGround(origin, stations, zones);
    Assert::AreEqual(static_cast<std::size_t>(Game::MINIMAP_WIDTH_CELLS * Game::MINIMAP_HEIGHT_CELLS), ground.size());
    const auto count = [&ground](Game::MinimapGround _kind) { return std::ranges::count(ground, _kind); };
    Assert::IsTrue(count(Game::MinimapGround::Station) > 0);
    Assert::IsTrue(count(Game::MinimapGround::SafeZoneEdge) > 0);
    Assert::IsTrue(count(Game::MinimapGround::SafeZone) > count(Game::MinimapGround::SafeZoneEdge));
    // The ship starts inside the zone.
    const std::size_t shipCell =
      static_cast<std::size_t>(Game::MINIMAP_HEIGHT_CELLS / 2) * Game::MINIMAP_WIDTH_CELLS + Game::MINIMAP_WIDTH_CELLS / 2;
    Assert::IsTrue(ground[shipCell] == Game::MinimapGround::SafeZone);

    // Runs cover every cell once, in order.
    int cells = 0;
    for (const Game::MinimapRun& run : Game::MinimapRuns(ground))
    {
      for (int column = run.firstColumnCells; column < run.firstColumnCells + run.lengthCells; ++column)
      {
        Assert::IsTrue(ground[(static_cast<std::size_t>(run.rowCells) * Game::MINIMAP_WIDTH_CELLS) + static_cast<std::size_t>(column)] ==
                       run.ground);
        ++cells;
      }
    }
    Assert::AreEqual(Game::MINIMAP_WIDTH_CELLS * Game::MINIMAP_HEIGHT_CELLS, cells);
  }

  TEST_METHOD(ARocksDotIsItsSpritesSizeInCells)
  {
    // Asteroid-Large is 57 x 54 pixels, Medium 39 x 33 and Small 18 x 17, at 16 projected pixels a cell.
    Assert::AreEqual(57 / Game::MINIMAP_PIXELS_PER_CELL, Game::RockDotCells(Game::RockSize::Large));
    Assert::AreEqual(39 / Game::MINIMAP_PIXELS_PER_CELL, Game::RockDotCells(Game::RockSize::Medium));
    Assert::AreEqual(18 / Game::MINIMAP_PIXELS_PER_CELL, Game::RockDotCells(Game::RockSize::Small));
  }

  TEST_METHOD(ARectangleOfCellsIsCutOffAtTheMapsEdge)
  {
    const Neuron::PixelRect inside = Game::ClipToMinimap({10, 10, 3, 3});
    Assert::IsTrue(inside.x == 10 && inside.y == 10 && inside.width == 3 && inside.height == 3);
    const Neuron::PixelRect corner = Game::ClipToMinimap({-1, Game::MINIMAP_HEIGHT_CELLS - 2, 3, 3});
    Assert::IsTrue(corner.x == 0 && corner.y == Game::MINIMAP_HEIGHT_CELLS - 2 && corner.width == 2 && corner.height == 2);
    Assert::AreEqual(0, Game::ClipToMinimap({Game::MINIMAP_WIDTH_CELLS, 0, 3, 3}).width);
    Assert::AreEqual(0, Game::ClipToMinimap({-3, -3, 3, 3}).width);
  }

  TEST_METHOD(AZoneIsAFootprintGrownWithRoundedCorners)
  {
    const Game::ZoneOutline zone{{0.0f, 0.0f, 6.0f, 6.0f}, 12.0f};
    Assert::IsTrue(Game::IsInside(zone, {18.0f, 3.0f}));
    Assert::IsFalse(Game::IsInside(zone, {18.1f, 3.0f}));
    // Diagonally off the corner the distance is the hypotenuse: 9, 9 from (6, 6) is 12.7 tiles.
    Assert::IsFalse(Game::IsInside(zone, {15.0f, 15.0f}));
    Assert::IsTrue(Game::IsInside(zone, {14.0f, 14.0f}));
  }
};

TEST_CLASS(HudTests)
{
public:
  TEST_METHOD(EveryPieceIsReadFromItsSlice)
  {
    const Game::HudArt art = ReadTestArt();
    Assert::AreEqual(HUD_SLOT, art.panel.textureSlot);
    Assert::AreEqual(8, art.topBar.texelRect.x);
    Assert::AreEqual(16, art.topBar.texelRect.height);
    Assert::AreEqual(4, art.minimapFrame.stretchRect.x);
    Assert::AreEqual(22, art.emblem.texelRect.x);
    Assert::AreEqual(12, art.emblem.texelRect.y);
    Assert::AreEqual(7, art.oreIcon.texelRect.width);
    Assert::AreEqual(6, art.oreIcon.texelRect.height);
    Assert::AreEqual(45, art.holdFill.texelRect.x);
    Assert::AreEqual(1, art.highlight.stretchRect.width);
    Assert::AreEqual(41, art.blipMiner.texelRect.x);
    Assert::AreEqual(4, art.blipSelected.texelRect.width);
  }

  TEST_METHOD(AMissingOrMisplacedPieceIsRefused)
  {
    std::string error;
    Game::HudArt art;
    std::string json(HUD_SIDECAR);
    json.replace(json.find("\"Emblem\""), 8, "\"Emblam\"");
    Neuron::SpriteSheet sheet;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(json, sheet, error));
    Assert::IsFalse(Game::ReadHudArt(sheet, HUD_SLOT, art, error));
    Assert::IsTrue(error.find("Emblem") != std::string::npos);

    // A piece past the trimmed frame would read another sprite's texels.
    json = HUD_SIDECAR;
    json.replace(json.find("\"x\": 22, \"y\": 12"), 16, "\"x\": 40, \"y\": 12");
    Assert::IsTrue(Neuron::SpriteSheet::Parse(json, sheet, error));
    Assert::IsFalse(Game::ReadHudArt(sheet, HUD_SLOT, art, error));
  }

  TEST_METHOD(TheHudStaysInsideTheWindowWithOpaquePanels)
  {
    const Neuron::GlyphAtlas font = TestFont();
    Game::Hud hud;
    hud.SetArt(ReadTestArt());
    hud.SetFonts({&font, FONT_SLOT}, {&font, FONT_SLOT});
    std::vector<Game::SensedShip> others(2);
    others[0].faction = Game::ENEMY_FACTION;
    others[0].positionWorld = {40.0f, 6.0f};
    others[1].faction = Game::PLAYER_FACTION;
    others[1].positionWorld = {50.0f, 30.0f};
    others.push_back(OwnMiner(31, {50.0f, 25.0f}));
    const std::vector<Game::MinerRow> rows = TwoMinerRows();
    const std::vector<Game::DrawnRock> rocks = {RockAt({46.0f, -3.0f}, Game::RockSize::Large),
                                                RockAt({40.0f, 0.0f}, Game::RockSize::Small)};
    const std::array<Game::EntityId, 1> selected{31};
    Game::HudFrame frame;
    frame.sessionTicks = 3600;
    frame.delayMs = 100;
    frame.jitterMs = 20;
    frame.ownShipWorld = Game::SHIP_START_WORLD;
    frame.otherShips = others;
    frame.viewPixels = {256, 400, 640, 360};
    frame.stockpileOre = 1240u;
    frame.minerRows = rows;
    frame.rocks = rocks;
    frame.selectedShipIds = selected;

    for (const auto& [window, scale] : {std::pair{Neuron::PixelSize{1920, 1080}, 3}, std::pair{Neuron::PixelSize{1366, 768}, 2}})
    {
      Neuron::OverlayBatch batch(scale);
      hud.Build(frame, window, batch);
      Assert::IsTrue(batch.Instances().size() > 100);
      for (const Neuron::OverlayInstance& instance : batch.Instances())
      {
        Assert::IsTrue(instance.xPixels >= 0 && instance.yPixels >= 0);
        Assert::IsTrue(instance.xPixels + static_cast<int>(instance.widthPixels) <= window.widthPixels);
        Assert::IsTrue(instance.yPixels + static_cast<int>(instance.heightPixels) <= window.heightPixels);
        if (instance.textureSlot == Neuron::SOLID_COLOR_SLOT)
        {
          Assert::IsTrue((instance.colorBgra >> 24) == 0xFFu); // the panels are opaque (HUD.md)
        }
        else if (instance.textureSlot != FONT_SLOT)
        {
          // Art is drawn whole art pixels at a time: each texel exactly the scale, or stretched along a strip.
          Assert::AreEqual(HUD_SLOT, instance.textureSlot);
          Assert::AreEqual(0, static_cast<int>(instance.widthPixels) % scale);
        }
      }
    }
  }

  TEST_METHOD(WithoutFontsTheHudStillDrawsItsArt)
  {
    Game::Hud hud;
    hud.SetArt(ReadTestArt());
    Neuron::OverlayBatch batch(3);
    hud.Build(Game::HudFrame{}, {1920, 1080}, batch);
    Assert::IsFalse(batch.Instances().empty());
    Assert::IsTrue(
      std::ranges::none_of(batch.Instances(), [](const Neuron::OverlayInstance& _instance) { return _instance.textureSlot == FONT_SLOT; }));
  }

  TEST_METHOD(TheMinimapFollowsTheShip)
  {
    // The ground is kept between frames; once the ship has flown off, it has to be what a fresh HUD draws there.
    Game::Hud moved;
    moved.SetArt(ReadTestArt());
    Game::HudFrame frame;
    frame.ownShipWorld = Game::SHIP_START_WORLD;
    Neuron::OverlayBatch before(3);
    moved.Build(frame, {1920, 1080}, before);
    frame.ownShipWorld = {-40.0f, 24.0f};
    Neuron::OverlayBatch after(3);
    moved.Build(frame, {1920, 1080}, after);

    Game::Hud fresh;
    fresh.SetArt(ReadTestArt());
    Neuron::OverlayBatch expected(3);
    fresh.Build(frame, {1920, 1080}, expected);
    Assert::AreEqual(expected.Instances().size(), after.Instances().size());
    Assert::IsTrue(std::ranges::equal(expected.Instances(), after.Instances(),
                                      [](const Neuron::OverlayInstance& _a, const Neuron::OverlayInstance& _b) {
                                        return _a.xPixels == _b.xPixels && _a.yPixels == _b.yPixels && _a.widthPixels == _b.widthPixels &&
                                               _a.colorBgra == _b.colorBgra;
                                      }));
    Assert::IsTrue(before.Instances().size() != after.Instances().size());
  }

  TEST_METHOD(WithoutArtTheHudDrawsNothing)
  {
    Game::Hud hud;
    Neuron::OverlayBatch batch(3);
    hud.Build(Game::HudFrame{}, {1920, 1080}, batch);
    Assert::IsTrue(batch.Instances().empty());
    Assert::IsFalse(hud.HitTest({10, 10}));
  }

  TEST_METHOD(TheOreReadoutShowsOnceTheServerHasSaid)
  {
    const Game::HudArt art = ReadTestArt();
    Game::Hud hud;
    hud.SetArt(art);
    Game::HudFrame frame;
    Neuron::OverlayBatch before(3);
    hud.Build(frame, {1920, 1080}, before);
    Assert::IsTrue(InstancesOf(before, art.oreIcon).empty());

    frame.stockpileOre = 1240u;
    Neuron::OverlayBatch after(3);
    hud.Build(frame, {1920, 1080}, after);
    const std::vector<Neuron::OverlayInstance> icons = InstancesOf(after, art.oreIcon);
    Assert::AreEqual(std::size_t{1}, icons.size());
    // In the top bar, ORE_ICON_TOP 3 art pixels down, after the sector: right of the second separator.
    Assert::AreEqual(9, icons[0].yPixels);
    const std::vector<Neuron::OverlayInstance> separators = InstancesOf(after, art.separator);
    Assert::AreEqual(std::size_t{3}, separators.size());
    Assert::IsTrue(std::ranges::count_if(separators, [&icons](const Neuron::OverlayInstance& _separator)
                                         { return _separator.xPixels + 6 * 3 == icons[0].xPixels; }) == 1);
  }

  TEST_METHOD(TheSafeZoneLabelShowsOnlyInsideAZoneAndMovesTheOreAlong)
  {
    const Game::HudArt art = ReadTestArt();
    Game::Hud hud;
    hud.SetArt(art);
    Game::HudFrame frame;
    frame.stockpileOre = 1240u;
    Neuron::OverlayBatch outside(3);
    hud.Build(frame, {1920, 1080}, outside);
    const std::vector<Neuron::OverlayInstance> outsideIcons = InstancesOf(outside, art.oreIcon);
    Assert::AreEqual(std::size_t{1}, outsideIcons.size());
    // The title's separator, the ore's and the clock's.
    Assert::AreEqual(std::size_t{3}, InstancesOf(outside, art.separator).size());

    frame.inSafeZone = true;
    Neuron::OverlayBatch inside(3);
    hud.Build(frame, {1920, 1080}, inside);
    const std::vector<Neuron::OverlayInstance> insideIcons = InstancesOf(inside, art.oreIcon);
    Assert::AreEqual(std::size_t{1}, insideIcons.size());
    // One more separator, and the ore, behind its own, is further right.
    Assert::AreEqual(std::size_t{4}, InstancesOf(inside, art.separator).size());
    Assert::IsTrue(insideIcons[0].xPixels > outsideIcons[0].xPixels);
  }

  TEST_METHOD(TheMinimapShowsTheRocksAndTheOwnMinersInTheirRamp)
  {
    const Game::HudArt art = ReadTestArt();
    Game::Hud hud;
    hud.SetArt(art);
    const std::vector<Game::SensedShip> others = {OwnMiner(31, {50.0f, 25.0f}), OwnMiner(32, {52.0f, 25.0f})};
    const std::vector<Game::DrawnRock> rocks = {RockAt(Game::SHIP_START_WORLD, Game::RockSize::Large)};
    const std::array<Game::EntityId, 1> selected{32};
    Game::HudFrame frame;
    frame.ownShipWorld = Game::SHIP_START_WORLD;
    frame.ownRampIndex = Game::RampIndexFor(Game::PLAYER_FACTION);
    frame.otherShips = others;
    frame.rocks = rocks;
    frame.selectedShipIds = selected;
    Neuron::OverlayBatch batch(3);
    hud.Build(frame, {1920, 1080}, batch);

    // The rock under the ship: a 3 x 3 dot round the map's middle cell, in the rocks' grey.
    const auto dots = std::ranges::count_if(batch.Instances(),
                                            [](const Neuron::OverlayInstance& _instance)
                                            {
                                              return _instance.textureSlot == Neuron::SOLID_COLOR_SLOT &&
                                                     _instance.colorBgra == 0xFFB6B6B6u && _instance.widthPixels == 9 &&
                                                     _instance.heightPixels == 9;
                                            });
    Assert::AreEqual(1, static_cast<int>(dots));
    // Both Miners in the player's ramp, not as allies, and a ring round the selected one only.
    const std::vector<Neuron::OverlayInstance> miners = InstancesOf(batch, art.blipMiner);
    Assert::AreEqual(std::size_t{2}, miners.size());
    for (const Neuron::OverlayInstance& miner : miners)
    {
      Assert::AreEqual(static_cast<std::uint32_t>(frame.ownRampIndex), miner.rampIndex);
    }
    Assert::IsTrue(InstancesOf(batch, art.blipAlly).empty());
    const std::vector<Neuron::OverlayInstance> rings = InstancesOf(batch, art.blipSelected);
    Assert::AreEqual(std::size_t{1}, rings.size());
    Assert::AreEqual(miners[1].xPixels - 3, rings[0].xPixels);
    Assert::AreEqual(miners[1].yPixels - 3, rings[0].yPixels);
  }

  TEST_METHOD(TheMinersPanelHighlightsTheSelectedRowAndAnswersClicks)
  {
    const Game::HudArt art = ReadTestArt();
    const Neuron::GlyphAtlas font = TestFont();
    Game::Hud hud;
    hud.SetArt(art);
    hud.SetFonts({&font, FONT_SLOT}, {&font, FONT_SLOT});
    const std::vector<Game::MinerRow> rows = TwoMinerRows();
    const std::array<Game::EntityId, 1> selected{31};
    Game::HudFrame frame;
    frame.minerRows = rows;
    frame.selectedShipIds = selected;
    const Neuron::PixelSize window{1920, 1080};
    Neuron::OverlayBatch batch(3);
    hud.Build(frame, window, batch);

    const Game::MinerPanelLayout layout = Game::LayoutMinerPanel(window, 3, rows.size());
    // The highlight fills the selected row's band, and the destroyed Miner's row has none.
    const std::vector<Neuron::OverlayInstance> highlight = InstancesOf(batch, art.highlight);
    Assert::IsFalse(highlight.empty());
    for (const Neuron::OverlayInstance& piece : highlight)
    {
      Assert::IsTrue(Game::RectContains(layout.rowsPixels[0], {piece.xPixels, piece.yPixels}));
    }
    // Two hull bars and two holds: the mining Miner's hold half full inside its 28-pixel well, the destroyed one's empty.
    const std::vector<Neuron::OverlayInstance> holds = InstancesOf(batch, art.holdFill);
    Assert::AreEqual(std::size_t{1}, holds.size());
    Assert::AreEqual(14u * 3u, holds[0].widthPixels);
    Assert::AreEqual(std::size_t{2}, InstancesOf(batch, art.hullFill).size()); // the ship panel's hull bar, and the mining Miner's

    // A click on the first row is the Miner's; on the destroyed one's, on the title and on the minimap it is the HUD's alone.
    const Neuron::PixelRect first = layout.rowsPixels[0];
    const Neuron::PixelRect second = layout.rowsPixels[1];
    Assert::AreEqual(Game::EntityId{31}, hud.MinerShipAt({first.x + 1, first.y + 1}).value_or(0));
    Assert::IsFalse(hud.MinerShipAt({second.x + 1, second.y + 1}).has_value());
    Assert::IsTrue(hud.HitTest({second.x + 1, second.y + 1}));
    Assert::IsFalse(hud.MinerShipAt({layout.panelPixels.x + 20, layout.panelPixels.y + 20}).has_value());
    Assert::IsTrue(hud.HitTest({layout.panelPixels.x + 20, layout.panelPixels.y + 20}));
    Assert::IsTrue(hud.HitTest({5, 5}));                                                 // the top bar
    Assert::IsTrue(hud.HitTest({20, window.heightPixels - 20}));                         // the minimap
    Assert::IsTrue(hud.HitTest({window.widthPixels - 20, window.heightPixels - 20}));    // the ship panel
    Assert::IsFalse(hud.HitTest({window.widthPixels / 2, window.heightPixels / 2}));     // the world
    Assert::IsFalse(hud.HitTest({layout.panelPixels.x - 6, layout.panelPixels.y + 20})); // left of the Miners panel

    // With no Miners there is no panel, and nothing there to click.
    frame.minerRows = {};
    Neuron::OverlayBatch empty(3);
    hud.Build(frame, window, empty);
    Assert::IsFalse(hud.HitTest({first.x + 1, first.y + 1}));
    Assert::IsFalse(hud.MinerShipAt({first.x + 1, first.y + 1}).has_value());
  }

  TEST_METHOD(TheStoryPanelsHangUnderTheTopBarAndTheirButtonsTakeClicks)
  {
    const Neuron::GlyphAtlas font = TestFont();
    const Game::HudArt art = ReadTestArt();
    Game::Hud hud;
    hud.SetArt(art);
    hud.SetFonts({&font, FONT_SLOT}, {&font, FONT_SLOT});
    constexpr int SCALE = 3;
    const int panelTop = (art.topBar.texelRect.height + Game::HUD_MARGIN_ART_PIXELS) * SCALE;
    const Neuron::PixelPoint inObjectives{(Game::HUD_MARGIN_ART_PIXELS + 1) * SCALE, panelTop + SCALE};
    // Down the column of a button's middle, from the objectives panel to the window's middle: the top of the button, or -1.
    const auto findChoiceTop = [&hud, panelTop](int _xPixels, Game::StoryChoice _choice)
    {
      for (int yPixels = panelTop; yPixels < 540; ++yPixels)
      {
        if (hud.StoryChoiceAt({_xPixels, yPixels}) == _choice)
        {
          return yPixels;
        }
      }
      return -1;
    };
    const int skipX = (Game::HUD_MARGIN_ART_PIXELS + 6 + 20) * SCALE;
    const int goOnX = (Game::HUD_MARGIN_ART_PIXELS + 6 + 44 + 20) * SCALE;

    // Before the server has said, there are no panels, and the world under them takes the click.
    Game::HudFrame frame;
    Neuron::OverlayBatch none(SCALE);
    hud.Build(frame, {1920, 1080}, none);
    Assert::IsFalse(hud.HitTest(inObjectives));
    const std::size_t panelPieces = InstancesOf(none, art.panel).size();

    Game::StoryPanels story;
    story.shown = true;
    story.chapter = "Chapter 1: Arrival";
    story.lines = {{"Contact. Navy hull, colonial transponder. Hello.", 1.0f},
                   {"If you've done this before, I can skip the introductions.", 1.0f}};
    story.offerShown = true;
    frame.story = &story;
    Neuron::OverlayBatch offer(SCALE);
    hud.Build(frame, {1920, 1080}, offer);
    Assert::IsTrue(hud.HitTest(inObjectives));
    Assert::IsTrue(InstancesOf(offer, art.panel).size() > panelPieces); // the objectives and the comms panels
    const Neuron::PixelPoint skip{skipX, findChoiceTop(skipX, Game::StoryChoice::Skip)};
    const Neuron::PixelPoint goOn{goOnX, findChoiceTop(goOnX, Game::StoryChoice::GoOn)};
    Assert::IsTrue(skip.y > panelTop);
    Assert::AreEqual(skip.y, goOn.y); // side by side
    Assert::IsTrue(hud.HitTest(skip));

    // Answered, the buttons go, and nothing chooses.
    story.offerShown = false;
    Neuron::OverlayBatch answered(SCALE);
    hud.Build(frame, {1920, 1080}, answered);
    Assert::IsFalse(hud.StoryChoiceAt(skip).has_value());
    Assert::IsFalse(hud.StoryChoiceAt(goOn).has_value());
    Assert::AreEqual(InstancesOf(answered, art.well).size() + 2, InstancesOf(offer, art.well).size()); // a well each
  }
};

} // namespace GameAppTests
