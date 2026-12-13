#include "pch.h"

#include "SpriteSheet.h"

#include "JsonValue.h"

namespace Neuron
{

namespace
{

constexpr int SIDECAR_VERSION = 1;

bool ReadRect(const JsonValue& _object, PixelRect& _outRect)
{
  return _object.ReadInt("x", _outRect.x) && _object.ReadInt("y", _outRect.y) && _object.ReadInt("width", _outRect.width) &&
         _object.ReadInt("height", _outRect.height) && _outRect.width > 0 && _outRect.height > 0;
}

bool Fail(std::string& _outError, std::string _message)
{
  _outError = std::move(_message);
  return false;
}

} // namespace

bool SpriteSheet::Parse(std::string_view _json, SpriteSheet& _outSheet, std::string& _outError)
{
  JsonValue root;
  if (!JsonValue::Parse(_json, root, _outError))
  {
    return false;
  }
  if (root.GetKind() != JsonValue::Kind::Object)
  {
    return Fail(_outError, "the sidecar is not a JSON object");
  }

  SpriteSheet sheet;
  int version = 0;
  if (!root.ReadInt("version", version) || version != SIDECAR_VERSION)
  {
    return Fail(_outError, "unsupported sidecar version");
  }
  std::string textureFormat;
  if (!root.ReadString("textureFormat", textureFormat) || textureFormat != "B8G8R8A8_UNORM")
  {
    return Fail(_outError, "texture format is not B8G8R8A8_UNORM");
  }
  if (!root.ReadString("texture", sheet.m_textureFileName) || !root.ReadInt("textureWidth", sheet.m_textureWidthPixels) ||
      !root.ReadInt("textureHeight", sheet.m_textureHeightPixels) || !root.ReadInt("canvasWidth", sheet.m_canvasWidthPixels) ||
      !root.ReadInt("canvasHeight", sheet.m_canvasHeightPixels))
  {
    return Fail(_outError, "missing texture or canvas fields");
  }
  if (sheet.m_canvasWidthPixels <= 0 || sheet.m_canvasHeightPixels <= 0)
  {
    return Fail(_outError, "empty canvas");
  }

  const JsonValue* cells = root.Find("cells");
  const JsonValue* frames = root.Find("frames");
  const JsonValue* tags = root.Find("tags");
  const JsonValue* slices = root.Find("slices");
  if (cells == nullptr || frames == nullptr || tags == nullptr || slices == nullptr || cells->GetKind() != JsonValue::Kind::Array ||
      frames->GetKind() != JsonValue::Kind::Array || tags->GetKind() != JsonValue::Kind::Array ||
      slices->GetKind() != JsonValue::Kind::Array)
  {
    return Fail(_outError, "missing cells, frames, tags or slices");
  }

  for (const JsonValue& cell : cells->Items())
  {
    PixelRect rect;
    if (!ReadRect(cell, rect) || rect.x < 0 || rect.y < 0 || rect.x + rect.width > sheet.m_textureWidthPixels ||
        rect.y + rect.height > sheet.m_textureHeightPixels)
    {
      return Fail(_outError, "cell " + std::to_string(sheet.m_cells.size()) + " is not inside the texture");
    }
    sheet.m_cells.push_back(rect);
  }

  for (const JsonValue& frame : frames->Items())
  {
    SpriteFrame parsed;
    const std::string where = "frame " + std::to_string(sheet.m_frames.size());
    const JsonValue* cell = frame.Find("cell");
    if (cell == nullptr)
    {
      return Fail(_outError, where + " has no cell");
    }
    if (!cell->IsNull())
    {
      if (!frame.ReadInt("cell", parsed.cellIndex) || parsed.cellIndex < 0 || parsed.cellIndex >= static_cast<int>(sheet.m_cells.size()))
      {
        return Fail(_outError, where + " names a cell that does not exist");
      }
    }
    int durationMs = 0;
    if (!frame.ReadInt("offsetX", parsed.offsetPixels.x) || !frame.ReadInt("offsetY", parsed.offsetPixels.y) ||
        !frame.ReadInt("durationMs", durationMs) || durationMs <= 0)
    {
      return Fail(_outError, where + " has a bad offset or duration");
    }
    parsed.durationMs = static_cast<std::uint32_t>(durationMs);
    sheet.m_frames.push_back(parsed);
  }
  if (sheet.m_frames.empty())
  {
    return Fail(_outError, "no frames");
  }

  for (const JsonValue& tag : tags->Items())
  {
    SpriteTag parsed;
    int first = 0;
    int last = 0;
    if (!tag.ReadString("name", parsed.name) || !tag.ReadInt("from", first) || !tag.ReadInt("to", last) || first < 0 || last < first ||
        last >= static_cast<int>(sheet.m_frames.size()))
    {
      return Fail(_outError, "tag " + std::to_string(sheet.m_tags.size()) + " is malformed or out of range");
    }
    parsed.firstFrame = static_cast<std::uint32_t>(first);
    parsed.lastFrame = static_cast<std::uint32_t>(last);
    sheet.m_tags.push_back(std::move(parsed));
  }

  for (const JsonValue& slice : slices->Items())
  {
    SpriteSlice parsed;
    const JsonValue* keys = slice.Find("keys");
    if (!slice.ReadString("name", parsed.name) || keys == nullptr || keys->GetKind() != JsonValue::Kind::Array || keys->Items().empty() ||
        !ReadRect(keys->Items().front(), parsed.boundsPixels))
    {
      return Fail(_outError, "slice " + std::to_string(sheet.m_slices.size()) + " is malformed");
    }
    // Aseprite's nine-patch centre is relative to the slice, and lies inside it.
    if (const JsonValue* center = keys->Items().front().Find("center"); center != nullptr)
    {
      PixelRect centerPixels;
      if (!ReadRect(*center, centerPixels) || centerPixels.x < 0 || centerPixels.y < 0 ||
          centerPixels.x + centerPixels.width > parsed.boundsPixels.width ||
          centerPixels.y + centerPixels.height > parsed.boundsPixels.height)
      {
        return Fail(_outError, "slice " + parsed.name + " has a malformed centre");
      }
      parsed.centerPixels = centerPixels;
    }
    sheet.m_slices.push_back(std::move(parsed));
  }

  _outSheet = std::move(sheet);
  return true;
}

const SpriteTag* SpriteSheet::FindTag(std::string_view _name) const noexcept
{
  for (const SpriteTag& tag : m_tags)
  {
    if (tag.name == _name)
    {
      return &tag;
    }
  }
  return nullptr;
}

const SpriteSlice* SpriteSheet::FindSlice(std::string_view _name) const noexcept
{
  for (const SpriteSlice& slice : m_slices)
  {
    if (slice.name == _name)
    {
      return &slice;
    }
  }
  return nullptr;
}

const SpriteSlice* SpriteSheet::FindSliceByPrefix(std::string_view _prefix) const noexcept
{
  for (const SpriteSlice& slice : m_slices)
  {
    if (slice.name.starts_with(_prefix))
    {
      return &slice;
    }
  }
  return nullptr;
}

SpriteTag SpriteSheet::WholeSheet() const
{
  return SpriteTag{"", 0, static_cast<std::uint32_t>(m_frames.size() - 1)};
}

} // namespace Neuron
