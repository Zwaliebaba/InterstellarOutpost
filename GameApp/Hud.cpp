#include "pch.h"

#include "Hud.h"

#include "CombatTuning.h"
#include "FlightTuning.h"
#include "MiningTuning.h"
#include "StationField.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace Game
{

namespace
{

// The top bar (Design/HUD.md §3), in art pixels from the window's top-left or top-right corner.
constexpr Neuron::PixelPoint EMBLEM_ART{6, 1};
constexpr int TITLE_LEFT_ART = 24;
constexpr int TOP_BAR_BASELINE_ART = 9;
constexpr int SEPARATOR_TOP_ART = 2;
constexpr int SEPARATOR_GAP_ART = 6; // between a text's end and a separator, and a separator and what follows it
constexpr int MARKER_TOP_ART = 4;
constexpr int MARKER_GAP_ART = 3; // between the sector marker and its label
constexpr int ORE_ICON_TOP_ART = 3;
constexpr int ORE_ICON_GAP_ART = 3; // between the ore icon and its readout
constexpr int CLOCK_RIGHT_ART = 6;
constexpr std::string_view GAME_TITLE = "INTERSTELLAR OUTPOST";
constexpr std::string_view SECTOR_LABEL = "Sector A-17"; // the sample screen's; sectors have no names yet (Design.md §2)
// What the top bar says while the own ship is in a safe zone (Design/HUD.md §3).
constexpr std::string_view SAFE_ZONE_LABEL = "Safe zone";

// The minimap, from the bottom-left corner: the map inside a two-pixel frame.
constexpr int MINIMAP_FRAME_ART = 2;
constexpr Neuron::PixelSize MINIMAP_SIZE_ART{MINIMAP_WIDTH_CELLS + 2 * MINIMAP_FRAME_ART, MINIMAP_HEIGHT_CELLS + 2 * MINIMAP_FRAME_ART};

// The ship panel, from the bottom-right corner, and what is in it, from the panel's top-left.
constexpr Neuron::PixelSize SHIP_PANEL_SIZE_ART = SHIP_PANEL_SIZE_ART_PIXELS;
constexpr Neuron::PixelRect PORTRAIT_ART{4, 4, 52, 44};
constexpr Neuron::PixelPoint PORTRAIT_PIVOT_ART{30, 26}; // where the ship's Pivot sits in the panel
constexpr std::string_view PORTRAIT_TAG = "Idle_D49";
constexpr std::string_view PORTRAIT_PIVOT = "Pivot_D49";
constexpr Neuron::PixelPoint CLASS_NAME_BASELINE_ART{62, 15};
constexpr int BAR_LABEL_LEFT_ART = 62;
constexpr int BAR_TRACK_LEFT_ART = 86;
constexpr int BAR_TRACK_LENGTH_ART = 46;
constexpr int BAR_TRACK_HEIGHT_ART = 5;
constexpr int BAR_VALUE_RIGHT_ART = 156;
constexpr int BAR_BASELINE_BELOW_TRACK_ART = 4; // a bar's label and value sit on this line, from the track's top
constexpr int HULL_BAR_TOP_ART = 24;
constexpr int SHIELD_BAR_TOP_ART = 36;

// Text and minimap colours, from the VGA palette (Design.md, "Palette").
constexpr std::uint32_t TEXT_BRIGHT_BGRA = 0xFFE3E3E3u; // #e3e3e3
constexpr std::uint32_t TEXT_SOFT_BGRA = 0xFFCACACAu;   // #cacaca
constexpr std::uint32_t TEXT_MUTED_BGRA = 0xFF929292u;  // #929292
constexpr std::uint32_t MINIMAP_SPACE_BGRA = 0xFF000000u;
constexpr std::uint32_t MINIMAP_ZONE_BGRA = 0xFF141414u;
constexpr std::uint32_t MINIMAP_ZONE_EDGE_BGRA = 0xFF00AA00u;
constexpr std::uint32_t MINIMAP_STATION_BGRA = 0xFF717171u;
constexpr std::uint32_t MINIMAP_VIEW_BGRA = 0xFF929292u;
constexpr std::uint32_t MINIMAP_ROCK_BGRA = 0xFFB6B6B6u; // the rocks' grey, apart from every other colour on the map

// The Miners panel's words (Design/MVP-Mining.md §6).
constexpr std::string_view MINER_PANEL_TITLE = "Miners";
constexpr std::string_view MINER_HULL_LABEL = "HULL";
constexpr std::string_view MINER_HOLD_LABEL = "HOLD";

// The story's panels (Design/Story.md §2, ADR-036), one under the other below the top bar's left end, in art pixels from each
// panel's top-left. Text wraps inside the padding; each Steward's line starts a little below the one before.
constexpr int STORY_PANEL_WIDTH_ART = 180;
constexpr int STORY_PADDING_ART = 6;
constexpr int STORY_PANEL_GAP_ART = 4;
constexpr int STORY_HEADING_BASELINE_ART = 11;
constexpr int STORY_FIRST_BASELINE_ART = 22;
constexpr int STORY_LINE_PITCH_ART = 8;
constexpr int STORY_PARAGRAPH_GAP_ART = 2;
constexpr int STORY_DESCENT_ART = 6; // from the last baseline to the panel's bottom edge
constexpr int STORY_BUTTON_WIDTH_ART = 40;
constexpr int STORY_BUTTON_HEIGHT_ART = 13;
constexpr int STORY_BUTTON_GAP_ART = 4;
constexpr int STORY_BUTTON_BASELINE_ART = 9;         // from the button's top
constexpr std::uint32_t TEXT_MET_BGRA = 0xFF55FF55u; // #55ff55: a goal just met, in place of a tick the fonts lack
constexpr std::array STORY_CHOICES{StoryChoice::Skip, StoryChoice::GoOn};

constexpr wchar_t HUD_FONT_FAMILY[] = L"Segoe UI";
constexpr int HEADING_WEIGHT = 700; // bold
constexpr int BODY_WEIGHT = 600;    // semibold

std::uint32_t GroundBgra(MinimapGround _ground) noexcept
{
  switch (_ground)
  {
  case MinimapGround::SafeZone:
    return MINIMAP_ZONE_BGRA;
  case MinimapGround::SafeZoneEdge:
    return MINIMAP_ZONE_EDGE_BGRA;
  case MinimapGround::Station:
    return MINIMAP_STATION_BGRA;
  case MinimapGround::Space:
    break;
  }
  return MINIMAP_SPACE_BGRA;
}

/// A Miner at work reads brightest, one waiting at its berth softer, a destroyed one muted.
std::uint32_t ActivityBgra(MinerActivity _activity) noexcept
{
  switch (_activity)
  {
  case MinerActivity::Docked:
    return TEXT_SOFT_BGRA;
  case MinerActivity::Destroyed:
    return TEXT_MUTED_BGRA;
  case MinerActivity::ToRock:
  case MinerActivity::Mining:
  case MinerActivity::Hauling:
    break;
  }
  return TEXT_BRIGHT_BGRA;
}

/// _colorBgra with its alpha scaled by _opacity: how a line fades.
std::uint32_t Faded(std::uint32_t _colorBgra, float _opacity) noexcept
{
  const auto alpha = static_cast<std::uint32_t>(std::lround(std::clamp(_opacity, 0.0f, 1.0f) * static_cast<float>(_colorBgra >> 24)));
  return (_colorBgra & 0x00FFFFFFu) | (alpha << 24);
}

/// _artPixels from _originPixels, at _scale.
Neuron::PixelPoint At(Neuron::PixelPoint _originPixels, Neuron::PixelPoint _artPixels, int _scale) noexcept
{
  return {_originPixels.x + _artPixels.x * _scale, _originPixels.y + _artPixels.y * _scale};
}

Neuron::PixelRect AtRect(Neuron::PixelPoint _originPixels, Neuron::PixelRect _artRect, int _scale) noexcept
{
  return {_originPixels.x + _artRect.x * _scale, _originPixels.y + _artRect.y * _scale, _artRect.width * _scale, _artRect.height * _scale};
}

/// A piece by slice name, in texels of the sheet's first frame.
bool ReadPiece(const Neuron::SpriteSheet& _sheet, std::uint32_t _textureSlot, std::string_view _name, bool _needsCenter,
               Neuron::OverlayArt& _outArt, std::string& _outError)
{
  const Neuron::SpriteSlice* slice = _sheet.FindSlice(_name);
  if (slice == nullptr)
  {
    _outError = std::string(HUD_SPRITE) + " has no slice " + std::string(_name);
    return false;
  }
  if (_needsCenter && !slice->centerPixels.has_value())
  {
    _outError = std::string(HUD_SPRITE) + ": slice " + std::string(_name) + " needs a nine-patch centre";
    return false;
  }
  const Neuron::SpriteFrame& frame = _sheet.Frames().front();
  if (frame.cellIndex < 0)
  {
    _outError = std::string(HUD_SPRITE) + "'s first frame is empty";
    return false;
  }
  // The frame was trimmed to its opaque pixels; a piece has to lie inside what was kept.
  const Neuron::PixelRect& cell = _sheet.Cells()[static_cast<std::size_t>(frame.cellIndex)];
  const Neuron::PixelRect& bounds = slice->boundsPixels;
  const int left = bounds.x - frame.offsetPixels.x;
  const int top = bounds.y - frame.offsetPixels.y;
  if (left < 0 || top < 0 || left + bounds.width > cell.width || top + bounds.height > cell.height)
  {
    _outError = std::string(HUD_SPRITE) + ": slice " + std::string(_name) + " reaches outside the frame's opaque pixels";
    return false;
  }
  _outArt.textureSlot = _textureSlot;
  _outArt.texelRect = {cell.x + left, cell.y + top, bounds.width, bounds.height};
  _outArt.stretchRect = slice->centerPixels.value_or(Neuron::PixelRect{});
  return true;
}

} // namespace

bool ReadHudArt(const Neuron::SpriteSheet& _sheet, std::uint32_t _textureSlot, HudArt& _outArt, std::string& _outError)
{
  if (_sheet.Frames().empty())
  {
    _outError = std::string(HUD_SPRITE) + " has no frames";
    return false;
  }
  HudArt art;
  const struct
  {
    std::string_view name;
    Neuron::OverlayArt* piece;
    bool needsCenter;
  } pieces[] = {{"Panel", &art.panel, true},
                {"TopBar", &art.topBar, false},
                {"MinimapFrame", &art.minimapFrame, true},
                {"Well", &art.well, true},
                {"HullFill", &art.hullFill, false},
                {"ShieldFill", &art.shieldFill, false},
                {"Separator", &art.separator, false},
                {"Marker", &art.marker, false},
                {"BlipOwn", &art.blipOwn, false},
                {"BlipAlly", &art.blipAlly, false},
                {"BlipOther", &art.blipOther, false},
                {"Emblem", &art.emblem, false},
                {"OreIcon", &art.oreIcon, false},
                {"HoldFill", &art.holdFill, false},
                {"Highlight", &art.highlight, true},
                {"BlipMiner", &art.blipMiner, false},
                {"BlipSelected", &art.blipSelected, false}};
  for (const auto& piece : pieces)
  {
    if (!ReadPiece(_sheet, _textureSlot, piece.name, piece.needsCenter, *piece.piece, _outError))
    {
      return false;
    }
  }
  _outArt = art;
  return true;
}

Neuron::PixelPoint AnchorPixels(HudAnchor _anchor, Neuron::PixelSize _windowPixels, int _scale, Neuron::PixelPoint _marginArtPixels,
                                Neuron::PixelSize _sizeArtPixels) noexcept
{
  const int left = _marginArtPixels.x * _scale;
  const int top = _marginArtPixels.y * _scale;
  const int right = _windowPixels.widthPixels - (_marginArtPixels.x + _sizeArtPixels.widthPixels) * _scale;
  const int bottom = _windowPixels.heightPixels - (_marginArtPixels.y + _sizeArtPixels.heightPixels) * _scale;
  switch (_anchor)
  {
  case HudAnchor::TopRight:
    return {right, top};
  case HudAnchor::BottomLeft:
    return {left, bottom};
  case HudAnchor::BottomRight:
    return {right, bottom};
  case HudAnchor::TopLeft:
    break;
  }
  return {left, top};
}

std::u32string HudCodePoints()
{
  std::u32string codePoints;
  for (char32_t codePoint = U' '; codePoint <= U'~'; ++codePoint)
  {
    codePoints.push_back(codePoint);
  }
  codePoints.push_back(U'\u00B1');
  return codePoints;
}

Neuron::FontRequest HeadingFontRequest(int _scale)
{
  return {HUD_FONT_FAMILY, HEADING_WEIGHT, HEADING_EM_ART_PIXELS * static_cast<float>(std::max(1, _scale)), HudCodePoints()};
}

Neuron::FontRequest BodyFontRequest(int _scale)
{
  return {HUD_FONT_FAMILY, BODY_WEIGHT, BODY_EM_ART_PIXELS * static_cast<float>(std::max(1, _scale)), HudCodePoints()};
}

std::string FormatSessionClock(std::uint32_t _sessionTicks)
{
  const std::uint32_t seconds = _sessionTicks / static_cast<std::uint32_t>(TICKS_PER_SECOND);
  return std::format("T+ {:02}:{:02}:{:02}", seconds / 3600, seconds / 60 % 60, seconds % 60);
}

std::string FormatDelay(std::uint64_t _delayMs, std::uint64_t _jitterMs)
{
  if (_delayMs == 0)
  {
    return "Delay off (F8)";
  }
  // The plus-minus sign spelled as its UTF-8 bytes, whatever character set the compiler reads the source in.
  return std::format("Delay {} \xC2\xB1 {} ms (F8)", _delayMs, _jitterMs);
}

float FullHullPoints(ShipClass _shipClass) noexcept
{
  switch (_shipClass)
  {
  case ShipClass::Destroyer:
    return DRONE_HULL;
  case ShipClass::Miner:
    return MINER_HULL;
  case ShipClass::Frigate:
    break;
  }
  return FRIGATE_HULL;
}

float FullShieldPoints(ShipClass _shipClass) noexcept
{
  switch (_shipClass)
  {
  case ShipClass::Destroyer:
    return DRONE_SHIELD;
  case ShipClass::Miner:
    return MINER_SHIELD;
  case ShipClass::Frigate:
    break;
  }
  return FRIGATE_SHIELD;
}

std::string FormatPoints(std::uint8_t _percent, float _fullPoints)
{
  const auto full = static_cast<int>(std::floor(_fullPoints));
  const int points = std::min(full, static_cast<int>(std::floor(static_cast<float>(_percent) * _fullPoints / 100.0f)));
  return std::format("{} / {}", points, full);
}

int BarFillArtPixels(std::uint8_t _percent, int _lengthArtPixels) noexcept
{
  const int percent = std::min<int>(_percent, 100);
  return (percent * _lengthArtPixels + 99) / 100;
}

std::string_view ShipClassName(ShipClass _shipClass) noexcept
{
  switch (_shipClass)
  {
  case ShipClass::Destroyer:
    return "Destroyer";
  case ShipClass::Miner:
    return "Miner";
  case ShipClass::Frigate:
    break;
  }
  return "Frigate";
}

std::string FormatOre(std::uint32_t _ore)
{
  std::string digits = std::to_string(_ore);
  for (std::size_t groupStart = digits.size(); groupStart > 3; groupStart -= 3)
  {
    digits.insert(groupStart - 3, 1, ' ');
  }
  return "Ore " + digits;
}

Hud::Hud()
{
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    m_stationsWorld.push_back(FootprintWorld(placement));
    if (placement.spritePath == STARBASE_SPRITE_PATH)
    {
      m_zones.push_back({FootprintWorld(placement), SAFE_ZONE_TILES});
    }
  }
}

void Hud::SetArt(const HudArt& _art) noexcept
{
  m_art = _art;
  m_hasArt = true;
}

void Hud::SetFonts(HudFont _heading, HudFont _body) noexcept
{
  m_heading = _heading;
  m_body = _body;
}

void Hud::Build(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch)
{
  if (!m_hasArt)
  {
    return;
  }
  BuildTopBar(_frame, _windowPixels, _batch);
  BuildMinimap(_frame, _windowPixels, _batch);
  BuildShipPanel(_frame, _windowPixels, _batch);
  BuildMinerPanel(_frame, _windowPixels, _batch);
  BuildStoryPanels(_frame, _batch);

  // What a click lands on: the top bar and every panel.
  const int scale = _batch.Scale();
  const auto cornerPixels = [&_windowPixels, scale](HudAnchor _anchor, Neuron::PixelSize _sizeArt)
  {
    const Neuron::PixelPoint topLeft =
      AnchorPixels(_anchor, _windowPixels, scale, {HUD_MARGIN_ART_PIXELS, HUD_MARGIN_ART_PIXELS}, _sizeArt);
    return Neuron::PixelRect{topLeft.x, topLeft.y, _sizeArt.widthPixels * scale, _sizeArt.heightPixels * scale};
  };
  m_coveredPixels = {{0, 0, _windowPixels.widthPixels, m_art.topBar.texelRect.height * scale},
                     cornerPixels(HudAnchor::BottomLeft, MINIMAP_SIZE_ART),
                     cornerPixels(HudAnchor::BottomRight, SHIP_PANEL_SIZE_ART),
                     m_minerPanel.panelPixels};
  m_coveredPixels.insert(m_coveredPixels.end(), m_storyPixels.begin(), m_storyPixels.end());
}

bool Hud::HitTest(Neuron::PixelPoint _windowPixels) const noexcept
{
  return std::ranges::any_of(m_coveredPixels,
                             [_windowPixels](const Neuron::PixelRect& _rect) { return RectContains(_rect, _windowPixels); });
}

std::optional<EntityId> Hud::MinerShipAt(Neuron::PixelPoint _windowPixels) const noexcept
{
  const std::optional<std::size_t> row = MinerRowAt(m_minerPanel, _windowPixels);
  if (!row.has_value() || *row >= m_minerRowShips.size() || m_minerRowShips[*row] == 0)
  {
    return std::nullopt;
  }
  return m_minerRowShips[*row];
}

std::optional<StoryChoice> Hud::StoryChoiceAt(Neuron::PixelPoint _windowPixels) const noexcept
{
  const auto button = std::ranges::find_if(m_storyButtons, [_windowPixels](const StoryButton& _button)
                                           { return RectContains(_button.windowPixels, _windowPixels); });
  return button != m_storyButtons.end() ? std::optional(button->choice) : std::nullopt;
}

int Hud::AddText(const HudFont& _font, std::string_view _text, Neuron::PixelPoint _baselinePixels, std::uint32_t _colorBgra,
                 Neuron::OverlayBatch& _batch) const
{
  if (_font.atlas == nullptr)
  {
    return 0;
  }
  return _batch.AddText(*_font.atlas, _font.textureSlot, _text, _baselinePixels, _colorBgra);
}

int Hud::TextAdvancePixels(const HudFont& _font, std::string_view _text) const
{
  return _font.atlas != nullptr ? _font.atlas->AdvancePixels(_text) : 0;
}

void Hud::BuildTopBar(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch) const
{
  const int scale = _batch.Scale();
  _batch.AddStretched(m_art.topBar, {0, 0, _windowPixels.widthPixels, m_art.topBar.texelRect.height * scale});
  _batch.AddArt(m_art.emblem, At({}, EMBLEM_ART, scale));

  // Left: the game's name, a separator, and the sector. Each follows the text before it, on the art-pixel grid.
  const int baseline = TOP_BAR_BASELINE_ART * scale;
  const int titleEnd =
    TITLE_LEFT_ART * scale + AddText(m_heading, GAME_TITLE, {TITLE_LEFT_ART * scale, baseline}, TEXT_BRIGHT_BGRA, _batch);
  const int separatorArt = (titleEnd + scale - 1) / scale + SEPARATOR_GAP_ART;
  _batch.AddArt(m_art.separator, {separatorArt * scale, SEPARATOR_TOP_ART * scale});
  const int markerArt = separatorArt + SEPARATOR_GAP_ART;
  _batch.AddArt(m_art.marker, {markerArt * scale, MARKER_TOP_ART * scale});
  const int sectorLeft = (markerArt + m_art.marker.texelRect.width + MARKER_GAP_ART) * scale;
  const int sectorEnd = sectorLeft + AddText(m_body, SECTOR_LABEL, {sectorLeft, baseline}, TEXT_SOFT_BGRA, _batch);

  // Then, while the own ship is in a safe zone, the label that says its gun holds fire, behind a separator of its own.
  int labelsEnd = sectorEnd;
  if (_frame.inSafeZone)
  {
    const int zoneSeparatorArt = (sectorEnd + scale - 1) / scale + SEPARATOR_GAP_ART;
    _batch.AddArt(m_art.separator, {zoneSeparatorArt * scale, SEPARATOR_TOP_ART * scale});
    const int zoneLeft = (zoneSeparatorArt + SEPARATOR_GAP_ART) * scale;
    labelsEnd = zoneLeft + AddText(m_body, SAFE_ZONE_LABEL, {zoneLeft, baseline}, TEXT_BRIGHT_BGRA, _batch);
  }

  // Then the ore, behind a separator of its own, once the server has said how much there is (Design/MVP-Mining.md §6).
  if (_frame.stockpileOre.has_value())
  {
    const int oreSeparatorArt = (labelsEnd + scale - 1) / scale + SEPARATOR_GAP_ART;
    _batch.AddArt(m_art.separator, {oreSeparatorArt * scale, SEPARATOR_TOP_ART * scale});
    const int iconArt = oreSeparatorArt + SEPARATOR_GAP_ART;
    _batch.AddArt(m_art.oreIcon, {iconArt * scale, ORE_ICON_TOP_ART * scale});
    AddText(m_body, FormatOre(*_frame.stockpileOre), {(iconArt + m_art.oreIcon.texelRect.width + ORE_ICON_GAP_ART) * scale, baseline},
            TEXT_BRIGHT_BGRA, _batch);
  }

  // Right: the session clock against the edge, a separator, and the debug delay before it, counted from the right edge.
  const std::string clock = FormatSessionClock(_frame.sessionTicks);
  const int clockWidth = TextAdvancePixels(m_body, clock);
  const int right = _windowPixels.widthPixels;
  AddText(m_body, clock, {right - CLOCK_RIGHT_ART * scale - clockWidth, baseline}, TEXT_BRIGHT_BGRA, _batch);
  const int separatorFromRightArt = (CLOCK_RIGHT_ART * scale + clockWidth + scale - 1) / scale + SEPARATOR_GAP_ART + 1;
  _batch.AddArt(m_art.separator, {right - separatorFromRightArt * scale, SEPARATOR_TOP_ART * scale});
  const std::string delay = FormatDelay(_frame.delayMs, _frame.jitterMs);
  AddText(m_body, delay, {right - (separatorFromRightArt + SEPARATOR_GAP_ART) * scale - TextAdvancePixels(m_body, delay), baseline},
          TEXT_MUTED_BGRA, _batch);
}

void Hud::BuildMinimap(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch)
{
  const int scale = _batch.Scale();
  const Neuron::PixelPoint frameTopLeft =
    AnchorPixels(HudAnchor::BottomLeft, _windowPixels, scale, {HUD_MARGIN_ART_PIXELS, HUD_MARGIN_ART_PIXELS}, MINIMAP_SIZE_ART);
  const Neuron::PixelPoint mapTopLeft = At(frameTopLeft, {MINIMAP_FRAME_ART, MINIMAP_FRAME_ART}, scale);
  const auto cellRect = [mapTopLeft, scale](int _column, int _row, int _widthCells, int _heightCells)
  { return AtRect(mapTopLeft, {_column, _row, _widthCells, _heightCells}, scale); };

  // The ground: space, the safe zone with its edge, and the stations. It changes only when the map moves by a cell.
  const Neuron::PixelPoint origin = MinimapOriginPixels(_frame.ownShipWorld);
  if (!m_hasGround || !(origin == m_groundOrigin))
  {
    m_groundRuns = MinimapRuns(ComputeMinimapGround(origin, m_stationsWorld, m_zones));
    m_groundOrigin = origin;
    m_hasGround = true;
  }
  for (const MinimapRun& run : m_groundRuns)
  {
    _batch.AddSolid(cellRect(run.firstColumnCells, run.rowCells, run.lengthCells, 1), GroundBgra(run.ground));
  }

  // The belt's rocks, each a square dot about its sprite's size, cut off at the map's edge as the ground is.
  for (const DrawnRock& rock : _frame.rocks)
  {
    const Neuron::PixelPoint cell = MinimapCell(Neuron::Project(rock.positionWorld), origin);
    const int sideCells = RockDotCells(rock.size);
    const Neuron::PixelRect dot = ClipToMinimap({cell.x - sideCells / 2, cell.y - sideCells / 2, sideCells, sideCells});
    if (dot.width > 0)
    {
      _batch.AddSolid(cellRect(dot.x, dot.y, dot.width, dot.height), MINIMAP_ROCK_BGRA);
    }
  }

  // The view's outline, as much of it as is on the map.
  const Neuron::PixelRect view = MinimapRect(_frame.viewPixels, origin);
  const int firstColumn = std::max(view.x, 0);
  const int lastColumn = std::min(view.x + view.width - 1, MINIMAP_WIDTH_CELLS - 1);
  const int firstRow = std::max(view.y, 0);
  const int lastRow = std::min(view.y + view.height - 1, MINIMAP_HEIGHT_CELLS - 1);
  if (firstColumn <= lastColumn && firstRow <= lastRow)
  {
    for (const int row : {view.y, view.y + view.height - 1})
    {
      if (row >= 0 && row < MINIMAP_HEIGHT_CELLS)
      {
        _batch.AddSolid(cellRect(firstColumn, row, lastColumn - firstColumn + 1, 1), MINIMAP_VIEW_BGRA);
      }
    }
    for (const int column : {view.x, view.x + view.width - 1})
    {
      if (column >= 0 && column < MINIMAP_WIDTH_CELLS)
      {
        _batch.AddSolid(cellRect(column, firstRow, 1, lastRow - firstRow + 1), MINIMAP_VIEW_BGRA);
      }
    }
  }

  // The ships: the others, by side, the own Miners in their faction's ramp with a ring round each selected one, then the own
  // ship over them. A blip that would cross the map's edge is left out.
  const auto addBlip =
    [&_batch, mapTopLeft, origin, scale](const Neuron::OverlayArt& _blip, Neuron::WorldVector _positionWorld, std::uint8_t _rampIndex = 0)
  {
    const Neuron::PixelPoint cell = MinimapCell(Neuron::Project(_positionWorld), origin);
    const Neuron::PixelPoint topLeft{cell.x - _blip.texelRect.width / 2, cell.y - _blip.texelRect.height / 2};
    if (topLeft.x >= 0 && topLeft.y >= 0 && topLeft.x + _blip.texelRect.width <= MINIMAP_WIDTH_CELLS &&
        topLeft.y + _blip.texelRect.height <= MINIMAP_HEIGHT_CELLS)
    {
      _batch.AddArt(_blip, At(mapTopLeft, topLeft, scale), _rampIndex);
    }
  };
  for (const SensedShip& ship : _frame.otherShips)
  {
    if (ship.ownedByYou && ship.shipClass == ShipClass::Miner)
    {
      addBlip(m_art.blipMiner, ship.positionWorld, _frame.ownRampIndex);
      if (std::ranges::find(_frame.selectedShipIds, ship.id) != _frame.selectedShipIds.end())
      {
        addBlip(m_art.blipSelected, ship.positionWorld);
      }
      continue;
    }
    addBlip(ship.faction == _frame.ownFaction ? m_art.blipAlly : m_art.blipOther, ship.positionWorld);
  }
  if (_frame.ownShipPresent)
  {
    addBlip(m_art.blipOwn, _frame.ownShipWorld);
  }

  _batch.AddNineSlice(m_art.minimapFrame, AtRect(frameTopLeft, {0, 0, MINIMAP_SIZE_ART.widthPixels, MINIMAP_SIZE_ART.heightPixels}, scale));
}

void Hud::BuildShipPanel(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch) const
{
  const int scale = _batch.Scale();
  const Neuron::PixelPoint panel =
    AnchorPixels(HudAnchor::BottomRight, _windowPixels, scale, {HUD_MARGIN_ART_PIXELS, HUD_MARGIN_ART_PIXELS}, SHIP_PANEL_SIZE_ART);
  _batch.AddNineSlice(m_art.panel, AtRect(panel, {0, 0, SHIP_PANEL_SIZE_ART.widthPixels, SHIP_PANEL_SIZE_ART.heightPixels}, scale));
  _batch.AddNineSlice(m_art.well, AtRect(panel, PORTRAIT_ART, scale));

  // The ship itself, in its faction's colours, its Pivot on the portrait's centre. Gone while it is lost.
  if (_frame.ownShipPresent && _frame.ownShipSheet != nullptr)
  {
    const Neuron::SpriteSheet& sheet = *_frame.ownShipSheet;
    const Neuron::SpriteTag* tag = sheet.FindTag(PORTRAIT_TAG);
    const Neuron::SpriteSlice* pivot = sheet.FindSlice(PORTRAIT_PIVOT);
    if (tag != nullptr && pivot != nullptr && tag->firstFrame < sheet.Frames().size())
    {
      const Neuron::SpriteFrame& frame = sheet.Frames()[tag->firstFrame];
      if (frame.cellIndex >= 0)
      {
        const Neuron::PixelRect& cell = sheet.Cells()[static_cast<std::size_t>(frame.cellIndex)];
        const Neuron::PixelPoint topLeftArt{PORTRAIT_PIVOT_ART.x - pivot->boundsPixels.x + frame.offsetPixels.x,
                                            PORTRAIT_PIVOT_ART.y - pivot->boundsPixels.y + frame.offsetPixels.y};
        _batch.AddArt({_frame.ownShipTextureSlot, cell, {}}, At(panel, topLeftArt, scale), _frame.ownRampIndex);
      }
    }
  }

  AddText(m_heading, ShipClassName(_frame.ownShipClass), At(panel, CLASS_NAME_BASELINE_ART, scale), TEXT_BRIGHT_BGRA, _batch);

  const auto addBar = [this, &_batch, panel, scale](int _topArt, std::string_view _label, const Neuron::OverlayArt& _fill,
                                                    std::uint8_t _percent, float _fullPoints)
  {
    const int baselineArt = _topArt + BAR_BASELINE_BELOW_TRACK_ART;
    AddText(m_body, _label, At(panel, {BAR_LABEL_LEFT_ART, baselineArt}, scale), TEXT_MUTED_BGRA, _batch);
    _batch.AddNineSlice(m_art.well, AtRect(panel, {BAR_TRACK_LEFT_ART, _topArt, BAR_TRACK_LENGTH_ART, BAR_TRACK_HEIGHT_ART}, scale));
    // The fill sits inside the track's one-pixel rim.
    const int filled = BarFillArtPixels(_percent, BAR_TRACK_LENGTH_ART - 2);
    _batch.AddStretched(_fill, AtRect(panel, {BAR_TRACK_LEFT_ART + 1, _topArt + 1, filled, BAR_TRACK_HEIGHT_ART - 2}, scale));
    const std::string value = FormatPoints(_percent, _fullPoints);
    const Neuron::PixelPoint valueRight = At(panel, {BAR_VALUE_RIGHT_ART, baselineArt}, scale);
    AddText(m_body, value, {valueRight.x - TextAdvancePixels(m_body, value), valueRight.y}, TEXT_BRIGHT_BGRA, _batch);
  };
  const std::uint8_t hull = _frame.ownShipPresent ? _frame.hullPercent : std::uint8_t{0};
  const std::uint8_t shield = _frame.ownShipPresent ? _frame.shieldPercent : std::uint8_t{0};
  addBar(HULL_BAR_TOP_ART, "HULL", m_art.hullFill, hull, FullHullPoints(_frame.ownShipClass));
  addBar(SHIELD_BAR_TOP_ART, "SHIELD", m_art.shieldFill, shield, FullShieldPoints(_frame.ownShipClass));
}

void Hud::BuildMinerPanel(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch)
{
  const int scale = _batch.Scale();
  m_minerPanel = LayoutMinerPanel(_windowPixels, scale, _frame.minerRows.size());
  m_minerRowShips.clear();
  if (_frame.minerRows.empty())
  {
    return;
  }
  const Neuron::PixelRect& panelRect = m_minerPanel.panelPixels;
  const Neuron::PixelPoint panel{panelRect.x, panelRect.y};
  _batch.AddNineSlice(m_art.panel, panelRect);
  AddText(m_heading, MINER_PANEL_TITLE, At(panel, MINER_PANEL_TITLE_BASELINE_ART, scale), TEXT_BRIGHT_BGRA, _batch);
  AddText(m_body, MINER_HULL_LABEL, At(panel, {MINER_HULL_TRACK_LEFT_ART, MINER_PANEL_TITLE_BASELINE_ART.y}, scale), TEXT_MUTED_BGRA,
          _batch);
  AddText(m_body, MINER_HOLD_LABEL, At(panel, {MINER_HOLD_TRACK_LEFT_ART, MINER_PANEL_TITLE_BASELINE_ART.y}, scale), TEXT_MUTED_BGRA,
          _batch);

  // A bar: its well, and the fill inside the well's one-pixel rim.
  const auto addBar = [this, &_batch, panel, scale](int _leftArt, int _topArt, const Neuron::OverlayArt& _fill, int _filledArt)
  {
    _batch.AddNineSlice(m_art.well, AtRect(panel, {_leftArt, _topArt, MINER_TRACK_LENGTH_ART, MINER_TRACK_HEIGHT_ART}, scale));
    _batch.AddStretched(_fill, AtRect(panel, {_leftArt + 1, _topArt + 1, _filledArt, MINER_TRACK_HEIGHT_ART - 2}, scale));
  };
  for (std::size_t index = 0; index < _frame.minerRows.size(); ++index)
  {
    const MinerRow& row = _frame.minerRows[index];
    m_minerRowShips.push_back(row.shipId);
    if (row.shipId != 0 && std::ranges::find(_frame.selectedShipIds, row.shipId) != _frame.selectedShipIds.end())
    {
      _batch.AddNineSlice(m_art.highlight, m_minerPanel.rowsPixels[index]);
    }
    const int trackTopArt = MINER_FIRST_TRACK_TOP_ART + static_cast<int>(index) * MINER_ROW_PITCH_ART_PIXELS;
    AddText(m_body, FormatMinerActivity(row), At(panel, {MINER_ACTIVITY_LEFT_ART, trackTopArt + MINER_ROW_BASELINE_BELOW_TRACK_ART}, scale),
            ActivityBgra(row.activity), _batch);
    addBar(MINER_HULL_TRACK_LEFT_ART, trackTopArt, m_art.hullFill, BarFillArtPixels(row.hullPercent, MINER_TRACK_LENGTH_ART - 2));
    addBar(MINER_HOLD_TRACK_LEFT_ART, trackTopArt, m_art.holdFill, HoldFillArtPixels(row.cargoOre, MINER_TRACK_LENGTH_ART - 2));
  }
}

void Hud::BuildStoryPanels(const HudFrame& _frame, Neuron::OverlayBatch& _batch)
{
  m_storyPixels.clear();
  m_storyButtons.clear();
  if (_frame.story == nullptr || !_frame.story->shown)
  {
    return;
  }
  const StoryPanels& story = *_frame.story;
  const int scale = _batch.Scale();
  const int textWidthPixels = (STORY_PANEL_WIDTH_ART - 2 * STORY_PADDING_ART) * scale;
  const auto measure = [this](std::string_view _text) { return TextAdvancePixels(m_body, _text); };

  // Each panel is laid out first, as the art-pixel baselines of its text, so its height is known before its backing is drawn.
  struct PlacedText
  {
    std::string_view text;
    int baselineArt = 0;
    std::uint32_t colorBgra = TEXT_BRIGHT_BGRA;
  };
  const auto place = [&](std::string_view _text, int& _baselineArt, std::uint32_t _colorBgra, std::vector<PlacedText>& _outPlaced)
  {
    for (const std::string_view line : WrapWords(_text, textWidthPixels, measure))
    {
      _outPlaced.push_back({line, _baselineArt, _colorBgra});
      _baselineArt += STORY_LINE_PITCH_ART;
    }
  };
  const auto drawPanel = [&](Neuron::PixelPoint _topLeft, int _heightArt, std::string_view _heading, std::span<const PlacedText> _placed)
  {
    const Neuron::PixelRect rect = AtRect(_topLeft, {0, 0, STORY_PANEL_WIDTH_ART, _heightArt}, scale);
    _batch.AddNineSlice(m_art.panel, rect);
    m_storyPixels.push_back(rect);
    AddText(m_heading, _heading, At(_topLeft, {STORY_PADDING_ART, STORY_HEADING_BASELINE_ART}, scale), TEXT_BRIGHT_BGRA, _batch);
    for (const PlacedText& placed : _placed)
    {
      AddText(m_body, placed.text, At(_topLeft, {STORY_PADDING_ART, placed.baselineArt}, scale), placed.colorBgra, _batch);
    }
  };

  // Objectives: the chapter, the goal, and its hint once it is due.
  std::vector<PlacedText> objectives;
  int baselineArt = STORY_FIRST_BASELINE_ART;
  if (!story.goal.empty())
  {
    place(story.goal, baselineArt, Faded(story.goalMet ? TEXT_MET_BGRA : TEXT_BRIGHT_BGRA, story.goalOpacity), objectives);
  }
  if (!story.hint.empty())
  {
    place(story.hint, baselineArt, TEXT_MUTED_BGRA, objectives);
  }
  const int objectivesHeightArt =
    objectives.empty() ? STORY_HEADING_BASELINE_ART + STORY_DESCENT_ART : baselineArt - STORY_LINE_PITCH_ART + STORY_DESCENT_ART;
  const Neuron::PixelPoint objectivesTopLeft{HUD_MARGIN_ART_PIXELS * scale,
                                             (m_art.topBar.texelRect.height + HUD_MARGIN_ART_PIXELS) * scale};
  drawPanel(objectivesTopLeft, objectivesHeightArt, story.chapter, objectives);

  // Comms: the Steward's lines, each fading on its own, and the skip offer's buttons under them.
  if (story.lines.empty() && !story.offerShown)
  {
    return;
  }
  std::vector<PlacedText> comms;
  baselineArt = STORY_FIRST_BASELINE_ART;
  for (const CommsLine& line : story.lines)
  {
    place(line.text, baselineArt, Faded(TEXT_SOFT_BGRA, line.opacity), comms);
    baselineArt += STORY_PARAGRAPH_GAP_ART;
  }
  const int textBottomArt = comms.empty() ? STORY_HEADING_BASELINE_ART : baselineArt - STORY_LINE_PITCH_ART - STORY_PARAGRAPH_GAP_ART;
  const int buttonsTopArt = textBottomArt + STORY_DESCENT_ART;
  const int commsHeightArt = story.offerShown ? buttonsTopArt + STORY_BUTTON_HEIGHT_ART + STORY_PADDING_ART : buttonsTopArt;
  const Neuron::PixelPoint commsTopLeft{objectivesTopLeft.x, objectivesTopLeft.y + (objectivesHeightArt + STORY_PANEL_GAP_ART) * scale};
  drawPanel(commsTopLeft, commsHeightArt, CommsTitle(), comms);
  if (!story.offerShown)
  {
    return;
  }
  int buttonLeftArt = STORY_PADDING_ART;
  for (const StoryChoice choice : STORY_CHOICES)
  {
    const Neuron::PixelRect rect =
      AtRect(commsTopLeft, {buttonLeftArt, buttonsTopArt, STORY_BUTTON_WIDTH_ART, STORY_BUTTON_HEIGHT_ART}, scale);
    _batch.AddNineSlice(m_art.well, rect);
    m_storyButtons.push_back({rect, choice});
    const std::string_view label = StoryChoiceLabel(choice);
    AddText(m_body, label, {rect.x + (rect.width - TextAdvancePixels(m_body, label)) / 2, rect.y + STORY_BUTTON_BASELINE_ART * scale},
            TEXT_BRIGHT_BGRA, _batch);
    buttonLeftArt += STORY_BUTTON_WIDTH_ART + STORY_BUTTON_GAP_ART;
  }
}

} // namespace Game
