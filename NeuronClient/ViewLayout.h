// How the internal image reaches the window at a zoom (Design.md, "View and zoom"; ADR-009).
#pragma once

#include "IsoProjection.h"

namespace Neuron
{

/// The widest or tallest the internal image may be: Direct3D 12's limit on a 2D texture's side. The zoom never goes so far
/// out that the view would need more.
inline constexpr int MAX_VIEW_SIDE_PIXELS = 16384;

/// Where the art pixels of the internal image land in the window. At zoom 1.0 an art pixel is the standard scale's whole
/// number of window pixels, and at least the minimum view fits; zooming out makes an art pixel smaller, a fraction of a
/// window pixel once it is far enough out, and the view covers more art pixels. The view always covers the window: no bars.
struct ViewLayout
{
  PixelSize windowPixels;
  int standardScale = 1;                  // window pixels per art pixel at zoom 1.0
  float zoom = 1.0f;                      // 1.0 is the standard level and the closest; smaller is further out
  float windowPixelsPerArtPixel = 1.0f;   // standardScale * zoom
  PixelSize viewPixels = MIN_VIEW_PIXELS; // the internal image this frame: enough art pixels to cover the window
  int offsetXPixels = 0;                  // where the image's top-left corner lands in the window: zero or negative,
  int offsetYPixels = 0;                  // whole pixels, so that at a whole scale an art pixel lands on whole pixels
};

/// The largest whole number at which the minimum view fits the window, and never below one.
[[nodiscard]] int StandardScale(int _windowWidthPixels, int _windowHeightPixels) noexcept;

/// The layout for a window at a zoom. The zoom is held to at most 1.0, and to no further out than MAX_VIEW_SIDE_PIXELS
/// allows.
[[nodiscard]] ViewLayout ComputeViewLayout(int _windowWidthPixels, int _windowHeightPixels, float _zoom) noexcept;

} // namespace Neuron
