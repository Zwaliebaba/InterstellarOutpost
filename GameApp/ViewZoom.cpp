#include "pch.h"

#include "ViewZoom.h"

#include "FlightTuning.h"
#include "ViewLayout.h"

#include <algorithm>
#include <cmath>

namespace Game
{

namespace
{

/// Keeps a degenerate window from asking for a zoom of zero, which the easing would divide by.
constexpr float MIN_FURTHEST_ZOOM = 1e-4f;

} // namespace

float FieldZoom(Neuron::PixelSize _windowPixels) noexcept
{
  // The field's corners project to x in [-16 * size, 16 * size] and y in [0, 16 * size].
  const float fieldWidthPixels = static_cast<float>(2 * FIELD_SIZE_TILES * Neuron::TILE_HALF_WIDTH_PIXELS + 2 * FIELD_VIEW_MARGIN_PIXELS);
  const float fieldHeightPixels = static_cast<float>(FIELD_SIZE_TILES * Neuron::TILE_HEIGHT_PIXELS + 2 * FIELD_VIEW_MARGIN_PIXELS);
  const int windowWidthPixels = std::max(1, _windowPixels.widthPixels);
  const int windowHeightPixels = std::max(1, _windowPixels.heightPixels);
  const float fitPixelsPerArtPixel =
    std::min(static_cast<float>(windowWidthPixels) / fieldWidthPixels, static_cast<float>(windowHeightPixels) / fieldHeightPixels);
  const auto standardScale = static_cast<float>(Neuron::StandardScale(windowWidthPixels, windowHeightPixels));
  return std::min(1.0f, fitPixelsPerArtPixel / standardScale);
}

float ZoomOutProgress(float _zoom, float _furthestZoom) noexcept
{
  if (_furthestZoom >= 1.0f)
  {
    return 0.0f;
  }
  return std::clamp((1.0f - _zoom) / (1.0f - _furthestZoom), 0.0f, 1.0f);
}

void ViewZoom::SetFurthest(float _furthestZoom) noexcept
{
  m_furthestZoom = std::clamp(_furthestZoom, MIN_FURTHEST_ZOOM, 1.0f);
  m_zoom = std::clamp(m_zoom, m_furthestZoom, 1.0f);
  m_targetZoom = std::clamp(m_targetZoom, m_furthestZoom, 1.0f);
}

void ViewZoom::Scroll(float _notches) noexcept
{
  m_targetZoom = std::clamp(m_targetZoom * std::pow(ZOOM_STEP_PER_NOTCH, _notches), m_furthestZoom, 1.0f);
}

void ViewZoom::Update(float _deltaSeconds) noexcept
{
  // Exponential approach in log space: the remaining ratio shrinks by the same factor each second, whatever the zoom.
  const float remaining = std::exp(-std::max(0.0f, _deltaSeconds) / ZOOM_SMOOTHING_SECONDS);
  m_zoom = m_targetZoom * std::pow(m_zoom / m_targetZoom, remaining);
  if (std::abs(m_zoom / m_targetZoom - 1.0f) < 0.001f)
  {
    m_zoom = m_targetZoom; // close enough to stop: the last few thousandths are invisible and would never quite end
  }
}

} // namespace Game
