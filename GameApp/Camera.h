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

  /// The camera's top-left corner in projected pixels. Built from the ship's already-rounded anchor plus a separately
  /// rounded lookahead, so the ship moves on screen only when the rounded lookahead does. Held inside the field's
  /// projected bounds plus half a screen.
  [[nodiscard]] Neuron::PixelPoint TopLeftPixels(Neuron::PixelPoint _shipAnchorPixels) const noexcept;

  [[nodiscard]] Neuron::PixelVector LookaheadPixels() const noexcept
  {
    return m_lookaheadPixels;
  }

private:
  Neuron::PixelVector m_lookaheadPixels;
  Neuron::PixelVector m_lookaheadRatePixelsPerSecond;
};

} // namespace Game
