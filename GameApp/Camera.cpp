#include "pch.h"

#include "Camera.h"

#include "FlightTuning.h"
#include "ViewZoom.h"

#include <algorithm>
#include <cmath>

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

Neuron::PixelPoint Camera::TopLeftPixels(Neuron::PixelPoint _shipAnchorPixels, Neuron::PixelSize _viewPixels,
                                         float _zoomOutProgress) const noexcept
{
  const Neuron::PixelPoint centerPixels = _shipAnchorPixels + Neuron::RoundToPixel(m_lookaheadPixels);
  const float progress = std::clamp(_zoomOutProgress, 0.0f, 1.0f);

  // The field's corners project to x in [-16 * size, 16 * size] and y in [0, 16 * size]. The centre may go anywhere in
  // that range less a part of the half view, which grows with the zoom-out; where the range closes up, the view centres.
  const auto holdCenter = [progress](int _centerPixels, int _fieldMinPixels, int _fieldMaxPixels, int _viewPixels)
  {
    const auto inset =
      static_cast<int>(std::lround(progress * (static_cast<float>(_viewPixels) / 2.0f - static_cast<float>(FIELD_VIEW_MARGIN_PIXELS))));
    const int lowPixels = _fieldMinPixels + inset;
    const int highPixels = _fieldMaxPixels - inset;
    return lowPixels <= highPixels ? std::clamp(_centerPixels, lowPixels, highPixels) : (_fieldMinPixels + _fieldMaxPixels) / 2;
  };
  const int fieldHalfWidthPixels = FIELD_SIZE_TILES * Neuron::TILE_HALF_WIDTH_PIXELS;
  const int fieldHeightPixels = FIELD_SIZE_TILES * Neuron::TILE_HEIGHT_PIXELS;
  const Neuron::PixelPoint heldPixels{holdCenter(centerPixels.x, -fieldHalfWidthPixels, fieldHalfWidthPixels, _viewPixels.widthPixels),
                                      holdCenter(centerPixels.y, 0, fieldHeightPixels, _viewPixels.heightPixels)};
  return heldPixels - Neuron::PixelPoint{_viewPixels.widthPixels / 2, _viewPixels.heightPixels / 2};
}

} // namespace Game
