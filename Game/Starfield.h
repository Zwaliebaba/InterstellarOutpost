// The backdrop's stars: single pixels in two parallax layers, tiled on the screen's own period (Design/MVP-Flight.md §6).
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <vector>

namespace Game
{

struct Star
{
  Engine::PixelPoint positionPixels; // within one 640 x 360 period
  std::uint32_t colorBgra = 0;
  int layer = 0; // 0: far, moving at 0.25 of the camera; 1: near, at 0.5
};

/// A star where it lands on screen this frame.
struct VisibleStar
{
  Engine::PixelPoint screenPixels;
  std::uint32_t colorBgra = 0;
};

class Starfield
{
public:
  /// Scatters the stars from a fixed seed, so every run shows the same sky.
  Starfield();

  /// Every star on screen for a camera at _cameraPixels, far layer first. Each appears exactly once.
  [[nodiscard]] std::vector<VisibleStar> Visible(Engine::PixelPoint _cameraPixels) const;

  [[nodiscard]] const std::vector<Star>& Stars() const noexcept
  {
    return m_stars;
  }

private:
  std::vector<Star> m_stars;
};

} // namespace Game
