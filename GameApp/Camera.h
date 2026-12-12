// The camera: it leads the ship along its velocity and never makes the ship shimmer (Design/MVP-Flight.md §6).
#pragma once

#include "IsoProjection.h"

namespace Game
{

class Camera
{
public:
  /// Moves the lookahead toward where the velocity points, critically damped, over _deltaSeconds of render time.
  void Update(Neuron::WorldVector _velocityTilesPerSecond, float _deltaSeconds) noexcept;

  /// The top-left corner, in projected pixels, of a view of _viewPixels centred on the ship plus the lookahead. Built from
  /// the ship's already-rounded anchor plus a separately rounded lookahead, so the ship moves on screen only when the
  /// rounded lookahead does. At the standard zoom the centre is held inside the field's projected bounds, so at most half
  /// a view shows past the edge. Zooming out (_zoomOutProgress from 0 to 1, ViewZoom.h) draws those bounds in by a growing
  /// part of the half view, so that all the way out the view is centred on the field and shows all of it.
  [[nodiscard]] Neuron::PixelPoint TopLeftPixels(Neuron::PixelPoint _shipAnchorPixels, Neuron::PixelSize _viewPixels,
                                                 float _zoomOutProgress) const noexcept;

  [[nodiscard]] Neuron::PixelVector LookaheadPixels() const noexcept
  {
    return m_lookaheadPixels;
  }

private:
  Neuron::PixelVector m_lookaheadPixels;
  Neuron::PixelVector m_lookaheadRatePixelsPerSecond;
};

} // namespace Game
