#include "pch.h"

#include "MinerPanel.h"

#include "FlightTuning.h"
#include "Hud.h"
#include "MiningTuning.h"

#include <algorithm>
#include <format>

namespace Game
{

namespace
{

/// A row's band inside the panel, in art pixels: from 3 above its bars to 3 below them, clear of the panel's rim, with one
/// art pixel between one row's band and the next.
constexpr int ROW_LEFT_ART = 3;
constexpr int ROW_ABOVE_TRACK_ART = 3;
constexpr int ROW_HEIGHT_ART = MINER_ROW_PITCH_ART_PIXELS - 1;

/// Below the last row's band, to the panel's bottom edge.
constexpr int PANEL_FOOT_ART = 4;

[[nodiscard]] MinerActivity ActivityOf(MinerPhase _phase) noexcept
{
  switch (_phase)
  {
  case MinerPhase::ToRock:
    return MinerActivity::ToRock;
  case MinerPhase::Mining:
    return MinerActivity::Mining;
  case MinerPhase::Hauling:
    return MinerActivity::Hauling;
  case MinerPhase::Docked:
    break;
  }
  return MinerActivity::Docked;
}

} // namespace

std::vector<MinerRow> MinerRows(std::span<const MinerSlot> _slots, std::span<const SensedShip> _ships)
{
  std::vector<MinerRow> rows;
  rows.reserve(_slots.size());
  for (const MinerSlot& slot : _slots)
  {
    MinerRow& row = rows.emplace_back();
    row.shipId = slot.shipId;
    if (slot.shipId == 0)
    {
      row.activity = MinerActivity::Destroyed;
      row.respawnTicks = slot.respawnTicks;
      continue;
    }
    const auto ship = std::ranges::find(_ships, slot.shipId, &SensedShip::id);
    if (ship != _ships.end())
    {
      row.activity = ActivityOf(ship->minerPhase);
      row.hullPercent = ship->hullPercent;
      row.cargoOre = ship->cargoOre;
    }
  }
  return rows;
}

std::string FormatMinerActivity(const MinerRow& _row)
{
  switch (_row.activity)
  {
  case MinerActivity::ToRock:
    return "To rock";
  case MinerActivity::Mining:
    return "Mining";
  case MinerActivity::Hauling:
    return "Hauling";
  case MinerActivity::Destroyed:
    return std::format("Destroyed {} s", (std::max(_row.respawnTicks, 0) + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND);
  case MinerActivity::Docked:
    break;
  }
  return "Docked";
}

int HoldFillArtPixels(int _cargoOre, int _lengthArtPixels) noexcept
{
  const int cargoOre = std::clamp(_cargoOre, 0, MINER_CAPACITY);
  return (cargoOre * _lengthArtPixels + MINER_CAPACITY - 1) / MINER_CAPACITY;
}

int MinerPanelHeightArtPixels(std::size_t _rowCount) noexcept
{
  if (_rowCount == 0)
  {
    return 0;
  }
  return MINER_FIRST_TRACK_TOP_ART + static_cast<int>(_rowCount) * MINER_ROW_PITCH_ART_PIXELS + PANEL_FOOT_ART;
}

MinerPanelLayout LayoutMinerPanel(Neuron::PixelSize _windowPixels, int _scale, std::size_t _rowCount)
{
  MinerPanelLayout layout;
  if (_rowCount == 0)
  {
    return layout;
  }
  const int scale = std::max(1, _scale);
  const Neuron::PixelSize sizeArt{MINER_PANEL_WIDTH_ART_PIXELS, MinerPanelHeightArtPixels(_rowCount)};
  const Neuron::PixelPoint topLeft =
    AnchorPixels(HudAnchor::BottomRight, _windowPixels, scale,
                 {HUD_MARGIN_ART_PIXELS + SHIP_PANEL_SIZE_ART_PIXELS.widthPixels + HUD_MARGIN_ART_PIXELS, HUD_MARGIN_ART_PIXELS}, sizeArt);
  layout.panelPixels = {topLeft.x, topLeft.y, sizeArt.widthPixels * scale, sizeArt.heightPixels * scale};
  layout.rowsPixels.reserve(_rowCount);
  for (std::size_t index = 0; index < _rowCount; ++index)
  {
    const int topArt = MINER_FIRST_TRACK_TOP_ART - ROW_ABOVE_TRACK_ART + static_cast<int>(index) * MINER_ROW_PITCH_ART_PIXELS;
    layout.rowsPixels.push_back({topLeft.x + ROW_LEFT_ART * scale, topLeft.y + topArt * scale,
                                 (MINER_PANEL_WIDTH_ART_PIXELS - 2 * ROW_LEFT_ART) * scale, ROW_HEIGHT_ART * scale});
  }
  return layout;
}

std::optional<std::size_t> MinerRowAt(const MinerPanelLayout& _layout, Neuron::PixelPoint _pointPixels) noexcept
{
  for (std::size_t index = 0; index < _layout.rowsPixels.size(); ++index)
  {
    if (RectContains(_layout.rowsPixels[index], _pointPixels))
    {
      return index;
    }
  }
  return std::nullopt;
}

bool RectContains(const Neuron::PixelRect& _rect, Neuron::PixelPoint _pointPixels) noexcept
{
  return _pointPixels.x >= _rect.x && _pointPixels.x < _rect.x + _rect.width && _pointPixels.y >= _rect.y &&
         _pointPixels.y < _rect.y + _rect.height;
}

} // namespace Game
