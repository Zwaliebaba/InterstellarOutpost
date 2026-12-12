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
      star.positionPixels = {static_cast<int>(random() % static_cast<std::uint32_t>(Engine::INTERNAL_WIDTH_PIXELS)),
                             static_cast<int>(random() % static_cast<std::uint32_t>(Engine::INTERNAL_HEIGHT_PIXELS))};
      star.colorBgra = _colors[random() % _colors.size()];
      star.layer = _layer;
      m_stars.push_back(star);
    }
  };
  scatter(FAR_STAR_COUNT, 0, FAR_COLORS);
  scatter(NEAR_STAR_COUNT, 1, NEAR_COLORS);
}

std::vector<VisibleStar> Starfield::Visible(Engine::PixelPoint _cameraPixels) const
{
  std::vector<VisibleStar> visible;
  visible.reserve(m_stars.size());
  for (const Star& star : m_stars)
  {
    const int divisor = PARALLAX_DIVISORS[static_cast<std::size_t>(star.layer)];
    const Engine::PixelPoint offsetPixels{FloorDivide(_cameraPixels.x, divisor), FloorDivide(_cameraPixels.y, divisor)};
    visible.push_back({{Wrap(star.positionPixels.x - offsetPixels.x, Engine::INTERNAL_WIDTH_PIXELS),
                        Wrap(star.positionPixels.y - offsetPixels.y, Engine::INTERNAL_HEIGHT_PIXELS)},
                       star.colorBgra});
  }
  return visible;
}

} // namespace Game
