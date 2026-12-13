#include "pch.h"

#include "OverlayBatch.h"

#include "GlyphAtlas.h"

#include <algorithm>
#include <array>

namespace Neuron
{

OverlayBatch::OverlayBatch(int _scale) noexcept
  : m_scale(std::max(1, _scale))
{
}

void OverlayBatch::AddSolid(PixelRect _windowRect, std::uint32_t _colorBgra)
{
  if (_windowRect.width <= 0 || _windowRect.height <= 0)
  {
    return;
  }
  OverlayInstance& instance = m_instances.emplace_back();
  instance.xPixels = _windowRect.x;
  instance.yPixels = _windowRect.y;
  instance.widthPixels = static_cast<std::uint32_t>(_windowRect.width);
  instance.heightPixels = static_cast<std::uint32_t>(_windowRect.height);
  instance.textureSlot = SOLID_COLOR_SLOT;
  instance.colorBgra = _colorBgra;
}

void OverlayBatch::AddArt(const OverlayArt& _art, PixelPoint _windowPixels, std::uint32_t _rampIndex)
{
  AddTexels(_art.texelRect, {_windowPixels.x, _windowPixels.y, _art.texelRect.width * m_scale, _art.texelRect.height * m_scale},
            _art.textureSlot, UNTINTED_BGRA, _rampIndex);
}

void OverlayBatch::AddStretched(const OverlayArt& _art, PixelRect _windowRect)
{
  AddTexels(_art.texelRect, _windowRect, _art.textureSlot, UNTINTED_BGRA, 0);
}

void OverlayBatch::AddNineSlice(const OverlayArt& _art, PixelRect _windowRect)
{
  // Three columns and three rows, in texels and in window pixels: the fixed corners at the scale, the middle what is left.
  const PixelRect& texels = _art.texelRect;
  const PixelRect& middle = _art.stretchRect;
  const std::array<int, 4> texelXs{0, middle.x, middle.x + middle.width, texels.width};
  const std::array<int, 4> texelYs{0, middle.y, middle.y + middle.height, texels.height};
  const int leftPixels = std::min(middle.x * m_scale, _windowRect.width / 2);
  const int rightPixels = std::min((texels.width - middle.x - middle.width) * m_scale, _windowRect.width - leftPixels);
  const int topPixels = std::min(middle.y * m_scale, _windowRect.height / 2);
  const int bottomPixels = std::min((texels.height - middle.y - middle.height) * m_scale, _windowRect.height - topPixels);
  const std::array<int, 4> windowXs{_windowRect.x, _windowRect.x + leftPixels, _windowRect.x + _windowRect.width - rightPixels,
                                    _windowRect.x + _windowRect.width};
  const std::array<int, 4> windowYs{_windowRect.y, _windowRect.y + topPixels, _windowRect.y + _windowRect.height - bottomPixels,
                                    _windowRect.y + _windowRect.height};
  for (std::size_t row = 0; row < 3; ++row)
  {
    for (std::size_t column = 0; column < 3; ++column)
    {
      AddTexels(
        {texels.x + texelXs[column], texels.y + texelYs[row], texelXs[column + 1] - texelXs[column], texelYs[row + 1] - texelYs[row]},
        {windowXs[column], windowYs[row], windowXs[column + 1] - windowXs[column], windowYs[row + 1] - windowYs[row]}, _art.textureSlot,
        UNTINTED_BGRA, 0);
    }
  }
}

int OverlayBatch::AddText(const GlyphAtlas& _atlas, std::uint32_t _textureSlot, std::string_view _utf8, PixelPoint _baselinePixels,
                          std::uint32_t _colorBgra)
{
  for (const PlacedGlyph& placed : _atlas.Layout(_utf8))
  {
    const PixelRect& texels = placed.glyph->texelRect;
    AddTexels(texels, {_baselinePixels.x + placed.topLeftPixels.x, _baselinePixels.y + placed.topLeftPixels.y, texels.width, texels.height},
              _textureSlot, _colorBgra, 0);
  }
  return _atlas.AdvancePixels(_utf8);
}

void OverlayBatch::AddTexels(PixelRect _texelRect, PixelRect _windowRect, std::uint32_t _textureSlot, std::uint32_t _colorBgra,
                             std::uint32_t _rampIndex)
{
  if (_texelRect.width <= 0 || _texelRect.height <= 0 || _windowRect.width <= 0 || _windowRect.height <= 0)
  {
    return;
  }
  OverlayInstance& instance = m_instances.emplace_back();
  instance.xPixels = _windowRect.x;
  instance.yPixels = _windowRect.y;
  instance.widthPixels = static_cast<std::uint32_t>(_windowRect.width);
  instance.heightPixels = static_cast<std::uint32_t>(_windowRect.height);
  instance.texelX = static_cast<std::uint32_t>(_texelRect.x);
  instance.texelY = static_cast<std::uint32_t>(_texelRect.y);
  instance.texelWidth = static_cast<std::uint32_t>(_texelRect.width);
  instance.texelHeight = static_cast<std::uint32_t>(_texelRect.height);
  instance.textureSlot = _textureSlot;
  instance.colorBgra = _colorBgra;
  instance.rampIndex = _rampIndex;
}

} // namespace Neuron
