// The in-game HUD (Design/HUD.md, ADR-021, ADR-030): the top bar with the ore stockpile, the minimap, the own ship's panel and
// the Miners panel, and the story's objectives and comms panels (Design/Story.md §2, ADR-036), built afresh every frame as overlay
// rectangles at the standard level's whole-number scale, whatever the zoom. A click on a Miner's row selects it and one on the
// skip offer's buttons answers it; the rest is display only.
#pragma once

#include "FlightProtocol.h"
#include "GlyphAtlas.h"
#include "IsoProjection.h"
#include "MinerPanel.h"
#include "Minimap.h"
#include "OverlayBatch.h"
#include "RockView.h"
#include "SpriteSheet.h"
#include "StoryTeller.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Game
{

/// The baked HUD art, under the sprites folder.
inline constexpr std::string_view HUD_SPRITE = "UI/UI-Hud";

/// The fonts' em, in art pixels: the HUD's whole-number scale makes it window pixels (Design/HUD.md §6).
inline constexpr float HEADING_EM_ART_PIXELS = 7.0f;
inline constexpr float BODY_EM_ART_PIXELS = 5.5f;

/// Art pixels between a panel and the window's edge.
inline constexpr int HUD_MARGIN_ART_PIXELS = 4;

/// The own ship's panel, hung from the bottom-right corner (Design/HUD.md §5). The Miners panel stands to its left.
inline constexpr Neuron::PixelSize SHIP_PANEL_SIZE_ART_PIXELS{160, 52};

/// The pieces of Art/UI/UI-Hud, each read from the slice of the same name (Design.md, "UI art").
struct HudArt
{
  Neuron::OverlayArt panel;        // nine-slice
  Neuron::OverlayArt topBar;       // one column, stretched across the window
  Neuron::OverlayArt minimapFrame; // nine-slice, open in the middle
  Neuron::OverlayArt well;         // nine-slice: a bar's track, and the portrait's backing
  Neuron::OverlayArt hullFill;     // one column, stretched to the bar's fill
  Neuron::OverlayArt shieldFill;
  Neuron::OverlayArt separator;
  Neuron::OverlayArt marker;
  Neuron::OverlayArt blipOwn;
  Neuron::OverlayArt blipAlly;
  Neuron::OverlayArt blipOther;
  Neuron::OverlayArt emblem;
  Neuron::OverlayArt oreIcon;      // the top bar's ore readout
  Neuron::OverlayArt holdFill;     // one column, stretched to a Miner's hold
  Neuron::OverlayArt highlight;    // nine-slice: a selected Miner's row
  Neuron::OverlayArt blipMiner;    // an own Miner on the minimap, in the hull's steps for its faction's ramp
  Neuron::OverlayArt blipSelected; // a ring round a selected Miner's blip
};

/// Reads every piece from _sheet's first frame. False, naming the slice, if one is missing, lacks the nine-patch centre
/// it needs, or reaches outside the frame's trimmed cell.
[[nodiscard]] bool ReadHudArt(const Neuron::SpriteSheet& _sheet, std::uint32_t _textureSlot, HudArt& _outArt, std::string& _outError);

/// Which corner of the window a HUD element hangs from.
enum class HudAnchor : std::uint8_t
{
  TopLeft,
  TopRight,
  BottomLeft,
  BottomRight
};

/// The window position of the top-left corner of an element _sizeArtPixels big, _marginArtPixels in from _anchor's corner,
/// at _scale window pixels to the art pixel. Each element keeps whole art pixels from its own corner.
[[nodiscard]] Neuron::PixelPoint AnchorPixels(HudAnchor _anchor, Neuron::PixelSize _windowPixels, int _scale,
                                              Neuron::PixelPoint _marginArtPixels, Neuron::PixelSize _sizeArtPixels) noexcept;

/// The characters the HUD's text uses: printable ASCII and the plus-minus sign.
[[nodiscard]] std::u32string HudCodePoints();

/// The fonts at _scale: Segoe UI Bold for headings, Semibold for the rest.
[[nodiscard]] Neuron::FontRequest HeadingFontRequest(int _scale);
[[nodiscard]] Neuron::FontRequest BodyFontRequest(int _scale);

/// "T+ 00:12:34": the session's time, from the client ticks since it started.
[[nodiscard]] std::string FormatSessionClock(std::uint32_t _sessionTicks);

/// "Delay off (F8)", or "Delay 100 ± 20 ms (F8)": the debug delay F8 sets (MVP-Combat.md §6).
[[nodiscard]] std::string FormatDelay(std::uint64_t _delayMs, std::uint64_t _jitterMs);

/// A ship's full hull and shield in points, by class: what its percentages are of (CombatTuning.h).
[[nodiscard]] float FullHullPoints(ShipClass _shipClass) noexcept;
[[nodiscard]] float FullShieldPoints(ShipClass _shipClass) noexcept;

/// "80 / 100": _percent of _fullPoints, rounded down as the snapshot's percentage was, over the full points.
[[nodiscard]] std::string FormatPoints(std::uint8_t _percent, float _fullPoints);

/// How many of a bar's _lengthArtPixels are filled at _percent: any part of a pixel fills it, so only 0 % is empty.
[[nodiscard]] int BarFillArtPixels(std::uint8_t _percent, int _lengthArtPixels) noexcept;

/// The class's name as the panel shows it.
[[nodiscard]] std::string_view ShipClassName(ShipClass _shipClass) noexcept;

/// "Ore 1 240": the stockpile, its thousands set apart by a plain space, which the fonts' glyph set already holds.
[[nodiscard]] std::string FormatOre(std::uint32_t _ore);

/// A font the HUD draws with: its atlas and the texture slot holding it.
struct HudFont
{
  const Neuron::GlyphAtlas* atlas = nullptr;
  std::uint32_t textureSlot = 0;
};

/// What the HUD shows this frame, read from the game as the frame draws it.
struct HudFrame
{
  std::uint32_t sessionTicks = 0; // client ticks since the session started
  std::uint64_t delayMs = 0;      // F8's debug delay each way
  std::uint64_t jitterMs = 0;
  bool ownShipPresent = true;
  ShipClass ownShipClass = ShipClass::Frigate;
  Faction ownFaction = PLAYER_FACTION;
  std::uint8_t ownRampIndex = 0; // the own ship's faction ramp, for its portrait
  std::uint8_t hullPercent = 100;
  std::uint8_t shieldPercent = 100;
  Neuron::WorldVector ownShipWorld;                  // where it is drawn, or where it was lost
  std::span<const SensedShip> otherShips;            // as the delayed clock draws them
  Neuron::PixelRect viewPixels;                      // the view in projected pixels: the camera's top-left corner and the view's size
  const Neuron::SpriteSheet* ownShipSheet = nullptr; // the own ship's sprite, for its portrait
  std::uint32_t ownShipTextureSlot = 0;
  bool inSafeZone = false;                   // the own ship is inside a safe zone, where its gun holds fire: the top bar says so
  std::optional<std::uint32_t> stockpileOre; // the player's ore, once the server has said; no readout before
  std::span<const MinerRow> minerRows;       // the Miners panel's rows, from the newest snapshot; no panel without
  std::span<const DrawnRock> rocks;          // the belt, where the frame draws it
  std::span<const EntityId> selectedShipIds; // the selected Miners
  const StoryPanels* story = nullptr;        // the objectives and comms panels; neither without
};

class Hud
{
public:
  /// The minimap shows the MVP's stations (StationField.h) and the Starbase's safe zone (CombatTuning.h).
  Hud();

  void SetArt(const HudArt& _art) noexcept;

  /// Text is left out until both fonts are set.
  void SetFonts(HudFont _heading, HudFont _body) noexcept;

  /// Adds this frame's HUD to _batch, for a window of _windowPixels, at _batch's scale. Not const: the minimap's ground is
  /// kept from the frame before until the map moves by a cell, and where the panels are is kept for HitTest and MinerShipAt.
  void Build(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch);

  /// True when _windowPixels is on the top bar or a panel as the last Build laid them out: a click there is the HUD's, and
  /// does not reach the world behind it. False before the first Build.
  [[nodiscard]] bool HitTest(Neuron::PixelPoint _windowPixels) const noexcept;

  /// The Miner whose row in the Miners panel is under _windowPixels, as the last Build laid it out: what a click there
  /// selects. Nothing between the rows, off the panel, or on a destroyed Miner's row.
  [[nodiscard]] std::optional<EntityId> MinerShipAt(Neuron::PixelPoint _windowPixels) const noexcept;

  /// The skip offer's button under _windowPixels, as the last Build laid it out: what a click there chooses. Nothing while the
  /// buttons are not shown.
  [[nodiscard]] std::optional<StoryChoice> StoryChoiceAt(Neuron::PixelPoint _windowPixels) const noexcept;

private:
  struct StoryButton
  {
    Neuron::PixelRect windowPixels;
    StoryChoice choice = StoryChoice::GoOn;
  };

  void BuildTopBar(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch) const;
  void BuildMinimap(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch);
  void BuildShipPanel(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch) const;
  void BuildMinerPanel(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch);
  void BuildStoryPanels(const HudFrame& _frame, Neuron::OverlayBatch& _batch);

  /// Text in _font with its baseline's left end at _baselinePixels; returns its advance, 0 while there is no font.
  int AddText(const HudFont& _font, std::string_view _text, Neuron::PixelPoint _baselinePixels, std::uint32_t _colorBgra,
              Neuron::OverlayBatch& _batch) const;

  [[nodiscard]] int TextAdvancePixels(const HudFont& _font, std::string_view _text) const;

  HudArt m_art;
  bool m_hasArt = false;
  HudFont m_heading;
  HudFont m_body;
  std::vector<Neuron::WorldRect> m_stationsWorld;
  std::vector<ZoneOutline> m_zones;
  std::vector<MinimapRun> m_groundRuns; // the minimap's ground at m_groundOrigin
  Neuron::PixelPoint m_groundOrigin;
  bool m_hasGround = false;
  std::vector<Neuron::PixelRect> m_coveredPixels; // the top bar and every panel, as the last Build drew them
  MinerPanelLayout m_minerPanel;                  // and the Miners panel's rows
  std::vector<EntityId> m_minerRowShips;          // each row's ship, 0 for a destroyed Miner
  std::vector<Neuron::PixelRect> m_storyPixels;   // the objectives and comms panels, as the last Build drew them
  std::vector<StoryButton> m_storyButtons;        // and the skip offer's buttons
};

} // namespace Game
