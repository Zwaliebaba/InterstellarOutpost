// The in-game HUD (Design/HUD.md, ADR-021): the top bar, the minimap and the own ship's panel, built afresh every frame as
// overlay rectangles at the standard level's whole-number scale, whatever the zoom. Display only.
#pragma once

#include "FlightProtocol.h"
#include "GlyphAtlas.h"
#include "IsoProjection.h"
#include "Minimap.h"
#include "OverlayBatch.h"
#include "SpriteSheet.h"

#include <cstdint>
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
  /// kept from the frame before until the map moves by a cell.
  void Build(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch);

private:
  void BuildTopBar(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch) const;
  void BuildMinimap(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch);
  void BuildShipPanel(const HudFrame& _frame, Neuron::PixelSize _windowPixels, Neuron::OverlayBatch& _batch) const;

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
};

} // namespace Game
