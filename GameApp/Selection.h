// The player's selected Miners, what the mouse's buttons do to them (Design/MVP-Mining.md §5; ADR-028), and the art that
// shows them: a bracket round each selected Miner, and a marker where an order was given.
#pragma once

#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "Mouse.h"
#include "Picking.h"
#include "SpriteSheet.h"
#include "ViewLayout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Game
{

/// Which of the player's own Miners are selected, by the ids of their ships. The ids are kept as given: a caller selects
/// only what a click or a HUD row found to be an own Miner, and DropMissing lets go of ids that are gone.
class Selection
{
public:
  /// _shipId, alone: whatever was selected is not any more.
  void Select(EntityId _shipId);

  /// _shipId joins the selection, or leaves it if it was in it.
  void Toggle(EntityId _shipId);

  void Clear() noexcept
  {
    m_shipIds.clear();
  }

  [[nodiscard]] bool IsSelected(EntityId _shipId) const noexcept;

  /// Every selected ship, in the order they were selected.
  [[nodiscard]] std::span<const EntityId> Selected() const noexcept
  {
    return m_shipIds;
  }

  /// A left-click (§5): on an own Miner, _minerId, selects it alone, or with _shift toggles it; on anything else, 0, clears
  /// the selection, except with _shift, which leaves it as it is so a Shift + click that misses loses nothing.
  void Click(EntityId _minerId, bool _shift);

  /// Lets go of every selected id that is not in _ownMinerIds, the player's Miners in the sector now. A destroyed Miner is let
  /// go this way: the server brings it back as a new ship with a new id (ADR-024).
  void DropMissing(std::span<const EntityId> _ownMinerIds);

private:
  std::vector<EntityId> m_shipIds;
};

/// The orders a right-click on _target gives the selection: a MineOrder on a rock, or a DockOrder on the Starbase, for each
/// selected Miner in the order they were selected. Nothing for anything else, or with nothing selected.
[[nodiscard]] std::vector<OrderRequest> OrdersFor(const Selection& _selection, const PickTarget& _target);

/// What one click did.
struct ClickOutcome
{
  std::optional<PickTarget> picked; // what the click found, among what its button looks for
  std::vector<OrderRequest> orders; // the orders it gave, for the client to send
};

/// One click that the HUD did not claim, routed as §5 says: a left-click finds an own Miner or a rock (LEFT_CLICK_KINDS) and
/// selects (Selection::Click); a right-click finds a rock or the Starbase (RIGHT_CLICK_KINDS) and orders the selection onto
/// it (OrdersFor). The picking is Pick's, over the sprites the last frame drew.
[[nodiscard]] ClickOutcome RouteClick(Selection& _selection, Neuron::MouseButton _button, bool _shift, std::span<const DrawnSprite> _drawn,
                                      std::span<const std::size_t> _backToFront, Neuron::PixelPoint _cursorWindowPixels,
                                      const Neuron::ViewLayout& _layout);

/// The baked selection art, under the sprites folder: Art/UI/UI-Selection (ADR-028).
inline constexpr std::string_view SELECTION_SPRITE = "UI/UI-Selection";

/// How long an order's marker shows where the order was given.
inline constexpr std::uint64_t ORDER_MARKER_MS = 500;

/// Clear art pixels between a selected Miner's opaque pixels and the lines of its bracket.
inline constexpr int BRACKET_GAP_PIXELS = 1;

/// The pieces of Art/UI/UI-Selection, each read from the slice of the same name, in texels of the sheet's texture. Both are
/// drawn in the world, in the view's art pixels, so they scale with the zoom as the ships they mark do.
struct SelectionArt
{
  Neuron::PixelRect bracketTexels;       // SelectionBracket: four corners round a transparent middle
  Neuron::PixelRect bracketCenterPixels; // its nine-patch centre, relative to bracketTexels: what lies between the corners
  Neuron::PixelRect markerTexels;        // OrderMarker: drawn centred on the point it marks
};

/// Reads both pieces from _sheet's first frame. False, naming the slice, if one is missing, the bracket has no nine-patch
/// centre, or a piece reaches outside the frame's trimmed cell.
[[nodiscard]] bool ReadSelectionArt(const Neuron::SpriteSheet& _sheet, SelectionArt& _outArt, std::string& _outError);

/// One corner of a bracket: the part of the art it is, in texels, and where its top-left corner goes in the view.
struct BracketPiece
{
  Neuron::PixelRect texels;
  Neuron::PixelPoint viewPixels;
};

/// The four corners of the bracket round _boundsPixels, a selected Miner's opaque pixels in the view: top-left, top-right,
/// bottom-left, bottom-right, each at its corner of the bounds grown by BRACKET_GAP_PIXELS and the line's own pixel.
[[nodiscard]] std::array<BracketPiece, 4> BracketPieces(const SelectionArt& _art, Neuron::PixelRect _boundsPixels) noexcept;

/// Where the marker's top-left corner goes for it to sit centred on _centerPixels in the view.
[[nodiscard]] Neuron::PixelPoint MarkerOriginPixels(const SelectionArt& _art, Neuron::PixelPoint _centerPixels) noexcept;

} // namespace Game
