#include "pch.h"

#include "Minimap.h"

#include <algorithm>
#include <cmath>

namespace Game
{

namespace
{

int FloorDivide(float _value, int _divisor) noexcept
{
  return static_cast<int>(std::floor(_value / static_cast<float>(_divisor)));
}

} // namespace

bool IsInside(const ZoneOutline& _zone, Neuron::WorldVector _pointWorld) noexcept
{
  const Neuron::WorldRect& rect = _zone.footprintWorld;
  const float outsideX = std::max({rect.minX - _pointWorld.x, 0.0f, _pointWorld.x - rect.maxX});
  const float outsideY = std::max({rect.minY - _pointWorld.y, 0.0f, _pointWorld.y - rect.maxY});
  return outsideX * outsideX + outsideY * outsideY <= _zone.growTiles * _zone.growTiles;
}

Neuron::PixelPoint MinimapOriginPixels(Neuron::WorldVector _centerWorld) noexcept
{
  const Neuron::PixelVector center = Neuron::Project(_centerWorld);
  return {(FloorDivide(center.x, MINIMAP_PIXELS_PER_CELL) - MINIMAP_WIDTH_CELLS / 2) * MINIMAP_PIXELS_PER_CELL,
          (FloorDivide(center.y, MINIMAP_PIXELS_PER_CELL) - MINIMAP_HEIGHT_CELLS / 2) * MINIMAP_PIXELS_PER_CELL};
}

Neuron::PixelPoint MinimapCell(Neuron::PixelVector _projected, Neuron::PixelPoint _originPixels) noexcept
{
  return {FloorDivide(_projected.x - static_cast<float>(_originPixels.x), MINIMAP_PIXELS_PER_CELL),
          FloorDivide(_projected.y - static_cast<float>(_originPixels.y), MINIMAP_PIXELS_PER_CELL)};
}

Neuron::PixelRect MinimapRect(const Neuron::PixelRect& _projectedRect, Neuron::PixelPoint _originPixels) noexcept
{
  const Neuron::PixelPoint first = MinimapCell({static_cast<float>(_projectedRect.x), static_cast<float>(_projectedRect.y)}, _originPixels);
  const Neuron::PixelPoint last = MinimapCell(
    {static_cast<float>(_projectedRect.x + _projectedRect.width - 1), static_cast<float>(_projectedRect.y + _projectedRect.height - 1)},
    _originPixels);
  return {first.x, first.y, last.x - first.x + 1, last.y - first.y + 1};
}

std::vector<MinimapGround> ComputeMinimapGround(Neuron::PixelPoint _originPixels, std::span<const Neuron::WorldRect> _stationsWorld,
                                                std::span<const ZoneOutline> _zones)
{
  constexpr std::size_t CELL_COUNT = static_cast<std::size_t>(MINIMAP_WIDTH_CELLS) * MINIMAP_HEIGHT_CELLS;
  std::vector<MinimapGround> ground(CELL_COUNT, MinimapGround::Space);
  std::vector<bool> inZone(CELL_COUNT, false);
  for (int row = 0; row < MINIMAP_HEIGHT_CELLS; ++row)
  {
    for (int column = 0; column < MINIMAP_WIDTH_CELLS; ++column)
    {
      const Neuron::PixelVector centerPixels{
        static_cast<float>(_originPixels.x) + (static_cast<float>(column) + 0.5f) * MINIMAP_PIXELS_PER_CELL,
        static_cast<float>(_originPixels.y) + (static_cast<float>(row) + 0.5f) * MINIMAP_PIXELS_PER_CELL};
      const Neuron::WorldVector centerWorld = Neuron::Unproject(centerPixels);
      const std::size_t index = static_cast<std::size_t>(row) * MINIMAP_WIDTH_CELLS + static_cast<std::size_t>(column);
      inZone[index] = std::ranges::any_of(_zones, [centerWorld](const ZoneOutline& _zone) { return IsInside(_zone, centerWorld); });
      const bool onStation = std::ranges::any_of(
        _stationsWorld, [centerWorld](const Neuron::WorldRect& _rect)
        { return centerWorld.x >= _rect.minX && centerWorld.x < _rect.maxX && centerWorld.y >= _rect.minY && centerWorld.y < _rect.maxY; });
      ground[index] = onStation ? MinimapGround::Station : (inZone[index] ? MinimapGround::SafeZone : MinimapGround::Space);
    }
  }

  // The edge: a zone cell with a neighbour outside the zone. Past the map's border counts as inside, so the map's own
  // edge draws no outline.
  const auto outside = [&inZone](int _column, int _row)
  {
    return _column >= 0 && _column < MINIMAP_WIDTH_CELLS && _row >= 0 && _row < MINIMAP_HEIGHT_CELLS &&
           !inZone[static_cast<std::size_t>(_row) * MINIMAP_WIDTH_CELLS + static_cast<std::size_t>(_column)];
  };
  for (int row = 0; row < MINIMAP_HEIGHT_CELLS; ++row)
  {
    for (int column = 0; column < MINIMAP_WIDTH_CELLS; ++column)
    {
      MinimapGround& cell = ground[static_cast<std::size_t>(row) * MINIMAP_WIDTH_CELLS + static_cast<std::size_t>(column)];
      if (cell == MinimapGround::SafeZone &&
          (outside(column - 1, row) || outside(column + 1, row) || outside(column, row - 1) || outside(column, row + 1)))
      {
        cell = MinimapGround::SafeZoneEdge;
      }
    }
  }
  return ground;
}

int RockDotCells(RockSize _size) noexcept
{
  switch (_size)
  {
  case RockSize::Medium:
    return 2;
  case RockSize::Small:
    return 1;
  case RockSize::Large:
    break;
  }
  return 3;
}

Neuron::PixelRect ClipToMinimap(const Neuron::PixelRect& _cells) noexcept
{
  const int left = std::max(_cells.x, 0);
  const int top = std::max(_cells.y, 0);
  const int right = std::min(_cells.x + _cells.width, MINIMAP_WIDTH_CELLS);
  const int bottom = std::min(_cells.y + _cells.height, MINIMAP_HEIGHT_CELLS);
  if (left >= right || top >= bottom)
  {
    return {};
  }
  return {left, top, right - left, bottom - top};
}

std::vector<MinimapRun> MinimapRuns(std::span<const MinimapGround> _ground)
{
  std::vector<MinimapRun> runs;
  for (int row = 0; row < MINIMAP_HEIGHT_CELLS; ++row)
  {
    for (int column = 0; column < MINIMAP_WIDTH_CELLS; ++column)
    {
      const std::size_t index = static_cast<std::size_t>(row) * MINIMAP_WIDTH_CELLS + static_cast<std::size_t>(column);
      if (index >= _ground.size())
      {
        return runs;
      }
      if (!runs.empty() && runs.back().rowCells == row && runs.back().ground == _ground[index])
      {
        ++runs.back().lengthCells;
      }
      else
      {
        runs.push_back({row, column, 1, _ground[index]});
      }
    }
  }
  return runs;
}

} // namespace Game
