#include "pch.h"

#include "FlightTuning.h"
#include "Hud.h"
#include "MinerPanel.h"
#include "MiningTuning.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

/// An own Miner flying as _id, in _phase, with _cargoOre aboard and _hullPercent of its hull.
Game::SensedShip OwnMinerShip(Game::EntityId _id, Game::MinerPhase _phase, std::uint8_t _cargoOre, std::uint8_t _hullPercent)
{
  Game::SensedShip ship;
  ship.id = _id;
  ship.shipClass = Game::ShipClass::Miner;
  ship.ownedByYou = true;
  ship.minerPhase = _phase;
  ship.cargoOre = _cargoOre;
  ship.hullPercent = _hullPercent;
  return ship;
}

} // namespace

TEST_CLASS(MinerPanelTests)
{
public:
  TEST_METHOD(EachSlotIsARowInItsOrderADestroyedMinerIncluded)
  {
    const std::vector<Game::SensedShip> ships = {OwnMinerShip(7, Game::MinerPhase::Hauling, std::uint8_t{100}, std::uint8_t{45}),
                                                 OwnMinerShip(3, Game::MinerPhase::Mining, std::uint8_t{12}, std::uint8_t{100})};
    const std::array<Game::MinerSlot, 3> slots = {{{3u, std::uint16_t{0}}, {0u, std::uint16_t{450}}, {7u, std::uint16_t{0}}}};
    const std::vector<Game::MinerRow> rows = Game::MinerRows(slots, ships);
    Assert::AreEqual(std::size_t{3}, rows.size());

    Assert::AreEqual(Game::EntityId{3}, rows[0].shipId);
    Assert::IsTrue(rows[0].activity == Game::MinerActivity::Mining);
    Assert::AreEqual(12, rows[0].cargoOre);
    Assert::AreEqual(100, static_cast<int>(rows[0].hullPercent));

    Assert::AreEqual(Game::EntityId{0}, rows[1].shipId);
    Assert::IsTrue(rows[1].activity == Game::MinerActivity::Destroyed);
    Assert::AreEqual(450, rows[1].respawnTicks);
    Assert::AreEqual(0, rows[1].cargoOre);
    Assert::AreEqual(0, static_cast<int>(rows[1].hullPercent));

    Assert::IsTrue(rows[2].activity == Game::MinerActivity::Hauling);
    Assert::AreEqual(Game::MINER_CAPACITY, rows[2].cargoOre);
    Assert::AreEqual(45, static_cast<int>(rows[2].hullPercent));
  }

  TEST_METHOD(AShipTheSnapshotDoesNotCarryLeavesItsBarsEmpty)
  {
    const std::array<Game::MinerSlot, 1> slots = {{{9u, std::uint16_t{0}}}};
    const std::vector<Game::MinerRow> rows = Game::MinerRows(slots, {});
    Assert::AreEqual(std::size_t{1}, rows.size());
    Assert::AreEqual(Game::EntityId{9}, rows[0].shipId);
    Assert::IsTrue(rows[0].activity == Game::MinerActivity::Docked);
    Assert::AreEqual(0, static_cast<int>(rows[0].hullPercent));
    Assert::AreEqual(0, rows[0].cargoOre);
  }

  TEST_METHOD(EachActivityHasItsWordsAndTheCountdownRoundsUp)
  {
    Game::MinerRow row;
    Assert::AreEqual(std::string("Docked"), Game::FormatMinerActivity(row));
    row.activity = Game::MinerActivity::ToRock;
    Assert::AreEqual(std::string("To rock"), Game::FormatMinerActivity(row));
    row.activity = Game::MinerActivity::Mining;
    Assert::AreEqual(std::string("Mining"), Game::FormatMinerActivity(row));
    row.activity = Game::MinerActivity::Hauling;
    Assert::AreEqual(std::string("Hauling"), Game::FormatMinerActivity(row));
    row.activity = Game::MinerActivity::Destroyed;
    row.respawnTicks = Game::MINER_RESPAWN_TICKS;
    Assert::AreEqual(std::string("Destroyed 15 s"), Game::FormatMinerActivity(row));
    row.respawnTicks = 12 * Game::TICKS_PER_SECOND;
    Assert::AreEqual(std::string("Destroyed 12 s"), Game::FormatMinerActivity(row));
    row.respawnTicks = 12 * Game::TICKS_PER_SECOND - 1;
    Assert::AreEqual(std::string("Destroyed 12 s"), Game::FormatMinerActivity(row));
    row.respawnTicks = 1;
    Assert::AreEqual(std::string("Destroyed 1 s"), Game::FormatMinerActivity(row));
    row.respawnTicks = 0;
    Assert::AreEqual(std::string("Destroyed 0 s"), Game::FormatMinerActivity(row));
  }

  TEST_METHOD(OnlyAnEmptyHoldIsAnEmptyBarAndOnlyAFullOneAFullBar)
  {
    Assert::AreEqual(0, Game::HoldFillArtPixels(0, 28));
    Assert::AreEqual(1, Game::HoldFillArtPixels(1, 28));
    Assert::AreEqual(14, Game::HoldFillArtPixels(Game::MINER_CAPACITY / 2, 28));
    Assert::AreEqual(27, Game::HoldFillArtPixels(Game::MINER_CAPACITY - 4, 28));
    Assert::AreEqual(28, Game::HoldFillArtPixels(Game::MINER_CAPACITY - 1, 28));
    Assert::AreEqual(28, Game::HoldFillArtPixels(Game::MINER_CAPACITY, 28));
    Assert::AreEqual(28, Game::HoldFillArtPixels(Game::MINER_CAPACITY + 50, 28));
    Assert::AreEqual(0, Game::HoldFillArtPixels(-5, 28));
  }

  TEST_METHOD(TwoRowsMakeThePanelAsTallAsTheShipPanel)
  {
    Assert::AreEqual(0, Game::MinerPanelHeightArtPixels(0));
    Assert::AreEqual(Game::SHIP_PANEL_SIZE_ART_PIXELS.heightPixels, Game::MinerPanelHeightArtPixels(2));
    Assert::AreEqual(Game::SHIP_PANEL_SIZE_ART_PIXELS.heightPixels + Game::MINER_ROW_PITCH_ART_PIXELS, Game::MinerPanelHeightArtPixels(3));
  }

  TEST_METHOD(ThePanelStandsLeftOfTheShipPanelInWholeArtPixels)
  {
    // 1920 x 1080 at x3: 128 x 52 art pixels, 4 from the bottom and 4 left of the ship panel, which is 4 from the right.
    const Game::MinerPanelLayout layout = Game::LayoutMinerPanel({1920, 1080}, 3, 2);
    Assert::AreEqual(1920 - (4 + 160 + 4 + 128) * 3, layout.panelPixels.x);
    Assert::AreEqual(1080 - (4 + 52) * 3, layout.panelPixels.y);
    Assert::AreEqual(128 * 3, layout.panelPixels.width);
    Assert::AreEqual(52 * 3, layout.panelPixels.height);
    // Each row's band: 3 in from the panel's sides, from 3 above its bars, 11 tall, one row every 12.
    Assert::AreEqual(std::size_t{2}, layout.rowsPixels.size());
    for (std::size_t index = 0; index < layout.rowsPixels.size(); ++index)
    {
      const Neuron::PixelRect& row = layout.rowsPixels[index];
      Assert::AreEqual(layout.panelPixels.x + 3 * 3, row.x);
      Assert::AreEqual(layout.panelPixels.y + (21 + 12 * static_cast<int>(index)) * 3, row.y);
      Assert::AreEqual(122 * 3, row.width);
      Assert::AreEqual(11 * 3, row.height);
    }

    // A window no whole multiple of the scale keeps the panel on its own grid from the bottom-right corner.
    const Game::MinerPanelLayout odd = Game::LayoutMinerPanel({1366, 768}, 2, 2);
    Assert::AreEqual(1366 - 296 * 2, odd.panelPixels.x);
    Assert::AreEqual(768 - 56 * 2, odd.panelPixels.y);
    // The smallest window, 640 x 360 at x1, still has it clear of the minimap, which ends 104 art pixels from the left.
    Assert::IsTrue(Game::LayoutMinerPanel({640, 360}, 1, 2).panelPixels.x >= 104 + 4);
  }

  TEST_METHOD(NoRowsNoPanel)
  {
    const Game::MinerPanelLayout layout = Game::LayoutMinerPanel({1920, 1080}, 3, 0);
    Assert::AreEqual(0, layout.panelPixels.width);
    Assert::IsTrue(layout.rowsPixels.empty());
    Assert::IsFalse(Game::MinerRowAt(layout, {1500, 1000}).has_value());
  }

  TEST_METHOD(APointFindsTheRowWhoseBandHoldsIt)
  {
    const Game::MinerPanelLayout layout = Game::LayoutMinerPanel({1920, 1080}, 3, 2);
    const Neuron::PixelRect& first = layout.rowsPixels[0];
    const Neuron::PixelRect& second = layout.rowsPixels[1];
    Assert::AreEqual(std::size_t{0}, Game::MinerRowAt(layout, {first.x, first.y}).value_or(9));
    Assert::AreEqual(std::size_t{0}, Game::MinerRowAt(layout, {first.x + first.width - 1, first.y + first.height - 1}).value_or(9));
    Assert::AreEqual(std::size_t{1}, Game::MinerRowAt(layout, {second.x + 40, second.y + 10}).value_or(9));
    // The art pixel between the two bands, the title above them, and just past a band's right end are no row.
    Assert::IsFalse(Game::MinerRowAt(layout, {first.x + 40, first.y + first.height}).has_value());
    Assert::IsFalse(Game::MinerRowAt(layout, {first.x + 40, layout.panelPixels.y + 5}).has_value());
    Assert::IsFalse(Game::MinerRowAt(layout, {first.x + first.width, first.y + 5}).has_value());
  }
};

} // namespace GameAppTests
