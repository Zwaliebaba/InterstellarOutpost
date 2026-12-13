#include "pch.h"

#include "DdsTexture.h"
#include "SpriteAnimator.h"
#include "SpriteSheet.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

namespace
{

void WriteUint32(std::vector<std::byte>& _bytes, std::size_t _offset, std::uint32_t _value)
{
  for (std::size_t i = 0; i < 4; ++i)
  {
    _bytes[_offset + i] = static_cast<std::byte>((_value >> (8 * i)) & 0xFFu);
  }
}

/// A DDS file as the bake writes it: legacy header, B8G8R8A8_UNORM, one mip, pixels counting up from 0.
std::vector<std::byte> BakedDds(std::uint32_t _widthPixels, std::uint32_t _heightPixels)
{
  std::vector<std::byte> bytes(128 + static_cast<std::size_t>(_widthPixels) * _heightPixels * 4);
  bytes[0] = std::byte{'D'};
  bytes[1] = std::byte{'D'};
  bytes[2] = std::byte{'S'};
  bytes[3] = std::byte{' '};
  WriteUint32(bytes, 4, 124);
  WriteUint32(bytes, 8, 0x100F);
  WriteUint32(bytes, 12, _heightPixels);
  WriteUint32(bytes, 16, _widthPixels);
  WriteUint32(bytes, 20, _widthPixels * 4);
  WriteUint32(bytes, 28, 1);
  WriteUint32(bytes, 76, 32);
  WriteUint32(bytes, 80, 0x41);
  WriteUint32(bytes, 88, 32);
  WriteUint32(bytes, 92, 0x00FF0000);
  WriteUint32(bytes, 96, 0x0000FF00);
  WriteUint32(bytes, 100, 0x000000FF);
  WriteUint32(bytes, 104, 0xFF000000);
  WriteUint32(bytes, 108, 0x1000);
  for (std::size_t i = 128; i < bytes.size(); ++i)
  {
    bytes[i] = static_cast<std::byte>(i & 0xFFu);
  }
  return bytes;
}

// A hand-written sidecar: two cells, an empty frame, a tag and a footprint slice.
constexpr std::string_view SIDECAR = R"({
  "version": 1,
  "source": "Orbitals/Test.aseprite",
  "texture": "Test.dds",
  "textureFormat": "B8G8R8A8_UNORM",
  "textureWidth": 20,
  "textureHeight": 10,
  "canvasWidth": 64,
  "canvasHeight": 64,
  "cells": [{"x": 0, "y": 0, "width": 9, "height": 10}, {"x": 10, "y": 0, "width": 10, "height": 10}],
  "frames": [
    {"cell": 0, "offsetX": 3, "offsetY": 4, "durationMs": 100},
    {"cell": null, "offsetX": 0, "offsetY": 0, "durationMs": 50},
    {"cell": 1, "offsetX": 5, "offsetY": 6, "durationMs": 150}
  ],
  "tags": [{"name": "Spin", "from": 0, "to": 2, "direction": "forward"}],
  "slices": [{"name": "Footprint_2x1", "keys": [{"frame": 0, "x": 8, "y": 30, "width": 48, "height": 24}]}]
})";

} // namespace

TEST_CLASS(DdsTextureTests)
{
public:
  TEST_METHOD(ReadsWhatTheBakeWrites)
  {
    const std::vector<std::byte> file = BakedDds(3, 2);
    Neuron::DdsTexture texture;
    std::string error;
    Assert::IsTrue(Neuron::DdsTexture::Parse(file, texture, error));
    Assert::AreEqual(3u, texture.WidthPixels());
    Assert::AreEqual(2u, texture.HeightPixels());
    Assert::AreEqual(12u, texture.RowPitchBytes());
    Assert::AreEqual(24, static_cast<int>(texture.Pixels().size()));
    Assert::IsTrue(texture.Pixels()[0] == std::byte{128});
  }

  TEST_METHOD(RejectsAnotherFormat)
  {
    std::vector<std::byte> file = BakedDds(2, 2);
    WriteUint32(file, 92, 0x000000FF); // red and blue swapped: R8G8B8A8
    WriteUint32(file, 100, 0x00FF0000);
    Neuron::DdsTexture texture;
    std::string error;
    Assert::IsFalse(Neuron::DdsTexture::Parse(file, texture, error));

    file = BakedDds(2, 2);
    WriteUint32(file, 80, 0x4); // FOURCC: compressed or DX10
    Assert::IsFalse(Neuron::DdsTexture::Parse(file, texture, error));
  }

  TEST_METHOD(RejectsMips)
  {
    std::vector<std::byte> file = BakedDds(2, 2);
    WriteUint32(file, 28, 2);
    Neuron::DdsTexture texture;
    std::string error;
    Assert::IsFalse(Neuron::DdsTexture::Parse(file, texture, error));
  }

  TEST_METHOD(RejectsATruncatedFile)
  {
    std::vector<std::byte> file = BakedDds(4, 4);
    file.resize(file.size() - 1);
    Neuron::DdsTexture texture;
    std::string error;
    Assert::IsFalse(Neuron::DdsTexture::Parse(file, texture, error));
  }
};

TEST_CLASS(SpriteSheetTests)
{
public:
  TEST_METHOD(ReadsAHandWrittenSidecar)
  {
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
    Assert::AreEqual(std::string("Test.dds"), sheet.TextureFileName());
    Assert::AreEqual(2, static_cast<int>(sheet.Cells().size()));
    Assert::AreEqual(3, static_cast<int>(sheet.Frames().size()));
    Assert::AreEqual(-1, sheet.Frames()[1].cellIndex);
    Assert::AreEqual(6, sheet.Frames()[2].offsetPixels.y);
    Assert::AreEqual(150u, sheet.Frames()[2].durationMs);

    const Neuron::SpriteTag* tag = sheet.FindTag("Spin");
    Assert::IsNotNull(tag);
    Assert::AreEqual(2u, tag->lastFrame);

    const Neuron::SpriteSlice* footprint = sheet.FindSliceByPrefix("Footprint_");
    Assert::IsNotNull(footprint);
    Assert::AreEqual(48, footprint->boundsPixels.width);
    Assert::IsNull(sheet.FindSlice("Pivot_D1"));
  }

  TEST_METHOD(RejectsAnotherVersion)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"version\": 1"), 12, "\"version\": 2");
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Neuron::SpriteSheet::Parse(json, sheet, error));
  }

  TEST_METHOD(RejectsATagPastTheLastFrame)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"to\": 2"), 7, "\"to\": 3");
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Neuron::SpriteSheet::Parse(json, sheet, error));
  }

  TEST_METHOD(RejectsACellOutsideTheTexture)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"width\": 10, \"height\": 10}]"), 12, "\"width\": 11,");
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Neuron::SpriteSheet::Parse(json, sheet, error));
  }

  TEST_METHOD(ReadsANinePatchCenter)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"slices\": ["), 11,
                 R"("slices": [{"name": "Panel", "keys": [{"frame": 0, "x": 2, "y": 3, "width": 7, "height": 7,
                                "center": {"x": 3, "y": 3, "width": 1, "height": 1}}]}, )");
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(json, sheet, error));
    const Neuron::SpriteSlice* panel = sheet.FindSlice("Panel");
    Assert::IsNotNull(panel);
    Assert::IsTrue(panel->centerPixels.has_value());
    Assert::AreEqual(3, panel->centerPixels.value_or(Neuron::PixelRect{}).x);
    Assert::AreEqual(1, panel->centerPixels.value_or(Neuron::PixelRect{}).width);
    Assert::IsFalse(sheet.FindSliceByPrefix("Footprint_")->centerPixels.has_value());
  }

  TEST_METHOD(RejectsACenterOutsideItsSlice)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"slices\": ["), 11,
                 R"("slices": [{"name": "Panel", "keys": [{"frame": 0, "x": 2, "y": 3, "width": 7, "height": 7,
                                "center": {"x": 3, "y": 3, "width": 5, "height": 1}}]}, )");
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Neuron::SpriteSheet::Parse(json, sheet, error));
  }
};

TEST_CLASS(SpriteAnimatorTests)
{
public:
  TEST_METHOD(LoopsWrapAndHoldsStop)
  {
    Neuron::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Neuron::SpriteSheet::Parse(SIDECAR, sheet, error));
    const Neuron::SpriteTag tag = sheet.WholeSheet();
    Assert::AreEqual(300, static_cast<int>(Neuron::TagDurationMs(sheet, tag)));

    Assert::AreEqual(0u, Neuron::FrameAt(sheet, tag, 99, Neuron::PlayMode::Loop).frameIndex);
    Assert::AreEqual(1u, Neuron::FrameAt(sheet, tag, 100, Neuron::PlayMode::Loop).frameIndex);
    Assert::AreEqual(2u, Neuron::FrameAt(sheet, tag, 150, Neuron::PlayMode::Loop).frameIndex);
    Assert::AreEqual(0u, Neuron::FrameAt(sheet, tag, 300, Neuron::PlayMode::Loop).frameIndex);

    const Neuron::AnimationPosition held = Neuron::FrameAt(sheet, tag, 1000, Neuron::PlayMode::Hold);
    Assert::AreEqual(2u, held.frameIndex);
    Assert::IsTrue(held.finished);
    Assert::IsFalse(Neuron::FrameAt(sheet, tag, 299, Neuron::PlayMode::Hold).finished);
  }
};

} // namespace NeuronClientTests
