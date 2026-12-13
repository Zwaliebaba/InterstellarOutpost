#include "pch.h"

#include "DdsTexture.h"
#include "Selection.h"
#include "SpritePickMask.h"
#include "SpriteSheet.h"
#include "ViewLayout.h"

#include <algorithm>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

/// The ids selected, as a vector to compare.
std::vector<Game::EntityId> SelectedOf(const Game::Selection& _selection)
{
  return {_selection.Selected().begin(), _selection.Selected().end()};
}

/// The pick mask of a 4 x 4 sprite drawn all over, built from a sidecar and a texture in the bake's format.
Neuron::SpritePickMask SolidMask()
{
  std::vector<std::byte> bytes(128 + 4 * 4 * 4);
  const auto put = [&bytes](std::size_t _offset, std::uint32_t _value)
  {
    for (std::size_t i = 0; i < 4; ++i)
    {
      bytes[_offset + i] = static_cast<std::byte>((_value >> (8 * i)) & 0xFFu);
    }
  };
  bytes[0] = std::byte{'D'};
  bytes[1] = std::byte{'D'};
  bytes[2] = std::byte{'S'};
  bytes[3] = std::byte{' '};
  put(4, 124);
  put(8, 0x100F);
  put(12, 4);
  put(16, 4);
  put(20, 16);
  put(28, 1);
  put(76, 32);
  put(80, 0x41);
  put(88, 32);
  put(92, 0x00FF0000);
  put(96, 0x0000FF00);
  put(100, 0x000000FF);
  put(104, 0xFF000000);
  put(108, 0x1000);
  std::fill(bytes.begin() + 128, bytes.end(), std::byte{0xFF});
  std::string error;
  Neuron::DdsTexture texture;
  Assert::IsTrue(Neuron::DdsTexture::Parse(bytes, texture, error));
  constexpr std::string_view SIDECAR = R"({"version": 1, "source": "Test/Solid.aseprite", "texture": "Solid.dds",
    "textureFormat": "B8G8R8A8_UNORM", "textureWidth": 4, "textureHeight": 4, "canvasWidth": 4, "canvasHeight": 4,
    "cells": [{"x": 0, "y": 0, "width": 4, "height": 4}], "frames": [{"cell": 0, "offsetX": 0, "offsetY": 0, "durationMs": 100}],
    "tags": [], "slices": []})";
  Neuron::SpriteSheet sheet;
  Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
  Neuron::SpritePickMask mask;
  Assert::IsTrue(Neuron::SpritePickMask::Build(sheet, texture, mask, error));
  return mask;
}

// A selection sheet as the bake would write Art/UI/UI-Selection: the bracket at (0, 0) and the marker beside it, both inside
// the one trimmed cell, which sits at (2, 3) in the texture and (1, 0) on the canvas.
constexpr std::string_view SELECTION_SIDECAR = R"({"version": 1, "source": "UI/UI-Selection.aseprite", "texture": "UI-Selection.dds",
  "textureFormat": "B8G8R8A8_UNORM", "textureWidth": 32, "textureHeight": 16, "canvasWidth": 30, "canvasHeight": 12,
  "cells": [{"x": 2, "y": 3, "width": 23, "height": 9}], "frames": [{"cell": 0, "offsetX": 1, "offsetY": 0, "durationMs": 100}],
  "tags": [], "slices": [
    {"name": "SelectionBracket", "keys": [{"frame": 0, "x": 1, "y": 0, "width": 9, "height": 9,
                                            "center": {"x": 4, "y": 4, "width": 1, "height": 1}}]},
    {"name": "OrderMarker", "keys": [{"frame": 0, "x": 11, "y": 0, "width": 13, "height": 7}]}]})";

} // namespace

TEST_CLASS(SelectionTests)
{
public:
  TEST_METHOD(AClickSelectsAMinerAloneAndShiftTogglesIt)
  {
    Game::Selection selection;
    selection.Click(5, false);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{5});
    selection.Click(6, true);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{5, 6});
    Assert::IsTrue(selection.IsSelected(5) && selection.IsSelected(6));
    selection.Click(5, true);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{6});
    Assert::IsFalse(selection.IsSelected(5));
    selection.Click(5, true);
    selection.Click(6, false); // a plain click on one of the selected selects it alone
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{6});
  }

  TEST_METHOD(AClickOnAnythingElseClearsTheSelectionUnlessShiftIsHeld)
  {
    Game::Selection selection;
    selection.Click(5, false);
    selection.Click(6, true);
    selection.Click(0, true); // Shift + a click that misses: nothing is lost
    Assert::AreEqual(std::size_t{2}, selection.Selected().size());
    selection.Click(0, false);
    Assert::IsTrue(selection.Selected().empty());
  }

  TEST_METHOD(TheHudSelectsThroughTheSameCalls)
  {
    Game::Selection selection;
    selection.Select(9);
    selection.Toggle(4);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{9, 4});
    selection.Toggle(9);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{4});
    selection.Select(9);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{9});
    selection.Clear();
    Assert::IsFalse(selection.IsSelected(9));
  }

  TEST_METHOD(AMinerThatIsGoneIsLetGo)
  {
    Game::Selection selection;
    selection.Select(5);
    selection.Toggle(6);
    // Miner 5 was destroyed: it is not among the player's Miners, and comes back as a new ship, 11.
    constexpr std::array<Game::EntityId, 2> NOW = {6, 11};
    selection.DropMissing(NOW);
    Assert::IsTrue(SelectedOf(selection) == std::vector<Game::EntityId>{6});
    selection.DropMissing({});
    Assert::IsTrue(selection.Selected().empty());
  }

  TEST_METHOD(ARightClickOrdersEverySelectedMinerOntoARockOrHome)
  {
    Game::Selection selection;
    Assert::IsTrue(Game::OrdersFor(selection, {Game::PickKind::Rock, 3}).empty()); // nothing selected, nothing ordered
    selection.Select(5);
    selection.Toggle(6);

    const std::vector<Game::OrderRequest> mine = Game::OrdersFor(selection, {Game::PickKind::Rock, 3});
    Assert::AreEqual(std::size_t{2}, mine.size());
    for (std::size_t index = 0; index < mine.size(); ++index)
    {
      Assert::AreEqual(selection.Selected()[index], mine[index].shipId);
      Assert::IsTrue(mine[index].order.kind == Game::OrderKind::Mine);
      Assert::AreEqual(3u, mine[index].order.rockId);
    }
    const std::vector<Game::OrderRequest> dock = Game::OrdersFor(selection, {Game::PickKind::Starbase, 0});
    Assert::AreEqual(std::size_t{2}, dock.size());
    for (const Game::OrderRequest& request : dock)
    {
      Assert::IsTrue(request.order.kind == Game::OrderKind::Dock);
      Assert::AreEqual(0u, request.order.rockId);
    }
    Assert::IsTrue(Game::OrdersFor(selection, {Game::PickKind::OwnMiner, 5}).empty());
    Assert::IsTrue(Game::OrdersFor(selection, {}).empty());
  }

  TEST_METHOD(ClicksAreRoutedByButtonOverWhatTheFrameDrew)
  {
    const Neuron::SpritePickMask solid = SolidMask();
    // A rock, and an own Miner drawn over its corner.
    const std::array<Game::DrawnSprite, 2> drawn = {{
      {{Game::PickKind::Rock, 3}, &solid, 0, {10, 10}},
      {{Game::PickKind::OwnMiner, 5}, &solid, 0, {12, 12}},
    }};
    constexpr std::array<std::size_t, 2> ORDER = {0, 1};
    const Neuron::ViewLayout layout = Neuron::ComputeViewLayout(640, 360, 1.0f);
    Game::Selection selection;

    // Left on the Miner selects it; a right-click on the Miner's pixels orders it onto the rock behind.
    Game::ClickOutcome outcome = Game::RouteClick(selection, Neuron::MouseButton::Left, false, drawn, ORDER, {13, 13}, layout);
    Assert::IsTrue(outcome.orders.empty());
    Assert::IsTrue(selection.IsSelected(5));
    outcome = Game::RouteClick(selection, Neuron::MouseButton::Right, false, drawn, ORDER, {13, 13}, layout);
    Assert::IsTrue(outcome.picked.has_value() && outcome.picked->kind == Game::PickKind::Rock);
    Assert::AreEqual(std::size_t{1}, outcome.orders.size());
    Assert::AreEqual(5u, outcome.orders.front().shipId);
    Assert::AreEqual(3u, outcome.orders.front().order.rockId);
    Assert::IsTrue(selection.IsSelected(5)); // ordering keeps the selection

    // A right-click on empty space orders nothing; a left-click on the rock clears.
    outcome = Game::RouteClick(selection, Neuron::MouseButton::Right, false, drawn, ORDER, {40, 40}, layout);
    Assert::IsFalse(outcome.picked.has_value());
    Assert::IsTrue(outcome.orders.empty());
    outcome = Game::RouteClick(selection, Neuron::MouseButton::Left, false, drawn, ORDER, {10, 10}, layout);
    Assert::IsTrue(outcome.picked.has_value() && outcome.picked->kind == Game::PickKind::Rock);
    Assert::IsTrue(selection.Selected().empty());
  }

  TEST_METHOD(TheArtIsReadFromItsSlices)
  {
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(SELECTION_SIDECAR, sheet, error));
    Game::SelectionArt art;
    Assert::IsTrue(Game::ReadSelectionArt(sheet, art, error));
    // The bracket's canvas (1, 0) is the cell's (0, 0), which is texel (2, 3); the marker's (11, 0) is texel (12, 3).
    Assert::AreEqual(2, art.bracketTexels.x);
    Assert::AreEqual(3, art.bracketTexels.y);
    Assert::AreEqual(9, art.bracketTexels.width);
    Assert::AreEqual(4, art.bracketCenterPixels.x);
    Assert::AreEqual(1, art.bracketCenterPixels.width);
    Assert::AreEqual(12, art.markerTexels.x);
    Assert::AreEqual(3, art.markerTexels.y);
    Assert::AreEqual(13, art.markerTexels.width);
    Assert::AreEqual(7, art.markerTexels.height);

    // Without the bracket's centre, or without a piece, the art is refused by name.
    std::string noCenter(SELECTION_SIDECAR);
    noCenter.replace(noCenter.find("\"center\""), 8, "\"middle\"");
    Assert::IsTrue(Neuron::SpriteSheet::Parse(noCenter, sheet, error));
    Assert::IsFalse(Game::ReadSelectionArt(sheet, art, error));
    Assert::IsTrue(error.find("SelectionBracket") != std::string::npos);
    std::string noMarker(SELECTION_SIDECAR);
    noMarker.replace(noMarker.find("OrderMarker"), 11, "Something");
    Assert::IsTrue(Neuron::SpriteSheet::Parse(noMarker, sheet, error));
    Assert::IsFalse(Game::ReadSelectionArt(sheet, art, error));
    Assert::IsTrue(error.find("OrderMarker") != std::string::npos);
  }

  TEST_METHOD(ABracketsCornersSitAPixelClearOfTheShip)
  {
    Game::SelectionArt art;
    art.bracketTexels = {10, 20, 9, 9};
    art.bracketCenterPixels = {4, 4, 1, 1};
    art.markerTexels = {30, 20, 13, 7};
    // A ship's opaque pixels from (100, 50), 20 x 10: the lines run one pixel clear of them, at x 98 and 121, y 48 and 61.
    const std::array<Game::BracketPiece, 4> pieces = Game::BracketPieces(art, {100, 50, 20, 10});
    const std::array<Neuron::PixelRect, 4> texels = {{{10, 20, 4, 4}, {15, 20, 4, 4}, {10, 25, 4, 4}, {15, 25, 4, 4}}};
    const std::array<Neuron::PixelPoint, 4> at = {{{98, 48}, {118, 48}, {98, 58}, {118, 58}}};
    for (std::size_t index = 0; index < pieces.size(); ++index)
    {
      Assert::AreEqual(texels[index].x, pieces[index].texels.x);
      Assert::AreEqual(texels[index].y, pieces[index].texels.y);
      Assert::AreEqual(texels[index].width, pieces[index].texels.width);
      Assert::AreEqual(texels[index].height, pieces[index].texels.height);
      Assert::IsTrue(pieces[index].viewPixels == at[index]);
    }
    // The marker sits centred on its point: 13 x 7 round (50, 20) starts at (44, 17).
    Assert::IsTrue(Game::MarkerOriginPixels(art, {50, 20}) == Neuron::PixelPoint{44, 17});
  }
};

} // namespace GameAppTests
