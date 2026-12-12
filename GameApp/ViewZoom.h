// The player's zoom: the mouse wheel sets where it is going, and it eases there (Design.md, "View and zoom"; ADR-009).
#pragma once

#include "IsoProjection.h"

namespace Game
{

/// One wheel notch zooms by this factor: four notches halve or double what the view shows across.
inline constexpr float ZOOM_STEP_PER_NOTCH = 1.18920712f; // the fourth root of 2
/// In each this many seconds the zoom closes about two-thirds of the gap to where the wheel sent it.
inline constexpr float ZOOM_SMOOTHING_SECONDS = 0.08f;
/// Round the field when zoomed all the way out, so its outermost stations and a ship on its wall are not cut by the edge.
inline constexpr int FIELD_VIEW_MARGIN_PIXELS = 32;

/// The zoom at which the whole field, and its margin, fits a window: the furthest the player can zoom out. Never above 1.0,
/// so a window already showing the whole field at the standard level doesn't zoom out at all.
[[nodiscard]] float FieldZoom(Neuron::PixelSize _windowPixels) noexcept;

/// How far out a zoom is between the standard level and the furthest: 0 at 1.0, 1 at _furthestZoom.
[[nodiscard]] float ZoomOutProgress(float _zoom, float _furthestZoom) noexcept;

class ViewZoom
{
public:
  /// The furthest zoom out. The zoom and where it is going are held inside the new range at once.
  void SetFurthest(float _furthestZoom) noexcept;

  /// Wheel notches since the last frame: positive zooms in, toward the standard level, negative zooms out. A fraction of a
  /// notch, from a fine-grained wheel or touchpad, zooms by that fraction of a step.
  void Scroll(float _notches) noexcept;

  /// Eases the zoom toward where the wheel sent it, over _deltaSeconds of render time. It eases in proportion, so zooming
  /// out from 1.0 to 0.5 feels the same as from 0.5 to 0.25.
  void Update(float _deltaSeconds) noexcept;

  [[nodiscard]] float Current() const noexcept
  {
    return m_zoom;
  }

  [[nodiscard]] float Target() const noexcept
  {
    return m_targetZoom;
  }

  [[nodiscard]] float Furthest() const noexcept
  {
    return m_furthestZoom;
  }

private:
  float m_zoom = 1.0f;
  float m_targetZoom = 1.0f;
  float m_furthestZoom = 1.0f;
};

} // namespace Game
