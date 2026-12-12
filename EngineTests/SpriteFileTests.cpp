#include "pch.h"

#include "DdsTexture.h"
#include "JsonValue.h"
#include "SpriteAnimator.h"
#include "SpriteSheet.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace EngineTests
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
    Engine::DdsTexture texture;
    std::string error;
    Assert::IsTrue(Engine::DdsTexture::Parse(file, texture, error));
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
    Engine::DdsTexture texture;
    std::string error;
    Assert::IsFalse(Engine::DdsTexture::Parse(file, texture, error));

    file = BakedDds(2, 2);
    WriteUint32(file, 80, 0x4); // FOURCC: compressed or DX10
    Assert::IsFalse(Engine::DdsTexture::Parse(file, texture, error));
  }

  TEST_METHOD(RejectsMips)
  {
    std::vector<std::byte> file = BakedDds(2, 2);
    WriteUint32(file, 28, 2);
    Engine::DdsTexture texture;
    std::string error;
    Assert::IsFalse(Engine::DdsTexture::Parse(file, texture, error));
  }

  TEST_METHOD(RejectsATruncatedFile)
  {
    std::vector<std::byte> file = BakedDds(4, 4);
    file.resize(file.size() - 1);
    Engine::DdsTexture texture;
    std::string error;
    Assert::IsFalse(Engine::DdsTexture::Parse(file, texture, error));
  }
};

TEST_CLASS(JsonValueTests)
{
public:
  TEST_METHOD(ReadsNestedValues)
  {
    Engine::JsonValue root;
    std::string error;
    Assert::IsTrue(Engine::JsonValue::Parse(R"({"a": [1, 2.5, true, null], "b": "x\"é🚀"})", root, error));
    const Engine::JsonValue* a = root.Find("a");
    Assert::IsNotNull(a);
    Assert::AreEqual(4, static_cast<int>(a->Items().size()));
    Assert::AreEqual(2.5, a->Items()[1].AsNumber());
    Assert::IsTrue(a->Items()[2].AsBool());
    Assert::IsTrue(a->Items()[3].IsNull());
    std::string b;
    Assert::IsTrue(root.ReadString("b", b));
    Assert::AreEqual(std::string("x\"\xC3\xA9\xF0\x9F\x9A\x80"), b);
  }

  TEST_METHOD(ReadIntWantsAWholeNumber)
  {
    Engine::JsonValue root;
    std::string error;
    Assert::IsTrue(Engine::JsonValue::Parse(R"({"whole": 12, "fraction": 1.5, "text": "3"})", root, error));
    int value = 0;
    Assert::IsTrue(root.ReadInt("whole", value));
    Assert::AreEqual(12, value);
    Assert::IsFalse(root.ReadInt("fraction", value));
    Assert::IsFalse(root.ReadInt("text", value));
    Assert::IsFalse(root.ReadInt("missing", value));
  }

  TEST_METHOD(RejectsMalformedDocuments)
  {
    Engine::JsonValue root;
    std::string error;
    Assert::IsFalse(Engine::JsonValue::Parse(R"({"a": 1,})", root, error));
    Assert::IsFalse(Engine::JsonValue::Parse(R"({"a": 1} x)", root, error));
    Assert::IsFalse(Engine::JsonValue::Parse(R"("unterminated)", root, error));
    Assert::IsFalse(Engine::JsonValue::Parse(std::string(100, '[') + std::string(100, ']'), root, error));
  }
};

TEST_CLASS(SpriteSheetTests)
{
public:
  TEST_METHOD(ReadsAHandWrittenSidecar)
  {
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Engine::SpriteSheet::Parse(SIDECAR, sheet, error));
    Assert::AreEqual(std::string("Test.dds"), sheet.TextureFileName());
    Assert::AreEqual(2, static_cast<int>(sheet.Cells().size()));
    Assert::AreEqual(3, static_cast<int>(sheet.Frames().size()));
    Assert::AreEqual(-1, sheet.Frames()[1].cellIndex);
    Assert::AreEqual(6, sheet.Frames()[2].offsetPixels.y);
    Assert::AreEqual(150u, sheet.Frames()[2].durationMs);

    const Engine::SpriteTag* tag = sheet.FindTag("Spin");
    Assert::IsNotNull(tag);
    Assert::AreEqual(2u, tag->lastFrame);

    const Engine::SpriteSlice* footprint = sheet.FindSliceByPrefix("Footprint_");
    Assert::IsNotNull(footprint);
    Assert::AreEqual(48, footprint->boundsPixels.width);
    Assert::IsNull(sheet.FindSlice("Pivot_D1"));
  }

  TEST_METHOD(RejectsAnotherVersion)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"version\": 1"), 12, "\"version\": 2");
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Engine::SpriteSheet::Parse(json, sheet, error));
  }

  TEST_METHOD(RejectsATagPastTheLastFrame)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"to\": 2"), 7, "\"to\": 3");
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Engine::SpriteSheet::Parse(json, sheet, error));
  }

  TEST_METHOD(RejectsACellOutsideTheTexture)
  {
    std::string json(SIDECAR);
    json.replace(json.find("\"width\": 10, \"height\": 10}]"), 12, "\"width\": 11,");
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsFalse(Engine::SpriteSheet::Parse(json, sheet, error));
  }
};

TEST_CLASS(SpriteAnimatorTests)
{
public:
  TEST_METHOD(LoopsWrapAndHoldsStop)
  {
    Engine::SpriteSheet sheet;
    std::string error;
    Assert::IsTrue(Engine::SpriteSheet::Parse(SIDECAR, sheet, error));
    const Engine::SpriteTag tag = sheet.WholeSheet();
    Assert::AreEqual(300, static_cast<int>(Engine::TagDurationMs(sheet, tag)));

    Assert::AreEqual(0u, Engine::FrameAt(sheet, tag, 99, Engine::PlayMode::Loop).frameIndex);
    Assert::AreEqual(1u, Engine::FrameAt(sheet, tag, 100, Engine::PlayMode::Loop).frameIndex);
    Assert::AreEqual(2u, Engine::FrameAt(sheet, tag, 150, Engine::PlayMode::Loop).frameIndex);
    Assert::AreEqual(0u, Engine::FrameAt(sheet, tag, 300, Engine::PlayMode::Loop).frameIndex);

    const Engine::AnimationPosition held = Engine::FrameAt(sheet, tag, 1000, Engine::PlayMode::Hold);
    Assert::AreEqual(2u, held.frameIndex);
    Assert::IsTrue(held.finished);
    Assert::IsFalse(Engine::FrameAt(sheet, tag, 299, Engine::PlayMode::Hold).finished);
  }
};

} // namespace EngineTests
