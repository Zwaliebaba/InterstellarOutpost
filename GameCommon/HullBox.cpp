#include "pch.h"

#include "HullBox.h"

#include "SegmentSweep.h"

#include <algorithm>
#include <span>

namespace Game
{

namespace
{

[[nodiscard]] float Dot(Neuron::WorldVector _a, Neuron::WorldVector _b) noexcept
{
  return _a.x * _b.x + _a.y * _b.y;
}

/// The facing's axes in the world: along it (a unit vector, as DirectionVector's table is) and across it, to its right as
/// seen facing along it.
struct HullAxes
{
  Neuron::WorldVector along;
  Neuron::WorldVector across;
};

[[nodiscard]] HullAxes AxesOf(Neuron::Direction _facing) noexcept
{
  const Neuron::WorldVector along = Neuron::DirectionVector(_facing);
  return {along, {-along.y, along.x}};
}

} // namespace

std::optional<float> FirstHullEntry(Neuron::WorldVector _fromWorld, Neuron::WorldVector _toWorld, const HullPose& _pose,
                                    const HullBox& _box) noexcept
{
  // The slab test in the box's own frame, where it is an axis-aligned rectangle: the fraction of the way along a segment is
  // the same in both frames, so FirstEntry's answer, and its conventions, carry over as they are.
  const HullAxes axes = AxesOf(_pose.facing);
  const auto local = [&_pose, &axes](Neuron::WorldVector _pointWorld)
  {
    const Neuron::WorldVector offset = _pointWorld - _pose.positionWorld;
    return Neuron::WorldVector{Dot(offset, axes.along), Dot(offset, axes.across)};
  };
  const Neuron::WorldRect boxLocal{-_box.backTiles, -_box.halfWidthTiles, _box.frontTiles, _box.halfWidthTiles};
  return FirstEntry(local(_fromWorld), local(_toWorld), std::span(&boxLocal, 1));
}

std::array<Neuron::WorldVector, 4> HullCornersWorld(const HullPose& _pose, const HullBox& _box) noexcept
{
  const HullAxes axes = AxesOf(_pose.facing);
  const Neuron::WorldVector backWorld = _pose.positionWorld - axes.along * _box.backTiles;
  const Neuron::WorldVector frontWorld = _pose.positionWorld + axes.along * _box.frontTiles;
  const Neuron::WorldVector sideWorld = axes.across * _box.halfWidthTiles;
  return {backWorld - sideWorld, frontWorld - sideWorld, frontWorld + sideWorld, backWorld + sideWorld};
}

Neuron::WorldRect HullBoundsWorld(const HullPose& _pose, const HullBox& _box) noexcept
{
  const std::array<Neuron::WorldVector, 4> cornersWorld = HullCornersWorld(_pose, _box);
  Neuron::WorldRect boundsWorld{cornersWorld[0].x, cornersWorld[0].y, cornersWorld[0].x, cornersWorld[0].y};
  for (const Neuron::WorldVector& cornerWorld : cornersWorld)
  {
    boundsWorld.minX = std::min(boundsWorld.minX, cornerWorld.x);
    boundsWorld.minY = std::min(boundsWorld.minY, cornerWorld.y);
    boundsWorld.maxX = std::max(boundsWorld.maxX, cornerWorld.x);
    boundsWorld.maxY = std::max(boundsWorld.maxY, cornerWorld.y);
  }
  return boundsWorld;
}

} // namespace Game
