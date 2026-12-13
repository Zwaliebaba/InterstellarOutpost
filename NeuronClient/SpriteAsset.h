// One baked sprite as the game uses it: its sheet, and the texture slot the renderer gave its pixels.
#pragma once

#include "IsoProjection.h"
#include "SpritePickMask.h"
#include "SpriteRenderer.h"
#include "SpriteSheet.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace Neuron
{

class SpriteAsset
{
public:
  /// Reads `<name>.json` and the texture it names from the same folder, and uploads the texture. Given _outPickMask, also
  /// builds the sprite's pick mask from the texture's texels before they are uploaded: only for a sprite a click can pick.
  [[nodiscard]] static bool Load(SpriteRenderer& _renderer, const std::filesystem::path& _sidecarPath, SpriteAsset& _outAsset,
                                 std::string& _outError, SpritePickMask* _outPickMask = nullptr);

  [[nodiscard]] const SpriteSheet& Sheet() const noexcept
  {
    return m_sheet;
  }
  [[nodiscard]] std::uint32_t TextureSlot() const noexcept
  {
    return m_textureSlot;
  }

  /// The instance that draws frame _frameIndex with the sprite's canvas origin at _canvasOriginPixels on screen.
  /// False for an empty frame, which draws nothing.
  [[nodiscard]] bool FrameInstance(std::uint32_t _frameIndex, PixelPoint _canvasOriginPixels, SpriteInstance& _outInstance) const;

private:
  SpriteSheet m_sheet;
  std::uint32_t m_textureSlot = 0;
};

} // namespace Neuron
