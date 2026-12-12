// The isometric draw order from world footprints (Design/MVP-Flight.md §5).
#pragma once

#include "IsoProjection.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Engine
{

/// Something to be ordered: where it stands in the world and what it covers on screen.
struct DrawOrderItem
{
  WorldRect footprintWorld;
  PixelRect boundsPixels;
  std::uint32_t id = 0; // stable across frames, so equal keys never swap
};

struct DrawOrder
{
  std::vector<std::size_t> backToFront; // indices into the items
  std::size_t cyclesBroken = 0;         // should stay 0; counted so a test can prove it
};

/// Orders items so that a nearer one is drawn after a farther one wherever their screen bounds overlap.
///
/// A is drawn before B when A.maxX <= B.minX or A.maxY <= B.minY: A is further from the viewer along an axis. When both
/// orders hold, the two are separated diagonally across the view and cannot hide each other, so they are left free. Free
/// choices go to the lowest minX + minY, then the lowest id, which keeps the result deterministic.
[[nodiscard]] DrawOrder ComputeDrawOrder(std::span<const DrawOrderItem> _items);

} // namespace Engine
