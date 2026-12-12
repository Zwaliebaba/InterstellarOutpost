#include "pch.h"

#include "StationField.h"

#include "FlightTuning.h"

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

Engine::WorldRect FootprintWorld(const StationPlacement& _placement) noexcept
{
  return {static_cast<float>(_placement.columnTiles), static_cast<float>(_placement.rowTiles),
          static_cast<float>(_placement.columnTiles + _placement.sizeXTiles),
          static_cast<float>(_placement.rowTiles + _placement.sizeYTiles)};
}

Engine::WorldRect FieldWorld() noexcept
{
  return {0.0f, 0.0f, static_cast<float>(FIELD_SIZE_TILES), static_cast<float>(FIELD_SIZE_TILES)};
}

std::optional<FootprintSlice> ReadFootprint(const Engine::SpriteSheet& _sheet)
{
  const Engine::SpriteSlice* slice = _sheet.FindSliceByPrefix(FOOTPRINT_PREFIX);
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
  const Engine::PixelRect& rect = slice->boundsPixels;
  if (rect.width != Engine::TILE_HALF_WIDTH_PIXELS * sumTiles || rect.height != Engine::TILE_HALF_HEIGHT_PIXELS * sumTiles)
  {
    return std::nullopt;
  }
  footprint.topCornerPixels = {rect.x + Engine::TILE_HALF_WIDTH_PIXELS * footprint.sizeYTiles, rect.y};
  return footprint;
}

} // namespace Game
