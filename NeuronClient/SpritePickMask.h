// Which pixels of a sprite's frames are drawn: one bit a pixel, built on the CPU from the texels the GPU samples, so a click
// can be tested against a sprite's shape rather than its rectangle.
#pragma once

#include "DdsTexture.h"
#include "IsoProjection.h"
#include "SpriteSheet.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Neuron
{

/// The opaque pixels of every frame of one sprite sheet. A texel is opaque when its alpha is not zero: exactly the texels
/// SpritesPS.hlsl draws rather than discards. Identical frames share a cell in the bake, and share its mask here.
class SpritePickMask
{
public:
  /// Builds the masks of every cell of _sheet from _texture, the sheet's own texture as the bake wrote it, before it is
  /// uploaded. False, with a reason, if the texture is not the size the sheet says or a cell reaches outside it.
  [[nodiscard]] static bool Build(const SpriteSheet& _sheet, const DdsTexture& _texture, SpritePickMask& _outMask, std::string& _outError);

  /// Whether frame _frameIndex draws the pixel at (_xPixels, _yPixels) on the sprite's canvas, measured from the canvas's
  /// top-left corner. False outside the frame, for an empty frame and for a frame the sheet does not have.
  [[nodiscard]] bool IsOpaque(std::uint32_t _frameIndex, int _xPixels, int _yPixels) const noexcept;

  /// The smallest rectangle on the canvas holding every opaque pixel of frame _frameIndex; nothing for an empty frame or one
  /// the sheet does not have.
  [[nodiscard]] std::optional<PixelRect> OpaqueBounds(std::uint32_t _frameIndex) const noexcept;

  /// What the masks hold: one bit a pixel of every cell, each row rounded up to a whole byte.
  [[nodiscard]] std::size_t MaskBytes() const noexcept
  {
    return m_bits.size();
  }

private:
  struct Cell
  {
    int widthPixels = 0;
    int heightPixels = 0;
    int rowBytes = 0;
    std::size_t firstByte = 0;             // into m_bits
    std::optional<PixelRect> opaquePixels; // within the cell
  };

  /// Where a frame's cell sits on the canvas.
  struct Frame
  {
    int cellIndex = -1; // -1: an empty frame
    PixelPoint offsetPixels;
  };

  std::vector<Cell> m_cells;
  std::vector<Frame> m_frames;
  std::vector<std::uint8_t> m_bits;
};

} // namespace Neuron
