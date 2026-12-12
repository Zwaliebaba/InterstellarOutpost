// The isometric projection: the one place where world space becomes pixels (Design/MVP-Flight.md §2, R6).
#pragma once

#include <cmath>

namespace Neuron
{

// A tile is a 2:1 diamond, 32 x 16 pixels (Design.md).
inline constexpr int TILE_WIDTH_PIXELS = 32;
inline constexpr int TILE_HEIGHT_PIXELS = 16;
inline constexpr int TILE_HALF_WIDTH_PIXELS = TILE_WIDTH_PIXELS / 2;
inline constexpr int TILE_HALF_HEIGHT_PIXELS = TILE_HEIGHT_PIXELS / 2;

// The least of the world a player sees, in internal pixels (Design.md). The whole-number scale is the largest at which
// this much fits the window; the view then grows past it to fill the window at that scale (ADR-008).
inline constexpr int MIN_VIEW_WIDTH_PIXELS = 640;
inline constexpr int MIN_VIEW_HEIGHT_PIXELS = 360;

/// A point or a vector in world space, measured in tile edges. +X runs screen down-right (D13), +Y screen down-left (D1).
struct WorldVector
{
  float x = 0.0f;
  float y = 0.0f;
};

[[nodiscard]] constexpr WorldVector operator+(WorldVector _a, WorldVector _b) noexcept
{
  return {_a.x + _b.x, _a.y + _b.y};
}

[[nodiscard]] constexpr WorldVector operator-(WorldVector _a, WorldVector _b) noexcept
{
  return {_a.x - _b.x, _a.y - _b.y};
}

[[nodiscard]] constexpr WorldVector operator*(WorldVector _v, float _scale) noexcept
{
  return {_v.x * _scale, _v.y * _scale};
}

[[nodiscard]] inline float Length(WorldVector _v) noexcept
{
  return std::sqrt(_v.x * _v.x + _v.y * _v.y);
}

/// An axis-aligned rectangle in world space, covering [minX, maxX) x [minY, maxY).
struct WorldRect
{
  float minX = 0.0f;
  float minY = 0.0f;
  float maxX = 0.0f;
  float maxY = 0.0f;
};

/// True when the two rectangles share area. Rectangles that only touch along an edge do not overlap.
[[nodiscard]] constexpr bool Overlaps(const WorldRect& _a, const WorldRect& _b) noexcept
{
  return _a.minX < _b.maxX && _b.minX < _a.maxX && _a.minY < _b.maxY && _b.minY < _a.maxY;
}

/// Projected pixels: the world laid onto the plane of the internal image, before the camera. Continuous until it is rounded.
struct PixelVector
{
  float x = 0.0f;
  float y = 0.0f;
};

[[nodiscard]] constexpr PixelVector operator+(PixelVector _a, PixelVector _b) noexcept
{
  return {_a.x + _b.x, _a.y + _b.y};
}

[[nodiscard]] constexpr PixelVector operator-(PixelVector _a, PixelVector _b) noexcept
{
  return {_a.x - _b.x, _a.y - _b.y};
}

[[nodiscard]] constexpr PixelVector operator*(PixelVector _v, float _scale) noexcept
{
  return {_v.x * _scale, _v.y * _scale};
}

/// A whole-pixel position.
struct PixelPoint
{
  int x = 0;
  int y = 0;
};

[[nodiscard]] constexpr PixelPoint operator+(PixelPoint _a, PixelPoint _b) noexcept
{
  return {_a.x + _b.x, _a.y + _b.y};
}

[[nodiscard]] constexpr PixelPoint operator-(PixelPoint _a, PixelPoint _b) noexcept
{
  return {_a.x - _b.x, _a.y - _b.y};
}

[[nodiscard]] constexpr bool operator==(PixelPoint _a, PixelPoint _b) noexcept
{
  return _a.x == _b.x && _a.y == _b.y;
}

/// A size in whole pixels, such as the view's.
struct PixelSize
{
  int widthPixels = 0;
  int heightPixels = 0;
};

[[nodiscard]] constexpr bool operator==(PixelSize _a, PixelSize _b) noexcept
{
  return _a.widthPixels == _b.widthPixels && _a.heightPixels == _b.heightPixels;
}

inline constexpr PixelSize MIN_VIEW_PIXELS{MIN_VIEW_WIDTH_PIXELS, MIN_VIEW_HEIGHT_PIXELS};

/// A whole-pixel rectangle: its top-left corner and its size.
struct PixelRect
{
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

[[nodiscard]] constexpr bool Overlaps(const PixelRect& _a, const PixelRect& _b) noexcept
{
  return _a.x < _b.x + _b.width && _b.x < _a.x + _a.width && _a.y < _b.y + _b.height && _b.y < _a.y + _a.height;
}

/// World to projected pixels: tile (x, y) lands 16 * (x - y) px right of and 8 * (x + y) px below tile (0, 0).
[[nodiscard]] constexpr PixelVector Project(WorldVector _world) noexcept
{
  return {(_world.x - _world.y) * static_cast<float>(TILE_HALF_WIDTH_PIXELS),
          (_world.x + _world.y) * static_cast<float>(TILE_HALF_HEIGHT_PIXELS)};
}

/// The exact projection of a whole tile corner, with no rounding.
[[nodiscard]] constexpr PixelPoint ProjectTile(int _columnTiles, int _rowTiles) noexcept
{
  return {(_columnTiles - _rowTiles) * TILE_HALF_WIDTH_PIXELS, (_columnTiles + _rowTiles) * TILE_HALF_HEIGHT_PIXELS};
}

/// Projected pixels back to world space; the inverse of Project.
[[nodiscard]] constexpr WorldVector Unproject(PixelVector _projected) noexcept
{
  const float alongX = _projected.x / static_cast<float>(TILE_WIDTH_PIXELS);
  const float alongY = _projected.y / static_cast<float>(TILE_HEIGHT_PIXELS);
  return {alongY + alongX, alongY - alongX};
}

/// The one rounding in the draw path (Design/MVP-Flight.md §3): to the nearest pixel, halves rounding up.
[[nodiscard]] inline PixelPoint RoundToPixel(PixelVector _projected) noexcept
{
  return {static_cast<int>(std::floor(_projected.x + 0.5f)), static_cast<int>(std::floor(_projected.y + 0.5f))};
}

} // namespace Neuron
