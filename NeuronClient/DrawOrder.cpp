#include "pch.h"

#include "DrawOrder.h"

namespace Neuron
{

namespace
{

/// The tie-break: farther first (lower minX + minY), then the lower id.
bool ComesFirst(const DrawOrderItem& _a, const DrawOrderItem& _b) noexcept
{
  const float depthA = _a.footprintWorld.minX + _a.footprintWorld.minY;
  const float depthB = _b.footprintWorld.minX + _b.footprintWorld.minY;
  if (depthA != depthB)
  {
    return depthA < depthB;
  }
  return _a.id < _b.id;
}

/// True when _a lies wholly behind _b along at least one world axis.
bool BehindOnAnAxis(const WorldRect& _a, const WorldRect& _b) noexcept
{
  return _a.maxX <= _b.minX || _a.maxY <= _b.minY;
}

} // namespace

DrawOrder ComputeDrawOrder(std::span<const DrawOrderItem> _items)
{
  const std::size_t count = _items.size();
  std::vector<std::vector<std::size_t>> drawnAfter(count); // drawnAfter[i]: items that must come after i
  std::vector<std::size_t> waitingOn(count, 0);            // how many items must come before i

  const auto addEdge = [&](std::size_t _before, std::size_t _after)
  {
    drawnAfter[_before].push_back(_after);
    ++waitingOn[_after];
  };

  for (std::size_t i = 0; i < count; ++i)
  {
    for (std::size_t j = i + 1; j < count; ++j)
    {
      const DrawOrderItem& a = _items[i];
      const DrawOrderItem& b = _items[j];
      if (!Overlaps(a.boundsPixels, b.boundsPixels))
      {
        continue;
      }
      const bool aFirst = BehindOnAnAxis(a.footprintWorld, b.footprintWorld);
      const bool bFirst = BehindOnAnAxis(b.footprintWorld, a.footprintWorld);
      if (aFirst && !bFirst)
      {
        addEdge(i, j);
      }
      else if (bFirst && !aFirst)
      {
        addEdge(j, i);
      }
      else if (!aFirst && !bFirst)
      {
        // Footprints that overlap, which blocking prevents. Still give a deterministic answer.
        if (ComesFirst(a, b))
        {
          addEdge(i, j);
        }
        else
        {
          addEdge(j, i);
        }
      }
      // Both: diagonally apart across the view; no constraint.
    }
  }

  DrawOrder order;
  order.backToFront.reserve(count);
  std::vector<bool> placed(count, false);
  for (std::size_t step = 0; step < count; ++step)
  {
    std::size_t best = count;
    bool bestIsReady = false;
    for (std::size_t i = 0; i < count; ++i)
    {
      if (placed[i])
      {
        continue;
      }
      const bool ready = waitingOn[i] == 0;
      if (best == count || (ready && !bestIsReady) || (ready == bestIsReady && ComesFirst(_items[i], _items[best])))
      {
        best = i;
        bestIsReady = ready;
      }
    }
    if (!bestIsReady)
    {
      ++order.cyclesBroken;
    }
    placed[best] = true;
    order.backToFront.push_back(best);
    for (const std::size_t after : drawnAfter[best])
    {
      if (waitingOn[after] > 0)
      {
        --waitingOn[after];
      }
    }
  }
  return order;
}

} // namespace Neuron
