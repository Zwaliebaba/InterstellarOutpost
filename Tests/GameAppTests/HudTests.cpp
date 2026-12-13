#include "pch.h"

#include "CombatTuning.h"
#include "Hud.h"
#include "Minimap.h"
#include "StationField.h"

#include <algorithm>
#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

constexpr std::uint32_t HUD_SLOT = 5;
constexpr std::uint32_t FONT_SLOT = 6;

// The HUD art's sidecar as the bake writes it for UI-Hud, cut down: the frame trimmed to 46 x 23 at the canvas's corner,
// and every piece the HUD reads.
constexpr std::string_view HUD_SIDECAR = R"({
  "version": 1, "source": "UI/UI-Hud.aseprite", "texture": "UI-Hud.dds", "textureFormat": "B8G8R8A8_UNORM",
  "textureWidth": 46, "textureHeight": 23, "canvasWidth": 48, "canvasHeight": 32,
  "cells": [{"x": 0, "y": 0, "width": 46, "height": 23}],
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
    {"name": "Emblem", "keys": [{"frame": 0, "x": 22, "y": 12, "width": 13, "height": 11}]}
  ]
})";

// The 46 Apollo colours (Design.md, "Palette"), as 0xRRGGBB.
constexpr std::array<std::uint32_t, 46> APOLLO{
  0x172038, 0x253A5E, 0x3C5E8B, 0x4F8FBA, 0x73BED3, 0xA4DDDB, 0x19332D, 0x25562E, 0x468232, 0x75A743, 0xA8CA58, 0xD0DA91,
  0x4D2B32, 0x7A4841, 0xAD7757, 0xC09473, 0xD7B594, 0xE7D5B3, 0x341C27, 0x602C2C, 0x884B2B, 0xBE772B, 0xDE9E41, 0xE8C170,
  0x241527, 0x411D31, 0x752438, 0xA53030, 0xCF573C, 0xDA863E, 0x1E1D39, 0x402751, 0x7A367B, 0xA23E8C, 0xC65197, 0xDF84A5,
  0x090A14, 0x10141F, 0x151D28, 0x202E37, 0x394A50, 0x577277, 0x819796, 0xA8B5B2, 0xC7CFCC, 0xEBEDE9};

Game::HudArt ReadTestArt()
{
  Neuron::SpriteSheet sheet;
  std::string error;
  Assert::IsTrue(Neuron::SpriteSheet::Parse(HUD_SIDECAR, sheet, error));
  Game::HudArt art;
  Assert::IsTrue(Game::ReadHudArt(sheet, HUD_SLOT, art, error));
  return art;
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

  TEST_METHOD(TheHudStaysInsideTheWindowAndInApollo)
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
    Game::HudFrame frame;
    frame.sessionTicks = 3600;
    frame.delayMs = 100;
    frame.jitterMs = 20;
    frame.ownShipWorld = Game::SHIP_START_WORLD;
    frame.otherShips = others;
    frame.viewPixels = {256, 400, 640, 360};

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
          Assert::IsTrue((instance.colorBgra >> 24) == 0xFFu);
          Assert::IsTrue(std::ranges::find(APOLLO, instance.colorBgra & 0xFFFFFFu) != APOLLO.end());
        }
        else if (instance.textureSlot == FONT_SLOT)
        {
          Assert::IsTrue(std::ranges::find(APOLLO, instance.colorBgra & 0xFFFFFFu) != APOLLO.end());
        }
        else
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
  }
};

} // namespace GameAppTests
