// A uniform grid over a set of points, so a range query looks only at the cells it overlaps (Design/MVP-Network.md §6; ADR-020).
#pragma once

#include "IsoProjection.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace Game
{

/// The points of one tick, binned into square cells of a fixed size, for the range queries the sensors and the rams make. It is
/// built once from a list of points and never changes; the point at position i of that list is item i. A query asks which
/// points could be within a distance of a place, and the grid answers with every point in a cell the square of that distance
/// touches: a superset, which the caller then tests exactly. Nothing here decides who is in range, so a caller's results are
/// those of testing every point, only found without looking at the far ones.
class SpatialGrid
{
public:
  SpatialGrid() = default;

  /// Bins _positionsWorld into cells _cellTiles on a side. _cellTiles is raised to a small positive minimum if it is smaller.
  SpatialGrid(float _cellTiles, std::span<const Neuron::WorldVector> _positionsWorld);

  [[nodiscard]] std::size_t Size() const noexcept
  {
    return m_entries.size();
  }

  /// Calls _visit(index, positionWorld) for every point in a cell that overlaps the square of half side _radiusTiles round
  /// _centerWorld, which includes every point within _radiusTiles of it. The order is by row, then column, then index. Stops at
  /// the first _visit that returns true, and says whether it stopped. The square is widened by QUERY_SLACK_TILES, so a point
  /// exactly on its edge is not lost to float rounding; coordinates are expected to be within a few thousand tiles of the origin.
  template <typename Visit> bool VisitNear(Neuron::WorldVector _centerWorld, float _radiusTiles, Visit&& _visit) const
  {
    const float reachTiles = _radiusTiles + QUERY_SLACK_TILES;
    const std::int32_t firstColumn = CellOf(_centerWorld.x - reachTiles);
    const std::int32_t lastColumn = CellOf(_centerWorld.x + reachTiles);
    const std::int32_t firstRow = CellOf(_centerWorld.y - reachTiles);
    const std::int32_t lastRow = CellOf(_centerWorld.y + reachTiles);
    for (std::int32_t row = firstRow; row <= lastRow; ++row)
    {
      // The cells of one row, from the first column to the last, are one run of the sorted entries.
      const auto begin = std::ranges::lower_bound(m_keys, KeyOf(firstColumn, row));
      const auto end = std::ranges::upper_bound(begin, m_keys.end(), KeyOf(lastColumn, row));
      for (auto key = begin; key != end; ++key)
      {
        const Entry& entry = m_entries[static_cast<std::size_t>(key - m_keys.begin())];
        if (_visit(entry.index, entry.positionWorld))
        {
          return true;
        }
      }
    }
    return false;
  }

private:
  struct Entry
  {
    std::uint32_t index = 0;
    Neuron::WorldVector positionWorld;
  };

  /// How far a query's square is widened, in tiles, for float rounding.
  static constexpr float QUERY_SLACK_TILES = 0.01f;
  /// Cell coordinates are clamped to this, so an absurd position cannot overflow the conversion.
  static constexpr float MAX_CELL_COORDINATE = 1.0e9f;

  [[nodiscard]] std::int32_t CellOf(float _coordinateTiles) const noexcept
  {
    return static_cast<std::int32_t>(
      std::floor(std::clamp(_coordinateTiles * m_inverseCellTiles, -MAX_CELL_COORDINATE, MAX_CELL_COORDINATE)));
  }

  /// Orders cells by row, then column; the offset makes the signed coordinates sort as unsigned.
  [[nodiscard]] static std::uint64_t KeyOf(std::int32_t _column, std::int32_t _row) noexcept
  {
    const std::uint64_t row = static_cast<std::uint32_t>(_row) + 0x80000000u;
    const std::uint64_t column = static_cast<std::uint32_t>(_column) + 0x80000000u;
    return (row << 32) | column;
  }

  float m_inverseCellTiles = 1.0f;
  std::vector<std::uint64_t> m_keys; // the cell of each entry, ascending
  std::vector<Entry> m_entries;      // parallel to m_keys; within a cell, by index
};

} // namespace Game
