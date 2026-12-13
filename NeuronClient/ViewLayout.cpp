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

PixelVector ViewToWindowPixels(const ViewLayout& _layout, PixelVector _viewPixels) noexcept
{
  return _viewPixels * _layout.windowPixelsPerArtPixel +
         PixelVector{static_cast<float>(_layout.offsetXPixels), static_cast<float>(_layout.offsetYPixels)};
}

PixelVector WindowToViewPixels(const ViewLayout& _layout, PixelVector _windowPixels) noexcept
{
  return (_windowPixels - PixelVector{static_cast<float>(_layout.offsetXPixels), static_cast<float>(_layout.offsetYPixels)}) *
         (1.0f / _layout.windowPixelsPerArtPixel);
}

PixelPoint ViewPixelUnder(const ViewLayout& _layout, PixelPoint _windowPixel) noexcept
{
  const PixelVector centerPixels{static_cast<float>(_windowPixel.x) + 0.5f, static_cast<float>(_windowPixel.y) + 0.5f};
  const PixelVector viewPixels = WindowToViewPixels(_layout, centerPixels);
  return {static_cast<int>(std::floor(viewPixels.x)), static_cast<int>(std::floor(viewPixels.y))};
}

PixelVector WorldToWindowPixels(const ViewLayout& _layout, PixelPoint _cameraTopLeftPixels, WorldVector _world) noexcept
{
  const PixelVector projected = Project(_world);
  return ViewToWindowPixels(_layout, projected -
                                       PixelVector{static_cast<float>(_cameraTopLeftPixels.x), static_cast<float>(_cameraTopLeftPixels.y)});
}

WorldVector WindowToWorld(const ViewLayout& _layout, PixelPoint _cameraTopLeftPixels, PixelVector _windowPixels) noexcept
{
  const PixelVector viewPixels = WindowToViewPixels(_layout, _windowPixels);
  return Unproject(viewPixels + PixelVector{static_cast<float>(_cameraTopLeftPixels.x), static_cast<float>(_cameraTopLeftPixels.y)});
}

} // namespace Neuron
