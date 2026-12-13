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

// Between the window and the world (R6): the view's art pixels reach the window at the layout's scale and offset, as the upscale
// pass draws them (UpscalePS.hlsl), and the view is the projected world less the camera's top-left corner. These are the one
// place a cursor becomes a point in the world, and each pair is the other's inverse.

/// Where _viewPixels, measured from the view's top-left corner in art pixels, lands in the window.
[[nodiscard]] PixelVector ViewToWindowPixels(const ViewLayout& _layout, PixelVector _viewPixels) noexcept;

/// The point of the view under _windowPixels, measured from the window's top-left corner.
[[nodiscard]] PixelVector WindowToViewPixels(const ViewLayout& _layout, PixelVector _windowPixels) noexcept;

/// The art pixel of the view that the window pixel _windowPixel shows: the one its centre falls in. What a click is tested
/// against.
[[nodiscard]] PixelPoint ViewPixelUnder(const ViewLayout& _layout, PixelPoint _windowPixel) noexcept;

/// Where _world lands in the window with the camera's top-left corner at _cameraTopLeftPixels, in projected pixels: the path a
/// sprite's anchor takes, before its one rounding.
[[nodiscard]] PixelVector WorldToWindowPixels(const ViewLayout& _layout, PixelPoint _cameraTopLeftPixels, WorldVector _world) noexcept;

/// The point of the world under _windowPixels, with the camera's top-left corner at _cameraTopLeftPixels: screen to world, the
/// inverse of WorldToWindowPixels.
[[nodiscard]] WorldVector WindowToWorld(const ViewLayout& _layout, PixelPoint _cameraTopLeftPixels, PixelVector _windowPixels) noexcept;

} // namespace Neuron
