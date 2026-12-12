#include "pch.h"

#include "Starfield.h"

#include <random>

namespace Game
{

namespace
{

constexpr std::uint32_t STAR_SEED = 0x1A57E11Au;
constexpr int FAR_STAR_COUNT = 140;
constexpr int NEAR_STAR_COUNT = 60;

// Apollo greys and blues: dim for the far layer, bright for the near one.
constexpr std::array<std::uint32_t, 3> FAR_COLORS = {0xFF394A50u, 0xFF577277u, 0xFF253A5Eu};
constexpr std::array<std::uint32_t, 5> NEAR_COLORS = {0xFF819796u, 0xFFA8B5B2u, 0xFFC7CFCCu, 0xFF73BED3u, 0xFFEBEDE9u};

// The layers move at a quarter and a half of the camera: divide by 4 and by 2.
constexpr std::array<int, 2> PARALLAX_DIVISORS = {4, 2};

[[nodiscard]] int Wrap(int _value, int _period) noexcept
{
  return ((_value % _period) + _period) % _period;
}

/// Floor division, so the parallax offset steps evenly through zero.
[[nodiscard]] int FloorDivide(int _value, int _divisor) noexcept
{
  return _value >= 0 ? _value / _divisor : -((-_value + _divisor - 1) / _divisor);
}

} // namespace

Starfield::Starfield()
{
  // std::mt19937 is specified to the bit, unlike the standard distributions, so the sky is the same on every compiler.
  std::mt19937 random(STAR_SEED);
  const auto scatter = [this, &random](int _count, int _layer, std::span<const std::uint32_t> _colors)
  {
    for (int index = 0; index < _count; ++index)
    {
      Star star;
      star.positionPixels = {static_cast<int>(random() % static_cast<std::uint32_t>(STAR_PERIOD_PIXELS.widthPixels)),
                             static_cast<int>(random() % static_cast<std::uint32_t>(STAR_PERIOD_PIXELS.heightPixels))};
      star.colorBgra = _colors[random() % _colors.size()];
      star.layer = _layer;
      m_stars.push_back(star);
    }
  };
  scatter(FAR_STAR_COUNT, 0, FAR_COLORS);
  scatter(NEAR_STAR_COUNT, 1, NEAR_COLORS);
}

std::vector<VisibleStar> Starfield::Visible(Neuron::PixelPoint _cameraPixels, Neuron::PixelSize _viewPixels) const
{
  const int periodWidth = STAR_PERIOD_PIXELS.widthPixels;
  const int periodHeight = STAR_PERIOD_PIXELS.heightPixels;
  const auto copies = [](int _viewSize, int _period) { return (_viewSize + _period - 1) / _period; };
  std::vector<VisibleStar> visible;
  visible.reserve(m_stars.size() * static_cast<std::size_t>(copies(_viewPixels.widthPixels, periodWidth) + 1) *
                  static_cast<std::size_t>(copies(_viewPixels.heightPixels, periodHeight) + 1));
  for (const Star& star : m_stars)
  {
    const int divisor = PARALLAX_DIVISORS[static_cast<std::size_t>(star.layer)];
    const Neuron::PixelPoint offsetPixels{FloorDivide(_cameraPixels.x, divisor), FloorDivide(_cameraPixels.y, divisor)};
    const Neuron::PixelPoint firstPixels{Wrap(star.positionPixels.x - offsetPixels.x, periodWidth),
                                         Wrap(star.positionPixels.y - offsetPixels.y, periodHeight)};
    for (int y = firstPixels.y; y < _viewPixels.heightPixels; y += periodHeight)
    {
      for (int x = firstPixels.x; x < _viewPixels.widthPixels; x += periodWidth)
      {
        visible.push_back({{x, y}, star.colorBgra});
      }
    }
  }
  return visible;
}

} // namespace Game
