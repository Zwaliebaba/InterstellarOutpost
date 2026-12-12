#include "pch.h"

#include "FootprintSlice.h"

#include <charconv>

namespace Game
{

namespace
{

constexpr std::string_view FOOTPRINT_PREFIX = "Footprint_";

bool ReadPositiveInt(std::string_view _text, int& _outValue) noexcept
{
  const auto [end, error] = std::from_chars(_text.data(), _text.data() + _text.size(), _outValue);
  return error == std::errc{} && end == _text.data() + _text.size() && _outValue > 0;
}

} // namespace

std::optional<FootprintSlice> ReadFootprint(const Neuron::SpriteSheet& _sheet)
{
  const Neuron::SpriteSlice* slice = _sheet.FindSliceByPrefix(FOOTPRINT_PREFIX);
  if (slice == nullptr)
  {
    return std::nullopt;
  }
  const std::string_view size = std::string_view(slice->name).substr(FOOTPRINT_PREFIX.size());
  const std::size_t separator = size.find('x');
  FootprintSlice footprint;
  if (separator == std::string_view::npos || !ReadPositiveInt(size.substr(0, separator), footprint.sizeXTiles) ||
      !ReadPositiveInt(size.substr(separator + 1), footprint.sizeYTiles))
  {
    return std::nullopt;
  }
  const int sumTiles = footprint.sizeXTiles + footprint.sizeYTiles;
  const Neuron::PixelRect& rect = slice->boundsPixels;
  if (rect.width != Neuron::TILE_HALF_WIDTH_PIXELS * sumTiles || rect.height != Neuron::TILE_HALF_HEIGHT_PIXELS * sumTiles)
  {
    return std::nullopt;
  }
  footprint.topCornerPixels = {rect.x + Neuron::TILE_HALF_WIDTH_PIXELS * footprint.sizeYTiles, rect.y};
  return footprint;
}

} // namespace Game
