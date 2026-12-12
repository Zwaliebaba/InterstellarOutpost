#include "pch.h"

#include "ViewLayout.h"

#include <algorithm>
#include <cmath>

namespace Neuron
{

int StandardScale(int _windowWidthPixels, int _windowHeightPixels) noexcept
{
  return std::max(1, std::min(_windowWidthPixels / MIN_VIEW_WIDTH_PIXELS, _windowHeightPixels / MIN_VIEW_HEIGHT_PIXELS));
}

ViewLayout ComputeViewLayout(int _windowWidthPixels, int _windowHeightPixels, float _zoom) noexcept
{
  ViewLayout layout;
  layout.windowPixels = {std::max(1, _windowWidthPixels), std::max(1, _windowHeightPixels)};
  layout.standardScale = StandardScale(layout.windowPixels.widthPixels, layout.windowPixels.heightPixels);

  // As far out as the largest texture allows, and no closer in than the standard level.
  const double windowWidth = layout.windowPixels.widthPixels;
  const double windowHeight = layout.windowPixels.heightPixels;
  const double furthestPixelsPerArtPixel = std::max(windowWidth, windowHeight) / (MAX_VIEW_SIDE_PIXELS - 1);
  const double pixelsPerArtPixel = std::max(furthestPixelsPerArtPixel, layout.standardScale * std::min(1.0, static_cast<double>(_zoom)));
  layout.windowPixelsPerArtPixel = static_cast<float>(pixelsPerArtPixel);
  layout.zoom = static_cast<float>(pixelsPerArtPixel / layout.standardScale);

  // Rounded up, so the view covers the window; what overhangs is less than one art pixel, split evenly to a whole pixel.
  layout.viewPixels = {static_cast<int>(std::ceil(windowWidth / pixelsPerArtPixel - 1e-6)),
                       static_cast<int>(std::ceil(windowHeight / pixelsPerArtPixel - 1e-6))};
  layout.offsetXPixels = -static_cast<int>(std::floor((layout.viewPixels.widthPixels * pixelsPerArtPixel - windowWidth) / 2.0));
  layout.offsetYPixels = -static_cast<int>(std::floor((layout.viewPixels.heightPixels * pixelsPerArtPixel - windowHeight) / 2.0));
  return layout;
}

} // namespace Neuron
