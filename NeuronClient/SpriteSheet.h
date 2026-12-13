// A sprite's frames, tags and slices, read from the version-1 JSON sidecar the bake writes (ADR-001).
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Neuron
{

/// One frame: which cell of the texture it shows, where the trimmed cell sits on the canvas, and for how long.
struct SpriteFrame
{
  int cellIndex = -1; // -1: an empty frame
  PixelPoint offsetPixels;
  std::uint32_t durationMs = 0;
};

/// A named run of frames, inclusive at both ends.
struct SpriteTag
{
  std::string name;
  std::uint32_t firstFrame = 0;
  std::uint32_t lastFrame = 0;
};

/// A named rectangle on the canvas; for the 1 x 1 point slices, just a position.
struct SpriteSlice
{
  std::string name;
  PixelRect boundsPixels;
  std::optional<PixelRect> centerPixels; // a nine-patch slice's centre, relative to boundsPixels: the part that stretches
};

class SpriteSheet
{
public:
  [[nodiscard]] static bool Parse(std::string_view _json, SpriteSheet& _outSheet, std::string& _outError);

  [[nodiscard]] const std::string& TextureFileName() const noexcept
  {
    return m_textureFileName;
  }
  [[nodiscard]] int TextureWidthPixels() const noexcept
  {
    return m_textureWidthPixels;
  }
  [[nodiscard]] int TextureHeightPixels() const noexcept
  {
    return m_textureHeightPixels;
  }
  [[nodiscard]] int CanvasWidthPixels() const noexcept
  {
    return m_canvasWidthPixels;
  }
  [[nodiscard]] int CanvasHeightPixels() const noexcept
  {
    return m_canvasHeightPixels;
  }

  /// Cell rectangles in texture pixels.
  [[nodiscard]] const std::vector<PixelRect>& Cells() const noexcept
  {
    return m_cells;
  }
  [[nodiscard]] const std::vector<SpriteFrame>& Frames() const noexcept
  {
    return m_frames;
  }
  [[nodiscard]] const std::vector<SpriteTag>& Tags() const noexcept
  {
    return m_tags;
  }
  [[nodiscard]] const std::vector<SpriteSlice>& Slices() const noexcept
  {
    return m_slices;
  }

  [[nodiscard]] const SpriteTag* FindTag(std::string_view _name) const noexcept;
  [[nodiscard]] const SpriteSlice* FindSlice(std::string_view _name) const noexcept;

  /// The first slice whose name starts with _prefix, such as "Footprint_".
  [[nodiscard]] const SpriteSlice* FindSliceByPrefix(std::string_view _prefix) const noexcept;

  /// A tag covering every frame, for sprites that loop as a whole sheet.
  [[nodiscard]] SpriteTag WholeSheet() const;

private:
  std::string m_textureFileName;
  int m_textureWidthPixels = 0;
  int m_textureHeightPixels = 0;
  int m_canvasWidthPixels = 0;
  int m_canvasHeightPixels = 0;
  std::vector<PixelRect> m_cells;
  std::vector<SpriteFrame> m_frames;
  std::vector<SpriteTag> m_tags;
  std::vector<SpriteSlice> m_slices;
};

} // namespace Neuron
