// The HUD's Miners panel (Design/MVP-Mining.md §6, Design/HUD.md §10): a row for each of the player's Miners, with what it is
// doing, its hull and its hold, beside the ship panel. What the rows say and where they are; Hud draws them.
#pragma once

#include "FlightProtocol.h"
#include "IsoProjection.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Game
{

/// The panel's width, and how far below one row the next stands, in art pixels. Two rows make it as tall as the ship panel.
inline constexpr int MINER_PANEL_WIDTH_ART_PIXELS = 128;
inline constexpr int MINER_ROW_PITCH_ART_PIXELS = 12;

/// Inside the panel, in art pixels from its top-left corner: the title, the column labels on its baseline, and the first row's
/// bars. Each later row is MINER_ROW_PITCH_ART_PIXELS lower; its text stands on the line 4 below its bars' top, as the ship
/// panel's labels do.
inline constexpr Neuron::PixelPoint MINER_PANEL_TITLE_BASELINE_ART{6, 15};
inline constexpr int MINER_ACTIVITY_LEFT_ART = 6;
inline constexpr int MINER_HULL_TRACK_LEFT_ART = 56;
inline constexpr int MINER_HOLD_TRACK_LEFT_ART = 92;
inline constexpr int MINER_TRACK_LENGTH_ART = 30;
inline constexpr int MINER_TRACK_HEIGHT_ART = 5;
inline constexpr int MINER_FIRST_TRACK_TOP_ART = 24;
inline constexpr int MINER_ROW_BASELINE_BELOW_TRACK_ART = 4;

/// What a row says its Miner is doing: its phase, or that it was destroyed and is waiting to come back.
enum class MinerActivity : std::uint8_t
{
  Docked,
  ToRock,
  Mining,
  Hauling,
  Destroyed
};

/// One row of the panel: a Miner as the newest snapshot has it.
struct MinerRow
{
  EntityId shipId = 0; // the ship it flies as, which a click on the row selects; 0 while it is destroyed
  MinerActivity activity = MinerActivity::Docked;
  std::uint8_t hullPercent = 0; // of a Miner's full hull; 0 while destroyed
  int cargoOre = 0;             // in its hold, out of MINER_CAPACITY
  int respawnTicks = 0;         // while destroyed, until it is back at its berth
};

/// A row for each of _slots, in their order. A slot with a ship takes its activity, hull and hold from that ship among _ships;
/// one without is destroyed, with its countdown. A ship missing from _ships gives a row with nothing in its bars.
[[nodiscard]] std::vector<MinerRow> MinerRows(std::span<const MinerSlot> _slots, std::span<const SensedShip> _ships);

/// "Docked", "To rock", "Mining", "Hauling", or "Destroyed 12 s": the whole seconds until it is back, rounded up.
[[nodiscard]] std::string FormatMinerActivity(const MinerRow& _row);

/// How many of a bar's _lengthArtPixels a hold of _cargoOre fills, out of MINER_CAPACITY. Any ore fills a pixel, so only an
/// empty hold shows an empty bar, and only a full one a full bar.
[[nodiscard]] int HoldFillArtPixels(int _cargoOre, int _lengthArtPixels) noexcept;

/// The panel's height in art pixels for _rowCount rows: the title's band, then a row each.
[[nodiscard]] int MinerPanelHeightArtPixels(std::size_t _rowCount) noexcept;

/// The panel and its rows in window pixels.
struct MinerPanelLayout
{
  Neuron::PixelRect panelPixels;             // zero-sized while there are no rows
  std::vector<Neuron::PixelRect> rowsPixels; // each row's band, top to bottom: what is highlighted and what a click selects
};

/// The panel for _rowCount rows in a window of _windowPixels at _scale window pixels to the art pixel: hung from the bottom-right
/// corner, HUD_MARGIN_ART_PIXELS left of the ship panel and as far up from the bottom as it.
[[nodiscard]] MinerPanelLayout LayoutMinerPanel(Neuron::PixelSize _windowPixels, int _scale, std::size_t _rowCount);

/// The row whose band holds _pointPixels, if any. Between the rows, and on the panel's title and rim, there is none.
[[nodiscard]] std::optional<std::size_t> MinerRowAt(const MinerPanelLayout& _layout, Neuron::PixelPoint _pointPixels) noexcept;

/// True when _pointPixels lies inside _rect.
[[nodiscard]] bool RectContains(const Neuron::PixelRect& _rect, Neuron::PixelPoint _pointPixels) noexcept;

} // namespace Game
