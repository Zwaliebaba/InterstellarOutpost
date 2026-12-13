#include "pch.h"

#include "Picking.h"

#include <algorithm>

namespace Game
{

std::optional<PickTarget> Pick(std::span<const DrawnSprite> _drawn, std::span<const std::size_t> _backToFront,
                               Neuron::PixelPoint _cursorWindowPixels, const Neuron::ViewLayout& _layout,
                               std::span<const PickKind> _kinds) noexcept
{
  const Neuron::PixelPoint viewPixel = Neuron::ViewPixelUnder(_layout, _cursorWindowPixels);
  for (auto index = _backToFront.rbegin(); index != _backToFront.rend(); ++index)
  {
    if (*index >= _drawn.size())
    {
      continue;
    }
    const DrawnSprite& sprite = _drawn[*index];
    if (sprite.mask == nullptr || std::ranges::find(_kinds, sprite.target.kind) == _kinds.end())
    {
      continue;
    }
    const Neuron::PixelPoint canvasPixel = viewPixel - sprite.canvasOriginPixels;
    if (sprite.mask->IsOpaque(sprite.frameIndex, canvasPixel.x, canvasPixel.y))
    {
      return sprite.target;
    }
  }
  return std::nullopt;
}

} // namespace Game
