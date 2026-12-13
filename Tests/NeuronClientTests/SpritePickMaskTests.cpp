#include "pch.h"

#include "DdsTexture.h"
#include "SpritePickMask.h"
#include "SpriteSheet.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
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

/// A texture as the bake writes it, _widthPixels across, whose texels are opaque where _rows has a '#' and fully transparent
/// elsewhere. The opaque texels are a grey, the transparent ones black with zero alpha.
Neuron::DdsTexture TextureOf(std::uint32_t _widthPixels, std::span<const std::string_view> _rows)
{
  const auto heightPixels = static_cast<std::uint32_t>(_rows.size());
  std::vector<std::byte> bytes(128 + static_cast<std::size_t>(_widthPixels) * heightPixels * 4);
  bytes[0] = std::byte{'D'};
  bytes[1] = std::byte{'D'};
  bytes[2] = std::byte{'S'};
  bytes[3] = std::byte{' '};
  PutUint32(bytes, 4, 124);
  PutUint32(bytes, 8, 0x100F);
  PutUint32(bytes, 12, heightPixels);
  PutUint32(bytes, 16, _widthPixels);
  PutUint32(bytes, 20, _widthPixels * 4);
  PutUint32(bytes, 28, 1);
  PutUint32(bytes, 76, 32);
  PutUint32(bytes, 80, 0x41);
  PutUint32(bytes, 88, 32);
  PutUint32(bytes, 92, 0x00FF0000);
  PutUint32(bytes, 96, 0x0000FF00);
  PutUint32(bytes, 100, 0x000000FF);
  PutUint32(bytes, 104, 0xFF000000);
  PutUint32(bytes, 108, 0x1000);
  for (std::size_t y = 0; y < _rows.size(); ++y)
  {
    for (std::size_t x = 0; x < _widthPixels; ++x)
    {
      const std::size_t texel = 128 + (y * _widthPixels + x) * 4;
      if (x < _rows[y].size() && _rows[y][x] == '#')
      {
        bytes[texel] = std::byte{0x80};
        bytes[texel + 1] = std::byte{0x80};
        bytes[texel + 2] = std::byte{0x80};
        bytes[texel + 3] = std::byte{0xFF};
      }
    }
  }
  Neuron::DdsTexture texture;
  std::string error;
  Assert::IsTrue(Neuron::DdsTexture::Parse(bytes, texture, error));
  return texture;
}

// Two cells side by side in a 16 x 3 texture: a 4 x 3 one at (0, 0) and a 10 x 2 one at (5, 0), which crosses a byte.
constexpr std::array<std::string_view, 3> TEXELS = {
  "#.#..##########.",
  "####.#........#.",
  ".##.............",
};

// Frame 0 shows the first cell at (3, 4) on the canvas; frame 1 is empty; frame 2 shows the second cell at (1, 1); frame 3
// shows the first cell again, as a bake that stored identical frames once would.
constexpr std::string_view SIDECAR = R"({
  "version": 1,
  "source": "Test/Pick.aseprite",
  "texture": "Pick.dds",
  "textureFormat": "B8G8R8A8_UNORM",
  "textureWidth": 16,
  "textureHeight": 3,
  "canvasWidth": 24,
  "canvasHeight": 24,
  "cells": [{"x": 0, "y": 0, "width": 4, "height": 3}, {"x": 5, "y": 0, "width": 10, "height": 2}],
  "frames": [
    {"cell": 0, "offsetX": 3, "offsetY": 4, "durationMs": 100},
    {"cell": null, "offsetX": 0, "offsetY": 0, "durationMs": 100},
    {"cell": 1, "offsetX": 1, "offsetY": 1, "durationMs": 100},
    {"cell": 0, "offsetX": 3, "offsetY": 4, "durationMs": 100}
  ],
  "tags": [],
  "slices": []
})";

Neuron::SpritePickMask BuiltMask()
{
  Neuron::SpriteSheet sheet;
  std::string error;
  Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
  Neuron::SpritePickMask mask;
  Assert::IsTrue(Neuron::SpritePickMask::Build(sheet, TextureOf(16, TEXELS), mask, error));
  return mask;
}

} // namespace

TEST_CLASS(SpritePickMaskTests)
{
public:
  TEST_METHOD(AFramesOpaquePixelsAreTheTexelsWithAlpha)
  {
    const Neuron::SpritePickMask mask = BuiltMask();
    // The first cell, at (3, 4) on the canvas.
    const std::vector<std::string_view> expected = {"#.#.", "####", ".##."};
    for (int y = 0; y < 3; ++y)
    {
      for (int x = 0; x < 4; ++x)
      {
        const bool opaque = expected[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] == '#';
        Assert::AreEqual(opaque, mask.IsOpaque(0, 3 + x, 4 + y));
        Assert::AreEqual(opaque, mask.IsOpaque(3, 3 + x, 4 + y)); // the same cell, shown again
      }
    }
  }

  TEST_METHOD(AMaskRowCrossesAByteBoundary)
  {
    const Neuron::SpritePickMask mask = BuiltMask();
    // The second cell's top row is opaque all along, and its second row only at its first and last pixel.
    for (int x = 0; x < 10; ++x)
    {
      Assert::IsTrue(mask.IsOpaque(2, 1 + x, 1));
      Assert::AreEqual(x == 0 || x == 9, mask.IsOpaque(2, 1 + x, 2));
    }
    // Rows are rounded up to a whole byte: 1 + 1 + 1 for the first cell's three rows, 2 + 2 for the second's two.
    Assert::AreEqual(std::size_t{7}, mask.MaskBytes());
  }

  TEST_METHOD(NothingOutsideAFrameOrInAnEmptyOneIsOpaque)
  {
    const Neuron::SpritePickMask mask = BuiltMask();
    Assert::IsFalse(mask.IsOpaque(0, 2, 4));   // left of the cell
    Assert::IsFalse(mask.IsOpaque(0, 7, 5));   // right of it
    Assert::IsFalse(mask.IsOpaque(0, 4, 3));   // above it
    Assert::IsFalse(mask.IsOpaque(0, 4, 7));   // below it
    Assert::IsFalse(mask.IsOpaque(0, -1, -1)); // off the canvas
    Assert::IsFalse(mask.IsOpaque(1, 4, 5));   // the empty frame
    Assert::IsFalse(mask.IsOpaque(4, 4, 5));   // a frame the sheet does not have
  }

  TEST_METHOD(OpaqueBoundsAreTheSmallestRectangleOnTheCanvas)
  {
    const Neuron::SpritePickMask mask = BuiltMask();
    const std::optional<Neuron::PixelRect> first = mask.OpaqueBounds(0);
    Assert::IsTrue(first.has_value());
    Assert::AreEqual(3, first.value_or(Neuron::PixelRect{}).x);
    Assert::AreEqual(4, first.value_or(Neuron::PixelRect{}).y);
    Assert::AreEqual(4, first.value_or(Neuron::PixelRect{}).width);
    Assert::AreEqual(3, first.value_or(Neuron::PixelRect{}).height);
    const std::optional<Neuron::PixelRect> second = mask.OpaqueBounds(2);
    Assert::IsTrue(second.has_value());
    Assert::AreEqual(1, second.value_or(Neuron::PixelRect{}).x);
    Assert::AreEqual(1, second.value_or(Neuron::PixelRect{}).y);
    Assert::AreEqual(10, second.value_or(Neuron::PixelRect{}).width);
    Assert::AreEqual(2, second.value_or(Neuron::PixelRect{}).height);
    Assert::IsFalse(mask.OpaqueBounds(1).has_value());
    Assert::IsFalse(mask.OpaqueBounds(9).has_value());
  }

  TEST_METHOD(ATextureOfAnotherSizeIsRefused)
  {
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
    Neuron::SpritePickMask mask;
    Assert::IsFalse(Neuron::SpritePickMask::Build(sheet, TextureOf(15, TEXELS), mask, error));
    Assert::IsFalse(error.empty());
  }
};

} // namespace NeuronClientTests
