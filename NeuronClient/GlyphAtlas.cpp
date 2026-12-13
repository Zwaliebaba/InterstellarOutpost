#include "pch.h"

#include "GlyphAtlas.h"

#include <algorithm>
#include <cmath>

namespace Neuron
{

namespace
{

constexpr char32_t REPLACEMENT_CHARACTER = 0xFFFD;
constexpr char32_t MISSING_GLYPH_STAND_IN = U'?';

/// Where a glyph's image lands in the atlas.
struct Placement
{
  std::size_t imageIndex = 0;
  PixelPoint topLeftPixels;
};

int RoundToWholePixel(float _pixels) noexcept
{
  return static_cast<int>(std::floor(_pixels + 0.5f));
}

} // namespace

GlyphAtlas GlyphAtlas::Pack(std::span<const GlyphImage> _images, std::vector<KerningPair> _kerning)
{
  const auto drawn = [](const GlyphImage& _image)
  {
    return _image.widthPixels > 0 && _image.heightPixels > 0 &&
           _image.coverage.size() == static_cast<std::size_t>(_image.widthPixels) * static_cast<std::size_t>(_image.heightPixels);
  };

  // Shelves, tallest first, as the sprite bake packs its cells (ADR-001).
  std::vector<std::size_t> order;
  int areaPixels = 0;
  int widestPixels = 0;
  for (std::size_t index = 0; index < _images.size(); ++index)
  {
    if (drawn(_images[index]))
    {
      order.push_back(index);
      areaPixels += (_images[index].widthPixels + GLYPH_GAP_PIXELS) * (_images[index].heightPixels + GLYPH_GAP_PIXELS);
      widestPixels = std::max(widestPixels, _images[index].widthPixels);
    }
  }
  std::ranges::stable_sort(order,
                           [&_images](std::size_t _a, std::size_t _b) { return _images[_a].heightPixels > _images[_b].heightPixels; });
  const int shelfWidthPixels = std::max(widestPixels, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(areaPixels)))));

  std::vector<Placement> placements;
  placements.reserve(order.size());
  int x = 0;
  int y = 0;
  int shelfHeightPixels = 0;
  GlyphAtlas atlas;
  for (const std::size_t index : order)
  {
    const GlyphImage& image = _images[index];
    if (x > 0 && x + image.widthPixels > shelfWidthPixels)
    {
      x = 0;
      y += shelfHeightPixels + GLYPH_GAP_PIXELS;
      shelfHeightPixels = 0;
    }
    placements.push_back({index, {x, y}});
    atlas.m_widthPixels = std::max(atlas.m_widthPixels, x + image.widthPixels);
    atlas.m_heightPixels = std::max(atlas.m_heightPixels, y + image.heightPixels);
    x += image.widthPixels + GLYPH_GAP_PIXELS;
    shelfHeightPixels = std::max(shelfHeightPixels, image.heightPixels);
  }

  // White texels with the coverage as alpha: the overlay's tint gives the colour.
  atlas.m_pixels.assign(static_cast<std::size_t>(atlas.m_widthPixels) * static_cast<std::size_t>(atlas.m_heightPixels) * 4, std::byte{0});
  atlas.m_glyphs.reserve(_images.size());
  for (const GlyphImage& image : _images)
  {
    atlas.m_glyphs.push_back({image.codePoint, {}, image.offsetPixels, image.advancePixels});
  }
  for (const Placement& placement : placements)
  {
    const GlyphImage& image = _images[placement.imageIndex];
    atlas.m_glyphs[placement.imageIndex].texelRect = {placement.topLeftPixels.x, placement.topLeftPixels.y, image.widthPixels,
                                                      image.heightPixels};
    for (int row = 0; row < image.heightPixels; ++row)
    {
      for (int column = 0; column < image.widthPixels; ++column)
      {
        const std::uint8_t coverage =
          image.coverage[(static_cast<std::size_t>(row) * static_cast<std::size_t>(image.widthPixels)) + static_cast<std::size_t>(column)];
        const std::size_t texel =
          (static_cast<std::size_t>(placement.topLeftPixels.y + row) * static_cast<std::size_t>(atlas.m_widthPixels) +
           static_cast<std::size_t>(placement.topLeftPixels.x + column)) *
          4;
        if (coverage != 0)
        {
          atlas.m_pixels[texel] = std::byte{0xFF};
          atlas.m_pixels[texel + 1] = std::byte{0xFF};
          atlas.m_pixels[texel + 2] = std::byte{0xFF};
          atlas.m_pixels[texel + 3] = static_cast<std::byte>(coverage);
        }
      }
    }
  }
  std::ranges::stable_sort(atlas.m_glyphs, {}, &Glyph::codePoint);
  atlas.m_kerning = std::move(_kerning);
  std::ranges::sort(atlas.m_kerning, [](const KerningPair& _a, const KerningPair& _b)
                    { return _a.left != _b.left ? _a.left < _b.left : _a.right < _b.right; });
  return atlas;
}

const Glyph* GlyphAtlas::Find(char32_t _codePoint) const noexcept
{
  const auto found = std::ranges::lower_bound(m_glyphs, _codePoint, {}, &Glyph::codePoint);
  return found != m_glyphs.end() && found->codePoint == _codePoint ? &*found : nullptr;
}

const Glyph* GlyphAtlas::GlyphFor(char32_t _codePoint) const noexcept
{
  const Glyph* glyph = Find(_codePoint);
  return glyph != nullptr ? glyph : Find(MISSING_GLYPH_STAND_IN);
}

float GlyphAtlas::KerningPixels(char32_t _left, char32_t _right) const noexcept
{
  const auto found = std::ranges::lower_bound(m_kerning, KerningPair{_left, _right, 0.0f}, [](const KerningPair& _a, const KerningPair& _b)
                                              { return _a.left != _b.left ? _a.left < _b.left : _a.right < _b.right; });
  return found != m_kerning.end() && found->left == _left && found->right == _right ? found->adjustPixels : 0.0f;
}

float GlyphAtlas::WalkPen(std::string_view _utf8, std::vector<PlacedGlyph>* _outPlaced) const
{
  float penPixels = 0.0f;
  const Glyph* previous = nullptr;
  for (const char32_t codePoint : DecodeUtf8(_utf8))
  {
    const Glyph* glyph = GlyphFor(codePoint);
    if (glyph == nullptr)
    {
      continue;
    }
    if (previous != nullptr)
    {
      penPixels += KerningPixels(previous->codePoint, glyph->codePoint);
    }
    if (_outPlaced != nullptr)
    {
      _outPlaced->push_back({glyph, {RoundToWholePixel(penPixels) + glyph->offsetPixels.x, glyph->offsetPixels.y}});
    }
    penPixels += glyph->advancePixels;
    previous = glyph;
  }
  return penPixels;
}

std::vector<PlacedGlyph> GlyphAtlas::Layout(std::string_view _utf8) const
{
  std::vector<PlacedGlyph> placed;
  static_cast<void>(WalkPen(_utf8, &placed));
  return placed;
}

int GlyphAtlas::AdvancePixels(std::string_view _utf8) const
{
  return RoundToWholePixel(WalkPen(_utf8, nullptr));
}

std::u32string DecodeUtf8(std::string_view _utf8)
{
  std::u32string decoded;
  decoded.reserve(_utf8.size());
  std::size_t index = 0;
  while (index < _utf8.size())
  {
    const auto lead = static_cast<std::uint8_t>(_utf8[index]);
    int continuationCount = 0;
    char32_t codePoint = 0;
    char32_t least = 0; // the smallest code point this length may encode: anything less is an overlong form
    if (lead < 0x80)
    {
      codePoint = lead;
    }
    else if ((lead & 0xE0) == 0xC0)
    {
      continuationCount = 1;
      codePoint = lead & 0x1Fu;
      least = 0x80;
    }
    else if ((lead & 0xF0) == 0xE0)
    {
      continuationCount = 2;
      codePoint = lead & 0x0Fu;
      least = 0x800;
    }
    else if ((lead & 0xF8) == 0xF0)
    {
      continuationCount = 3;
      codePoint = lead & 0x07u;
      least = 0x10000;
    }
    else
    {
      decoded.push_back(REPLACEMENT_CHARACTER);
      ++index;
      continue;
    }

    bool wellFormed = index + static_cast<std::size_t>(continuationCount) < _utf8.size();
    for (int follow = 1; wellFormed && follow <= continuationCount; ++follow)
    {
      const auto next = static_cast<std::uint8_t>(_utf8[index + static_cast<std::size_t>(follow)]);
      wellFormed = (next & 0xC0) == 0x80;
      codePoint = (codePoint << 6) | (next & 0x3Fu);
    }
    if (!wellFormed || codePoint < least || codePoint > 0x10FFFF || (codePoint >= 0xD800 && codePoint <= 0xDFFF))
    {
      decoded.push_back(REPLACEMENT_CHARACTER);
      ++index;
      continue;
    }
    decoded.push_back(codePoint);
    index += 1 + static_cast<std::size_t>(continuationCount);
  }
  return decoded;
}

} // namespace Neuron
