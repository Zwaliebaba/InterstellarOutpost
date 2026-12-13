// What is under the cursor (Design/MVP-Mining.md §5; ADR-026): the frontmost pickable sprite whose drawn pixel the cursor is
// on, found among the sprites the frame drew, as it placed them, in reverse draw order.
#pragma once

#include "FlightProtocol.h"
#include "IsoProjection.h"
#include "SpritePickMask.h"
#include "ViewLayout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace Game
{

/// What a drawn sprite is, to a click. Only these can be picked; everything else is drawn as PickKind::None and a click on it
/// falls through to what is behind it.
enum class PickKind : std::uint8_t
{
  None,     // drawn, never picked: the own Frigate, other players' ships, drones, stations but the Starbase, shots, effects
  OwnMiner, // one of the player's Miners
  Rock,     // a rock of the belt
  Starbase  // the Starbase, where Miners dock
};

/// What a click found.
struct PickTarget
{
  PickKind kind = PickKind::None;
  std::uint32_t id = 0; // the Miner's EntityId or the rock's RockId; 0 for the Starbase
};

/// One sprite the frame drew, where it drew it: what picking reads. FlightScene makes one for every sprite it orders, from the
/// same placement it draws with, so the pick and the picture cannot disagree.
struct DrawnSprite
{
  PickTarget target;                            // PickKind::None for a sprite that is never picked
  const Neuron::SpritePickMask* mask = nullptr; // the sprite's masks; null for one that is never picked
  std::uint32_t frameIndex = 0;                 // the frame drawn
  Neuron::PixelPoint canvasOriginPixels;        // where the sprite's canvas's top-left corner was drawn, in the view
};

/// What each button looks for: a left-click selects an own Miner and is stopped by a rock in front of one; a right-click
/// orders onto a rock or the Starbase, and a Miner in front of the rock does not stop it.
inline constexpr std::array<PickKind, 2> LEFT_CLICK_KINDS = {PickKind::OwnMiner, PickKind::Rock};
inline constexpr std::array<PickKind, 2> RIGHT_CLICK_KINDS = {PickKind::Rock, PickKind::Starbase};

/// The frontmost of _drawn, among _kinds, that draws the art pixel under the window pixel _cursorWindowPixels at _layout: the
/// sprites are tested in reverse of _backToFront, the order they were drawn in, and a sprite counts only where its frame is
/// opaque, so a transparent pixel or a sprite of another kind lets the click through to what is behind. Nothing when no
/// such sprite is there. _backToFront holds indices into _drawn.
[[nodiscard]] std::optional<PickTarget> Pick(std::span<const DrawnSprite> _drawn, std::span<const std::size_t> _backToFront,
                                             Neuron::PixelPoint _cursorWindowPixels, const Neuron::ViewLayout& _layout,
                                             std::span<const PickKind> _kinds) noexcept;

} // namespace Game
