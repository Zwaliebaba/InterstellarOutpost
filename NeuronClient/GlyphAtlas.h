// A font's glyphs packed into one texture, and text laid out from them (ADR-021). The glyphs come from DirectWrite
// (GlyphRasterizer); packing and layout are plain arithmetic.
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Neuron
{

/// Which font to rasterize, at what size, and which characters.
struct FontRequest
{
  std::wstring familyName;   // looked up in the system's font collection
  int weight = 400;          // as DWRITE_FONT_WEIGHT: 400 regular, 600 semibold, 700 bold
  float emPixels = 16.0f;    // the em, in window pixels
  std::u32string codePoints; // every character the text will use
};

/// One glyph as the rasterizer hands it over: its coverage, one byte a pixel, rows packed, and where it sits.
struct GlyphImage
{
  char32_t codePoint = 0;
  int widthPixels = 0; // 0 for a glyph with nothing to draw, such as a space
  int heightPixels = 0;
  PixelPoint offsetPixels;    // the image's top-left corner from the pen, which stands on the baseline
  float advancePixels = 0.0f; // how far the pen moves after it
  std::vector<std::uint8_t> coverage;
};

/// How much closer or further apart two characters stand than their advances say, in window pixels.
struct KerningPair
{
  char32_t left = 0;
  char32_t right = 0;
  float adjustPixels = 0.0f;
};

/// A glyph in the atlas.
struct Glyph
{
  char32_t codePoint = 0;
  PixelRect texelRect; // zero-sized for a glyph with nothing to draw
  PixelPoint offsetPixels;
  float advancePixels = 0.0f;
};

/// A glyph of a laid-out line: its image's top-left corner from the baseline's left end, in whole window pixels.
struct PlacedGlyph
{
  const Glyph* glyph = nullptr;
  PixelPoint topLeftPixels;
};

/// The glyph images packed on shelves into one B8G8R8A8 texture, white with the coverage as alpha, and the metrics to
/// lay text out with. A character with no glyph is drawn as '?', or skipped if the font has no '?' either.
class GlyphAtlas
{
public:
  /// GLYPH_GAP_PIXELS of transparent texels between images, so no glyph reads its neighbour.
  static constexpr int GLYPH_GAP_PIXELS = 1;

  /// Packs _images tallest first, on shelves about as wide as the square root of their area. A glyph whose image is
  /// the wrong size for its coverage is packed with nothing to draw.
  [[nodiscard]] static GlyphAtlas Pack(std::span<const GlyphImage> _images, std::vector<KerningPair> _kerning);

  [[nodiscard]] int WidthPixels() const noexcept
  {
    return m_widthPixels;
  }
  [[nodiscard]] int HeightPixels() const noexcept
  {
    return m_heightPixels;
  }

  /// B8G8R8A8_UNORM texels, rows packed with no padding.
  [[nodiscard]] std::span<const std::byte> Pixels() const noexcept
  {
    return m_pixels;
  }

  [[nodiscard]] const Glyph* Find(char32_t _codePoint) const noexcept;

  /// The extra space between _left and _right, 0 for a pair the font does not kern.
  [[nodiscard]] float KerningPixels(char32_t _left, char32_t _right) const noexcept;

  /// _utf8 on one line from the baseline's left end. The pen moves in fractions of a pixel; each glyph is placed at the
  /// pen rounded to the nearest whole pixel.
  [[nodiscard]] std::vector<PlacedGlyph> Layout(std::string_view _utf8) const;

  /// How far _utf8 moves the pen, rounded to the nearest whole pixel.
  [[nodiscard]] int AdvancePixels(std::string_view _utf8) const;

private:
  [[nodiscard]] const Glyph* GlyphFor(char32_t _codePoint) const noexcept;

  /// Moves the pen along _utf8 and returns where it ends; places each glyph into _outPlaced if it is given.
  [[nodiscard]] float WalkPen(std::string_view _utf8, std::vector<PlacedGlyph>* _outPlaced) const;

  std::vector<Glyph> m_glyphs; // sorted by code point
  std::vector<KerningPair> m_kerning;
  std::vector<std::byte> m_pixels;
  int m_widthPixels = 1;
  int m_heightPixels = 1;
};

/// _utf8 as code points. A byte that does not start or continue a well-formed sequence becomes U+FFFD.
[[nodiscard]] std::u32string DecodeUtf8(std::string_view _utf8);

} // namespace Neuron
