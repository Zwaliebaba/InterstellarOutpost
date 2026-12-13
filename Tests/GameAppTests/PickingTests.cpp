#include "pch.h"

#include "DdsTexture.h"
#include "Picking.h"
#include "SpritePickMask.h"
#include "SpriteSheet.h"
#include "ViewLayout.h"

#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

void PutUint32(std::vector<std::byte>& _bytes, std::size_t _offset, std::uint32_t _value)
{
  for (std::size_t i = 0; i < 4; ++i)
  {
    _bytes[_offset + i] = static_cast<std::byte>((_value >> (8 * i)) & 0xFFu);
  }
}

/// The pick mask of a one-frame sprite whose canvas is exactly _rows: opaque where a row has '#'. Built as the game builds one,
/// from a sidecar and a texture in the bake's format.
Neuron::SpritePickMask MaskOf(const std::vector<std::string_view>& _rows)
{
  const auto width = static_cast<std::uint32_t>(_rows.front().size());
  const auto height = static_cast<std::uint32_t>(_rows.size());
  std::vector<std::byte> bytes(128 + static_cast<std::size_t>(width) * height * 4);
  bytes[0] = std::byte{'D'};
  bytes[1] = std::byte{'D'};
  bytes[2] = std::byte{'S'};
  bytes[3] = std::byte{' '};
  PutUint32(bytes, 4, 124);
  PutUint32(bytes, 8, 0x100F);
  PutUint32(bytes, 12, height);
  PutUint32(bytes, 16, width);
  PutUint32(bytes, 20, width * 4);
  PutUint32(bytes, 28, 1);
  PutUint32(bytes, 76, 32);
  PutUint32(bytes, 80, 0x41);
  PutUint32(bytes, 88, 32);
  PutUint32(bytes, 92, 0x00FF0000);
  PutUint32(bytes, 96, 0x0000FF00);
  PutUint32(bytes, 100, 0x000000FF);
  PutUint32(bytes, 104, 0xFF000000);
  PutUint32(bytes, 108, 0x1000);
  for (std::size_t y = 0; y < height; ++y)
  {
    for (std::size_t x = 0; x < width; ++x)
    {
      if (_rows[y][x] == '#')
      {
        bytes[128 + (y * width + x) * 4 + 3] = std::byte{0xFF};
      }
    }
  }
  std::string error;
  Neuron::DdsTexture texture;
  Assert::IsTrue(Neuron::DdsTexture::Parse(bytes, texture, error));

  const std::string size = std::to_string(width);
  const std::string rows = std::to_string(height);
  const std::string sidecar = R"({"version": 1, "source": "Test/Pick.aseprite", "texture": "Pick.dds", "textureFormat": "B8G8R8A8_UNORM",
    "textureWidth": )" + size +
                              R"(, "textureHeight": )" + rows + R"(, "canvasWidth": )" + size + R"(, "canvasHeight": )" + rows +
                              R"(, "cells": [{"x": 0, "y": 0, "width": )" + size + R"(, "height": )" + rows + R"(}],
    "frames": [{"cell": 0, "offsetX": 0, "offsetY": 0, "durationMs": 100}], "tags": [], "slices": []})";
  Neuron::SpriteSheet sheet;
  Assert::IsTrue(Neuron::SpriteSheet::Parse(sidecar, sheet, error));
  Neuron::SpritePickMask mask;
  Assert::IsTrue(Neuron::SpritePickMask::Build(sheet, texture, mask, error));
  return mask;
}

/// An 8 x 8 block, opaque all over.
Neuron::SpritePickMask SolidMask()
{
  return MaskOf({"########", "########", "########", "########", "########", "########", "########", "########"});
}

/// An 8 x 8 ring: opaque round its edge, clear in its middle 4 x 4.
Neuron::SpritePickMask RingMask()
{
  return MaskOf({"########", "########", "##....##", "##....##", "##....##", "##....##", "########", "########"});
}

/// A window the minimum view fits at one window pixel to the art pixel: a window pixel is the view's pixel there.
Neuron::ViewLayout OneToOne()
{
  return Neuron::ComputeViewLayout(640, 360, 1.0f);
}

constexpr std::array<std::size_t, 2> FIRST_THEN_SECOND = {0, 1};
constexpr std::array<std::size_t, 2> SECOND_THEN_FIRST = {1, 0};

} // namespace

TEST_CLASS(PickingTests)
{
public:
  TEST_METHOD(OfOverlappingSpritesTheOneDrawnLastWins)
  {
    const Neuron::SpritePickMask solid = SolidMask();
    const std::array<Game::DrawnSprite, 2> drawn = {{
      {{Game::PickKind::Rock, 1}, &solid, 0, {0, 0}},
      {{Game::PickKind::Rock, 2}, &solid, 0, {4, 4}},
    }};
    // Where they overlap, the one drawn last is in front.
    std::optional<Game::PickTarget> picked = Game::Pick(drawn, FIRST_THEN_SECOND, {5, 5}, OneToOne(), Game::RIGHT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::AreEqual(2u, picked.value_or(Game::PickTarget{}).id);
    picked = Game::Pick(drawn, SECOND_THEN_FIRST, {5, 5}, OneToOne(), Game::RIGHT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::AreEqual(1u, picked.value_or(Game::PickTarget{}).id);
    // Where only one is, it is that one, whatever the order.
    picked = Game::Pick(drawn, FIRST_THEN_SECOND, {1, 1}, OneToOne(), Game::RIGHT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::AreEqual(1u, picked.value_or(Game::PickTarget{}).id);
    picked = Game::Pick(drawn, FIRST_THEN_SECOND, {11, 11}, OneToOne(), Game::RIGHT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::AreEqual(2u, picked.value_or(Game::PickTarget{}).id);
    // And off both, nothing.
    Assert::IsFalse(Game::Pick(drawn, FIRST_THEN_SECOND, {12, 12}, OneToOne(), Game::RIGHT_CLICK_KINDS).has_value());
  }

  TEST_METHOD(ATransparentPixelLetsTheClickThroughToWhatIsBehind)
  {
    const Neuron::SpritePickMask solid = SolidMask();
    const Neuron::SpritePickMask ring = RingMask();
    const std::array<Game::DrawnSprite, 2> drawn = {{
      {{Game::PickKind::Rock, 1}, &solid, 0, {10, 10}},
      {{Game::PickKind::OwnMiner, 7}, &ring, 0, {10, 10}},
    }};
    // The ring's middle is clear: the rock behind it is what is there. Its rim is the Miner's.
    std::optional<Game::PickTarget> picked = Game::Pick(drawn, FIRST_THEN_SECOND, {14, 14}, OneToOne(), Game::LEFT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::IsTrue(picked.value_or(Game::PickTarget{}).kind == Game::PickKind::Rock);
    picked = Game::Pick(drawn, FIRST_THEN_SECOND, {10, 14}, OneToOne(), Game::LEFT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::IsTrue(picked.value_or(Game::PickTarget{}).kind == Game::PickKind::OwnMiner);
    Assert::AreEqual(7u, picked.value_or(Game::PickTarget{}).id);
    // The ring's rectangle covers (14, 14), but its pixel there is not drawn: with nothing behind, nothing is picked.
    const std::array<Game::DrawnSprite, 1> alone = {{drawn[1]}};
    constexpr std::array<std::size_t, 1> ONLY = {0};
    Assert::IsFalse(Game::Pick(alone, ONLY, {14, 14}, OneToOne(), Game::LEFT_CLICK_KINDS).has_value());
  }

  TEST_METHOD(KindsAClickDoesNotLookForFallThrough)
  {
    const Neuron::SpritePickMask solid = SolidMask();
    // A rock behind an own Miner, behind another player's ship, all on the same pixels.
    const std::array<Game::DrawnSprite, 3> drawn = {{
      {{Game::PickKind::Rock, 3}, &solid, 0, {0, 0}},
      {{Game::PickKind::OwnMiner, 8}, &solid, 0, {0, 0}},
      {{Game::PickKind::None, 0}, &solid, 0, {0, 0}},
    }};
    constexpr std::array<std::size_t, 3> ORDER = {0, 1, 2};
    // A left-click looks for own Miners: the ship in front is passed over.
    std::optional<Game::PickTarget> picked = Game::Pick(drawn, ORDER, {3, 3}, OneToOne(), Game::LEFT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::IsTrue(picked.value_or(Game::PickTarget{}).kind == Game::PickKind::OwnMiner);
    // A right-click orders onto rocks: the Miner in front of one does not stop it.
    picked = Game::Pick(drawn, ORDER, {3, 3}, OneToOne(), Game::RIGHT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::IsTrue(picked.value_or(Game::PickTarget{}).kind == Game::PickKind::Rock);
    Assert::AreEqual(3u, picked.value_or(Game::PickTarget{}).id);
    // A Starbase is a right-click's, and only a right-click's.
    const std::array<Game::DrawnSprite, 1> starbase = {{{{Game::PickKind::Starbase, 0}, &solid, 0, {0, 0}}}};
    constexpr std::array<std::size_t, 1> ONLY = {0};
    Assert::IsFalse(Game::Pick(starbase, ONLY, {3, 3}, OneToOne(), Game::LEFT_CLICK_KINDS).has_value());
    picked = Game::Pick(starbase, ONLY, {3, 3}, OneToOne(), Game::RIGHT_CLICK_KINDS);
    Assert::IsTrue(picked.has_value());
    Assert::IsTrue(picked.value_or(Game::PickTarget{}).kind == Game::PickKind::Starbase);
    // A sprite with no mask is never picked, whatever it says it is.
    const std::array<Game::DrawnSprite, 1> unmasked = {{{{Game::PickKind::Rock, 4}, nullptr, 0, {0, 0}}}};
    Assert::IsFalse(Game::Pick(unmasked, ONLY, {3, 3}, OneToOne(), Game::RIGHT_CLICK_KINDS).has_value());
  }

  TEST_METHOD(PickingFollowsTheZoom)
  {
    const Neuron::SpritePickMask solid = SolidMask();
    const std::array<Game::DrawnSprite, 1> drawn = {{{{Game::PickKind::Rock, 5}, &solid, 0, {100, 100}}}};
    constexpr std::array<std::size_t, 1> ONLY = {0};
    // 1920 x 1080 zoomed out to 0.5: an art pixel is 1.5 window pixels, so the rock's 8 art pixels from 100 cover window
    // pixels 150 to 161, whose centres fall in art pixels 100 to 107.
    const Neuron::ViewLayout zoomed = Neuron::ComputeViewLayout(1920, 1080, 0.5f);
    Assert::AreEqual(1.5f, zoomed.windowPixelsPerArtPixel);
    for (int window = 145; window < 167; ++window)
    {
      const bool inside = window >= 150 && window <= 161;
      Assert::AreEqual(inside, Game::Pick(drawn, ONLY, {window, 155}, zoomed, Game::RIGHT_CLICK_KINDS).has_value());
      Assert::AreEqual(inside, Game::Pick(drawn, ONLY, {155, window}, zoomed, Game::RIGHT_CLICK_KINDS).has_value());
    }
    // At the standard level on the same window, x3, the same view pixels are window pixels 300 to 323.
    const Neuron::ViewLayout standard = Neuron::ComputeViewLayout(1920, 1080, 1.0f);
    Assert::IsFalse(Game::Pick(drawn, ONLY, {299, 310}, standard, Game::RIGHT_CLICK_KINDS).has_value());
    Assert::IsTrue(Game::Pick(drawn, ONLY, {300, 310}, standard, Game::RIGHT_CLICK_KINDS).has_value());
    Assert::IsTrue(Game::Pick(drawn, ONLY, {323, 310}, standard, Game::RIGHT_CLICK_KINDS).has_value());
    Assert::IsFalse(Game::Pick(drawn, ONLY, {324, 310}, standard, Game::RIGHT_CLICK_KINDS).has_value());
  }
};

} // namespace GameAppTests
