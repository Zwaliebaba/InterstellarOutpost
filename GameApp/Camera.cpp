#include "pch.h"

#include "Camera.h"

#include "FlightTuning.h"

namespace Game
{

namespace
{

/// A critically damped spring toward _target, stable at any step (Game Programming Gems 4, 1.10).
float SmoothToward(float _current, float _target, float& _rate, float _smoothingSeconds, float _deltaSeconds) noexcept
{
  const float omega = 2.0f / _smoothingSeconds;
  const float x = omega * _deltaSeconds;
  const float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
  const float change = _current - _target;
  const float temp = (_rate + omega * change) * _deltaSeconds;
  _rate = (_rate - omega * temp) * decay;
  return _target + (change + temp) * decay;
}

} // namespace

void Camera::Update(Neuron::WorldVector _velocityTilesPerSecond, float _deltaSeconds) noexcept
{
  const Neuron::PixelVector target = Neuron::Project(_velocityTilesPerSecond * LOOKAHEAD_SECONDS);
  m_lookaheadPixels.x =
    SmoothToward(m_lookaheadPixels.x, target.x, m_lookaheadRatePixelsPerSecond.x, LOOKAHEAD_SMOOTHING_SECONDS, _deltaSeconds);
  m_lookaheadPixels.y =
    SmoothToward(m_lookaheadPixels.y, target.y, m_lookaheadRatePixelsPerSecond.y, LOOKAHEAD_SMOOTHING_SECONDS, _deltaSeconds);
}

Neuron::PixelPoint Camera::TopLeftPixels(Neuron::PixelPoint _shipAnchorPixels, Neuron::PixelSize _viewPixels) const noexcept
{
  const Neuron::PixelPoint centerPixels = _shipAnchorPixels + Neuron::RoundToPixel(m_lookaheadPixels);

  // The field's corners project to x in [-16 * size, 16 * size] and y in [0, 16 * size].
  const int fieldHalfWidthPixels = FIELD_SIZE_TILES * Neuron::TILE_HALF_WIDTH_PIXELS;
  const int fieldHeightPixels = FIELD_SIZE_TILES * Neuron::TILE_HEIGHT_PIXELS;
  const Neuron::PixelPoint clampedPixels{std::clamp(centerPixels.x, -fieldHalfWidthPixels, fieldHalfWidthPixels),
                                         std::clamp(centerPixels.y, 0, fieldHeightPixels)};
  return clampedPixels - Neuron::PixelPoint{_viewPixels.widthPixels / 2, _viewPixels.heightPixels / 2};
}

} // namespace Game
