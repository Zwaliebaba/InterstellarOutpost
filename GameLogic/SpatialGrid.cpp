#include "pch.h"

#include "SpatialGrid.h"

#include <numeric>

namespace Game
{

namespace
{

constexpr float MIN_CELL_TILES = 1.0e-3f;

} // namespace

SpatialGrid::SpatialGrid(float _cellTiles, std::span<const Neuron::WorldVector> _positionsWorld)
  : m_inverseCellTiles(1.0f / std::max(_cellTiles, MIN_CELL_TILES))
{
  std::vector<std::uint64_t> cellKeys(_positionsWorld.size());
  for (std::size_t index = 0; index < _positionsWorld.size(); ++index)
  {
    cellKeys[index] = KeyOf(CellOf(_positionsWorld[index].x), CellOf(_positionsWorld[index].y));
  }
  // Sorted by cell, and by index within one, so a query's visits do not depend on how the sort treats equal keys.
  std::vector<std::uint32_t> order(_positionsWorld.size());
  std::iota(order.begin(), order.end(), 0u);
  std::ranges::sort(order, [&cellKeys](std::uint32_t _a, std::uint32_t _b)
                    { return cellKeys[_a] != cellKeys[_b] ? cellKeys[_a] < cellKeys[_b] : _a < _b; });
  m_keys.reserve(order.size());
  m_entries.reserve(order.size());
  for (const std::uint32_t index : order)
  {
    m_keys.push_back(cellKeys[index]);
    m_entries.push_back({index, _positionsWorld[index]});
  }
}

} // namespace Game
