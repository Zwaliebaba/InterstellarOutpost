// The backdrop's stars: single pixels in two parallax layers, tiled on a 640 x 360 period (Design/MVP-Flight.md §6).
#pragma once

#include "IsoProjection.h"

#include <cstdint>
#include <vector>

namespace Game
{

struct Star
{
  Neuron::PixelPoint positionPixels; // within one period
  std::uint32_t colorBgra = 0;
  int layer = 0; // 0: far, moving at 0.25 of the camera; 1: near, at 0.5
};

/// A star where it lands on screen this frame.
struct VisibleStar
{
  Neuron::PixelPoint screenPixels;
  std::uint32_t colorBgra = 0;
};

/// The sky repeats on this period, in screen pixels. It is the minimum view, so a 640 x 360 view shows each star once.
inline constexpr Neuron::PixelSize STAR_PERIOD_PIXELS = Neuron::MIN_VIEW_PIXELS;

class Starfield
{
public:
  /// Scatters the stars from a fixed seed, so every run shows the same sky.
  Starfield();

  /// Every star in a view of _viewPixels for a camera at _cameraPixels, far layer first. The pattern repeats every
  /// period, so a star appears once in each period the view covers, wholly or in part.
  [[nodiscard]] std::vector<VisibleStar> Visible(Neuron::PixelPoint _cameraPixels, Neuron::PixelSize _viewPixels) const;

  [[nodiscard]] const std::vector<Star>& Stars() const noexcept
  {
    return m_stars;
  }

private:
  std::vector<Star> m_stars;
};

} // namespace Game
