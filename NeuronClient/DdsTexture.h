// Reads the textures Tools/BakeSprites.py writes (ADR-001): the legacy 128-byte DDS header, B8G8R8A8_UNORM, one mip.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Neuron
{

/// A decoded sprite sheet texture: B8G8R8A8_UNORM pixels, rows packed with no padding.
class DdsTexture
{
public:
  /// Accepts exactly what the bake writes and rejects anything else with a reason, rather than guessing at a format.
  [[nodiscard]] static bool Parse(std::span<const std::byte> _file, DdsTexture& _outTexture, std::string& _outError);

  [[nodiscard]] std::uint32_t WidthPixels() const noexcept
  {
    return m_widthPixels;
  }
  [[nodiscard]] std::uint32_t HeightPixels() const noexcept
  {
    return m_heightPixels;
  }
  [[nodiscard]] std::uint32_t RowPitchBytes() const noexcept
  {
    return m_widthPixels * 4;
  }
  [[nodiscard]] std::span<const std::byte> Pixels() const noexcept
  {
    return m_pixels;
  }

private:
  std::uint32_t m_widthPixels = 0;
  std::uint32_t m_heightPixels = 0;
  std::vector<std::byte> m_pixels;
};

} // namespace Neuron
