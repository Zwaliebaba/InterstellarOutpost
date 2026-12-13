// The overlay pass's draws (ADR-021): rectangles in window pixels, laid over the upscaled view. Art is drawn at a whole
// number of window pixels to the art pixel, whatever the zoom; text is drawn at the window's own resolution.
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace Neuron
{

class GlyphAtlas;

/// textureSlot for a solid single-colour rectangle, such as a star or a minimap cell.
inline constexpr std::uint32_t SOLID_COLOR_SLOT = 0xFFFFFFFF;

/// The colour that leaves a texel as it is: what OverlayInstance::colorBgra multiplies a texel by.
inline constexpr std::uint32_t UNTINTED_BGRA = 0xFFFFFFFF;

/// One rectangle of the overlay as the GPU reads it. Laid out exactly as OverlayInstance in OverlayVS.hlsl: 44 bytes.
struct OverlayInstance
{
  std::int32_t xPixels = 0; // top-left corner in the window
  std::int32_t yPixels = 0;
  std::uint32_t widthPixels = 0;
  std::uint32_t heightPixels = 0;
  std::uint32_t texelX = 0; // the texture's rectangle, stretched over the window's without filtering
  std::uint32_t texelY = 0;
  std::uint32_t texelWidth = 0;
  std::uint32_t texelHeight = 0;
  std::uint32_t textureSlot = SOLID_COLOR_SLOT;
  std::uint32_t colorBgra = UNTINTED_BGRA; // the solid colour; or, with a texture, what each texel is multiplied by
  std::uint32_t rampIndex = 0;             // as SpriteInstance::rampIndex: 0 draws the texels as baked
};
static_assert(sizeof(OverlayInstance) == 44, "OverlayInstance must match the HLSL structured buffer");

/// A piece of art in a texture: its rectangle and, for a nine-slice, the part of it that stretches.
struct OverlayArt
{
  std::uint32_t textureSlot = SOLID_COLOR_SLOT;
  PixelRect texelRect;
  PixelRect stretchRect; // relative to texelRect; zero-sized for a piece drawn only at its own size
};

/// The overlay instances of one frame, built at one whole-number scale: Scale() window pixels to the art pixel.
class OverlayBatch
{
public:
  /// _scale is held to at least 1.
  explicit OverlayBatch(int _scale) noexcept;

  [[nodiscard]] int Scale() const noexcept
  {
    return m_scale;
  }

  [[nodiscard]] std::span<const OverlayInstance> Instances() const noexcept
  {
    return m_instances;
  }

  /// A rectangle of one colour, in window pixels. Nothing for an empty one.
  void AddSolid(PixelRect _windowRect, std::uint32_t _colorBgra);

  /// _art at its own size with its top-left corner at _windowPixels, each art pixel Scale() window pixels square.
  void AddArt(const OverlayArt& _art, PixelPoint _windowPixels, std::uint32_t _rampIndex = 0);

  /// _art's rectangle stretched over _windowRect without filtering, so a strip one texel across repeats that texel.
  void AddStretched(const OverlayArt& _art, PixelRect _windowRect);

  /// _art as a nine-slice over _windowRect: the corners at their own size, the edges stretched along their length and
  /// the middle both ways. A rectangle smaller than the corners squeezes the middle away rather than overlap them.
  void AddNineSlice(const OverlayArt& _art, PixelRect _windowRect);

  /// _utf8 in _atlas's font, drawn from the texture in _textureSlot with its baseline's left end at _baselinePixels and
  /// tinted _colorBgra. Returns how far the text advances, in window pixels.
  int AddText(const GlyphAtlas& _atlas, std::uint32_t _textureSlot, std::string_view _utf8, PixelPoint _baselinePixels,
              std::uint32_t _colorBgra);

private:
  void AddTexels(PixelRect _texelRect, PixelRect _windowRect, std::uint32_t _textureSlot, std::uint32_t _colorBgra,
                 std::uint32_t _rampIndex);

  std::vector<OverlayInstance> m_instances;
  int m_scale = 1;
};

} // namespace Neuron
