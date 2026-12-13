#include "pch.h"

#include "RockBlocking.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Game
{

namespace
{

// The tolerance ShipFlight gives a station's face: a ship stopped against a rock sits within float rounding of its circle
// and must not count as inside it, or it would be pushed, or stick, instead of resting there.
constexpr float CONTACT_EPSILON_TILES = 1.0e-4f;

// Before the first moment and after the last, for a path that is inside a box along one axis all the time.
constexpr float NEVER = std::numeric_limits<float>::infinity();

[[nodiscard]] float Dot(Neuron::WorldVector _a, Neuron::WorldVector _b) noexcept
{
  return _a.x * _b.x + _a.y * _b.y;
}

/// The last t at which _pointWorld - t * _directionWorld is inside the box of _halfXTiles by _halfYTiles round the origin;
/// nothing if it never is.
[[nodiscard]] std::optional<float> LastInBox(Neuron::WorldVector _pointWorld, Neuron::WorldVector _directionWorld, float _halfXTiles,
                                             float _halfYTiles) noexcept
{
  float enter = -NEVER;
  float exit = NEVER;
  const auto clip = [&enter, &exit](float _point, float _direction, float _half)
  {
    if (_direction == 0.0f)
    {
      if (std::abs(_point) > _half)
      {
        exit = -NEVER;
      }
      return;
    }
    float first = (_point - _half) / _direction;
    float last = (_point + _half) / _direction;
    if (first > last)
    {
      std::swap(first, last);
    }
    enter = std::max(enter, first);
    exit = std::min(exit, last);
  };
  clip(_pointWorld.x, _directionWorld.x, _halfXTiles);
  clip(_pointWorld.y, _directionWorld.y, _halfYTiles);
  return enter <= exit ? std::optional(exit) : std::nullopt;
}

/// The last t at which _pointWorld - t * _directionWorld, _directionWorld a unit vector, is inside the circle of
/// _radiusTiles round _centerWorld; nothing if it never is.
[[nodiscard]] std::optional<float> LastInCircle(Neuron::WorldVector _pointWorld, Neuron::WorldVector _directionWorld,
                                                Neuron::WorldVector _centerWorld, float _radiusTiles) noexcept
{
  const Neuron::WorldVector offsetWorld = _pointWorld - _centerWorld;
  const float along = Dot(offsetWorld, _directionWorld);
  const float discriminant = along * along - Dot(offsetWorld, offsetWorld) + _radiusTiles * _radiusTiles;
  if (discriminant < 0.0f)
  {
    return std::nullopt;
  }
  return along + std::sqrt(discriminant);
}

} // namespace

bool SquareOverlapsCircle(const Neuron::WorldRect& _squareWorld, Neuron::WorldVector _centerWorld, float _radiusTiles) noexcept
{
  const float nearestX = std::clamp(_centerWorld.x, _squareWorld.minX, _squareWorld.maxX);
  const float nearestY = std::clamp(_centerWorld.y, _squareWorld.minY, _squareWorld.maxY);
  const Neuron::WorldVector offsetWorld{nearestX - _centerWorld.x, nearestY - _centerWorld.y};
  const float insideTiles = _radiusTiles - CONTACT_EPSILON_TILES;
  return insideTiles > 0.0f && Dot(offsetWorld, offsetWorld) < insideTiles * insideTiles;
}

Neuron::WorldRect CircleAsRectAlongAxis(const Neuron::WorldRect& _shipWorld, Neuron::WorldVector _centerWorld, float _radiusTiles,
                                        bool _alongX) noexcept
{
  // The line of the ship's square nearest the center, across the move, and the circle's half chord along it.
  const float acrossCenter = _alongX ? _centerWorld.y : _centerWorld.x;
  const float nearestAcross =
    _alongX ? std::clamp(acrossCenter, _shipWorld.minY, _shipWorld.maxY) : std::clamp(acrossCenter, _shipWorld.minX, _shipWorld.maxX);
  const float offsetTiles = nearestAcross - acrossCenter;
  const float halfChordTiles = std::sqrt(std::max(_radiusTiles * _radiusTiles - offsetTiles * offsetTiles, 0.0f));
  if (_alongX)
  {
    return {_centerWorld.x - halfChordTiles, _centerWorld.y - _radiusTiles, _centerWorld.x + halfChordTiles, _centerWorld.y + _radiusTiles};
  }
  return {_centerWorld.x - _radiusTiles, _centerWorld.y - halfChordTiles, _centerWorld.x + _radiusTiles, _centerWorld.y + halfChordTiles};
}

float PushOutTiles(const Neuron::WorldRect& _shipWorld, Neuron::WorldVector _centerWorld, float _radiusTiles,
                   Neuron::WorldVector _directionWorld) noexcept
{
  if (!SquareOverlapsCircle(_shipWorld, _centerWorld, _radiusTiles))
  {
    return 0.0f;
  }
  // Seen from the square, the circle's center backs away along the direction. The square overlaps the circle while that
  // center is inside the square grown by the radius with rounded corners: two boxes and a circle at each corner, a convex
  // shape, so the center leaves it at the last moment it is inside any of the six.
  const float halfXTiles = (_shipWorld.maxX - _shipWorld.minX) * 0.5f;
  const float halfYTiles = (_shipWorld.maxY - _shipWorld.minY) * 0.5f;
  const Neuron::WorldVector shipCenterWorld{(_shipWorld.minX + _shipWorld.maxX) * 0.5f, (_shipWorld.minY + _shipWorld.maxY) * 0.5f};
  const Neuron::WorldVector pointWorld = _centerWorld - shipCenterWorld;
  float lastTiles = 0.0f;
  const auto consider = [&lastTiles](std::optional<float> _last)
  {
    if (_last.has_value())
    {
      lastTiles = std::max(lastTiles, *_last);
    }
  };
  consider(LastInBox(pointWorld, _directionWorld, halfXTiles + _radiusTiles, halfYTiles));
  consider(LastInBox(pointWorld, _directionWorld, halfXTiles, halfYTiles + _radiusTiles));
  for (const float cornerX : {-halfXTiles, halfXTiles})
  {
    for (const float cornerY : {-halfYTiles, halfYTiles})
    {
      consider(LastInCircle(pointWorld, _directionWorld, {cornerX, cornerY}, _radiusTiles));
    }
  }
  return lastTiles;
}

std::optional<float> FirstRockEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld, const RockScene& _rocks) noexcept
{
  const Neuron::WorldVector deltaWorld = _toWorld - _fromWorld;
  const float lengthSquared = Dot(deltaWorld, deltaWorld);
  std::optional<float> first;
  for (const Rock& rock : _rocks.rocks)
  {
    // Where |from + s * delta - center| is the radius: a quadratic in s, the fraction of the way along.
    const Neuron::WorldVector offsetWorld = _fromWorld - RockPositionWorld(rock, static_cast<double>(_rocks.tick));
    const float radiusTiles = RockRadiusTiles(rock.size);
    const float outsideSquared = Dot(offsetWorld, offsetWorld) - radiusTiles * radiusTiles;
    float entry = 0.0f;
    if (outsideSquared >= 0.0f)
    {
      const float along = Dot(offsetWorld, deltaWorld);
      const float discriminant = along * along - lengthSquared * outsideSquared;
      // Strictly: a segment that only touches the circle has not entered it. Nor has one that heads away from it.
      if (lengthSquared == 0.0f || discriminant <= 0.0f || along >= 0.0f)
      {
        continue;
      }
      entry = (-along - std::sqrt(discriminant)) / lengthSquared;
      if (entry >= 1.0f)
      {
        continue;
      }
    }
    if (!first.has_value() || entry < *first)
    {
      first = entry;
    }
  }
  return first;
}

} // namespace Game
