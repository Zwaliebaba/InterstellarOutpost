#include "pch.h"

#include "SpritePickMask.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

namespace Neuron
{

namespace
{

constexpr std::size_t BYTES_PER_TEXEL = 4; // B8G8R8A8_UNORM
constexpr std::size_t ALPHA_BYTE = 3;

} // namespace

bool SpritePickMask::Build(const SpriteSheet& _sheet, const DdsTexture& _texture, SpritePickMask& _outMask, std::string& _outError)
{
  const int textureWidth = static_cast<int>(_texture.WidthPixels());
  const int textureHeight = static_cast<int>(_texture.HeightPixels());
  if (textureWidth != _sheet.TextureWidthPixels() || textureHeight != _sheet.TextureHeightPixels())
  {
    _outError = "the texture's size does not match its sidecar";
    return false;
  }
  const std::span<const std::byte> texels = _texture.Pixels();

  SpritePickMask mask;
  mask.m_cells.reserve(_sheet.Cells().size());
  std::size_t totalBytes = 0;
  for (const PixelRect& cell : _sheet.Cells())
  {
    totalBytes += static_cast<std::size_t>((std::max(cell.width, 0) + 7) / 8) * static_cast<std::size_t>(std::max(cell.height, 0));
  }
  mask.m_bits.reserve(totalBytes);
  for (const PixelRect& cell : _sheet.Cells())
  {
    if (cell.x < 0 || cell.y < 0 || cell.width < 0 || cell.height < 0 || cell.x + cell.width > textureWidth ||
        cell.y + cell.height > textureHeight)
    {
      _outError = "a cell reaches outside the texture";
      return false;
    }
    Cell built;
    built.widthPixels = cell.width;
    built.heightPixels = cell.height;
    built.rowBytes = (cell.width + 7) / 8;
    built.firstByte = mask.m_bits.size();
    mask.m_bits.resize(mask.m_bits.size() + static_cast<std::size_t>(built.rowBytes) * static_cast<std::size_t>(cell.height));

    int minX = cell.width;
    int minY = cell.height;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < cell.height; ++y)
    {
      const std::size_t rowTexel =
        static_cast<std::size_t>(cell.y + y) * static_cast<std::size_t>(textureWidth) + static_cast<std::size_t>(cell.x);
      for (int x = 0; x < cell.width; ++x)
      {
        const std::size_t alphaIndex = (rowTexel + static_cast<std::size_t>(x)) * BYTES_PER_TEXEL + ALPHA_BYTE;
        if (std::to_integer<std::uint8_t>(texels[alphaIndex]) == 0)
        {
          continue;
        }
        const std::size_t byteIndex =
          built.firstByte + static_cast<std::size_t>(y) * static_cast<std::size_t>(built.rowBytes) + static_cast<std::size_t>(x / 8);
        mask.m_bits[byteIndex] = static_cast<std::uint8_t>(mask.m_bits[byteIndex] | (1u << (x % 8)));
        minX = std::min(minX, x);
        minY = std::min(minY, y);
        maxX = std::max(maxX, x);
        maxY = std::max(maxY, y);
      }
    }
    if (maxX >= 0)
    {
      built.opaquePixels = PixelRect{minX, minY, maxX - minX + 1, maxY - minY + 1};
    }
    mask.m_cells.push_back(built);
  }

  mask.m_frames.reserve(_sheet.Frames().size());
  for (const SpriteFrame& frame : _sheet.Frames())
  {
    if (frame.cellIndex >= static_cast<int>(mask.m_cells.size()))
    {
      _outError = "a frame names a cell the sheet does not have";
      return false;
    }
    mask.m_frames.push_back({frame.cellIndex, frame.offsetPixels});
  }
  _outMask = std::move(mask);
  return true;
}

bool SpritePickMask::IsOpaque(std::uint32_t _frameIndex, int _xPixels, int _yPixels) const noexcept
{
  if (_frameIndex >= m_frames.size() || m_frames[_frameIndex].cellIndex < 0)
  {
    return false;
  }
  const Frame& frame = m_frames[_frameIndex];
  const Cell& cell = m_cells[static_cast<std::size_t>(frame.cellIndex)];
  const int x = _xPixels - frame.offsetPixels.x;
  const int y = _yPixels - frame.offsetPixels.y;
  if (x < 0 || y < 0 || x >= cell.widthPixels || y >= cell.heightPixels)
  {
    return false;
  }
  const std::size_t byteIndex =
    cell.firstByte + static_cast<std::size_t>(y) * static_cast<std::size_t>(cell.rowBytes) + static_cast<std::size_t>(x / 8);
  return (m_bits[byteIndex] & (1u << (x % 8))) != 0;
}

std::optional<PixelRect> SpritePickMask::OpaqueBounds(std::uint32_t _frameIndex) const noexcept
{
  if (_frameIndex >= m_frames.size() || m_frames[_frameIndex].cellIndex < 0)
  {
    return std::nullopt;
  }
  const Frame& frame = m_frames[_frameIndex];
  const std::optional<PixelRect>& opaque = m_cells[static_cast<std::size_t>(frame.cellIndex)].opaquePixels;
  if (!opaque.has_value())
  {
    return std::nullopt;
  }
  return PixelRect{opaque->x + frame.offsetPixels.x, opaque->y + frame.offsetPixels.y, opaque->width, opaque->height};
}

} // namespace Neuron
