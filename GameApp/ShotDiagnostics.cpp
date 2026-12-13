#include "pch.h"

#include "ShotDiagnostics.h"

#include "FlightTuning.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

namespace Game
{

namespace
{

/// The cells of one row of the grid that a shape covers, from left to right inclusive.
struct CellSpan
{
  int left = 0;
  int right = 0;
};

/// A rectangle in the grid's units, cells from its origin.
struct GridBounds
{
  float minX = 0.0f;
  float minY = 0.0f;
  float maxX = 0.0f;
  float maxY = 0.0f;
};

/// A point of the window in the grid's units: cells from its origin.
Neuron::PixelVector ToGrid(const OutlineGrid& _grid, Neuron::PixelVector _windowPixels) noexcept
{
  const float cell = static_cast<float>(_grid.cellPixels);
  return {(_windowPixels.x - static_cast<float>(_grid.originPixels.x)) / cell,
          (_windowPixels.y - static_cast<float>(_grid.originPixels.y)) / cell};
}

/// Appends the outline of a convex shape: the cells whose centres are inside it and next to, above or below one that is not.
/// _spanAt(y) is how far across the shape reaches on the line y cells down, as (left, right) in cells, or nothing where the line
/// misses it; _boundsGrid holds the whole shape. Each row of the outline is at most two runs, one each side.
template <typename SpanAt>
void AppendOutline(const OutlineGrid& _grid, const GridBounds& _boundsGrid, const SpanAt& _spanAt,
                   std::vector<Neuron::PixelRect>& _outRunsPixels)
{
  if (_boundsGrid.maxX < 0.0f || _boundsGrid.minX > static_cast<float>(_grid.columns) || _boundsGrid.maxY < 0.0f ||
      _boundsGrid.minY > static_cast<float>(_grid.rows))
  {
    return; // nowhere in the window
  }
  const auto cellsAt = [&_spanAt](int _row) -> std::optional<CellSpan>
  {
    const std::optional<std::pair<float, float>> span = _spanAt(static_cast<float>(_row) + 0.5f);
    if (!span.has_value())
    {
      return std::nullopt;
    }
    // A cell is inside when its centre is.
    const auto left = static_cast<int>(std::ceil(span->first - 0.5f));
    const auto right = static_cast<int>(std::floor(span->second - 0.5f));
    return left <= right ? std::optional(CellSpan{left, right}) : std::nullopt;
  };
  const auto addRun = [&_grid, &_outRunsPixels](int _row, int _left, int _right)
  {
    const int left = std::max(_left, 0);
    const int right = std::min(_right, _grid.columns - 1);
    if (left <= right)
    {
      _outRunsPixels.push_back({_grid.originPixels.x + left * _grid.cellPixels, _grid.originPixels.y + _row * _grid.cellPixels,
                                (right - left + 1) * _grid.cellPixels, _grid.cellPixels});
    }
  };

  const int firstRow = std::max(0, static_cast<int>(std::floor(_boundsGrid.minY)));
  const int lastRow = std::min(_grid.rows - 1, static_cast<int>(std::ceil(_boundsGrid.maxY)));
  if (firstRow > lastRow)
  {
    return;
  }
  std::optional<CellSpan> above = cellsAt(firstRow - 1);
  std::optional<CellSpan> current = cellsAt(firstRow);
  for (int row = firstRow; row <= lastRow; ++row)
  {
    const std::optional<CellSpan> below = cellsAt(row + 1);
    if (current.has_value())
    {
      // The inside of the row: cells with a covered cell left, right, above and below. Only the rest is outline.
      int innerLeft = current->right + 1;
      int innerRight = current->left - 1;
      if (above.has_value() && below.has_value())
      {
        innerLeft = std::max({current->left + 1, above->left, below->left});
        innerRight = std::min({current->right - 1, above->right, below->right});
      }
      if (innerLeft > innerRight)
      {
        addRun(row, current->left, current->right);
      }
      else
      {
        addRun(row, current->left, innerLeft - 1);
        addRun(row, innerRight + 1, current->right);
      }
    }
    above = current;
    current = below;
  }
}

} // namespace

std::uint32_t ShotEndColorBgra(ShotEndReason _reason) noexcept
{
  switch (_reason)
  {
  case ShotEndReason::Hull:
  case ShotEndReason::Shield:
    return SHOT_HIT_SHIP_BGRA;
  case ShotEndReason::Rock:
    return SHOT_HIT_ROCK_BGRA;
  case ShotEndReason::Station:
    return SHOT_HIT_STATION_BGRA;
  case ShotEndReason::Expired:
    break;
  }
  return SHOT_EXPIRED_BGRA;
}

std::string ShotCountsText(const ShotCounts& _counts)
{
  return "shots fired " + std::to_string(_counts.fired) + ": hull " + std::to_string(_counts.hull) + ", shield " +
         std::to_string(_counts.shield) + ", rock " + std::to_string(_counts.rock) + ", station " + std::to_string(_counts.station) +
         ", expired " + std::to_string(_counts.expired) + " (F9)";
}

std::vector<HitCircle> RockCircles(std::span<const Rock> _rocks, std::uint32_t _tick)
{
  std::vector<HitCircle> circles;
  circles.reserve(_rocks.size());
  for (const Rock& rock : _rocks)
  {
    circles.push_back({RockPositionWorld(rock, static_cast<double>(_tick)), RockRadiusTiles(rock.size)});
  }
  return circles;
}

OutlineGrid OutlineGridFor(const Neuron::ViewLayout& _layout) noexcept
{
  OutlineGrid grid;
  grid.cellPixels = std::max(1, static_cast<int>(std::floor(_layout.windowPixelsPerArtPixel)));
  const int cell = grid.cellPixels;
  // The view's top-left corner is a cell corner; so is every whole number of cells from it.
  const auto alignedOrigin = [cell](int _offsetPixels)
  {
    const int remainder = ((_offsetPixels % cell) + cell) % cell;
    return remainder == 0 ? 0 : remainder - cell;
  };
  grid.originPixels = {alignedOrigin(_layout.offsetXPixels), alignedOrigin(_layout.offsetYPixels)};
  grid.columns = std::max(0, (_layout.windowPixels.widthPixels - grid.originPixels.x + cell - 1) / cell);
  grid.rows = std::max(0, (_layout.windowPixels.heightPixels - grid.originPixels.y + cell - 1) / cell);
  return grid;
}

std::array<Neuron::WorldVector, 4> RectCornersWorld(const Neuron::WorldRect& _boundsWorld) noexcept
{
  return {Neuron::WorldVector{_boundsWorld.minX, _boundsWorld.minY}, Neuron::WorldVector{_boundsWorld.maxX, _boundsWorld.minY},
          Neuron::WorldVector{_boundsWorld.maxX, _boundsWorld.maxY}, Neuron::WorldVector{_boundsWorld.minX, _boundsWorld.maxY}};
}

void AppendQuadOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels,
                       const std::array<Neuron::WorldVector, 4>& _cornersWorld, std::vector<Neuron::PixelRect>& _outRunsPixels)
{
  const OutlineGrid grid = OutlineGridFor(_layout);
  // The corners in order round the shape: each pair of neighbours is an edge of the quadrilateral it projects to.
  std::array<Neuron::PixelVector, 4> cornersGrid{};
  GridBounds boundsGrid{1e30f, 1e30f, -1e30f, -1e30f};
  for (std::size_t index = 0; index < _cornersWorld.size(); ++index)
  {
    cornersGrid[index] = ToGrid(grid, Neuron::WorldToWindowPixels(_layout, _cameraTopLeftPixels, _cornersWorld[index]));
    boundsGrid = {std::min(boundsGrid.minX, cornersGrid[index].x), std::min(boundsGrid.minY, cornersGrid[index].y),
                  std::max(boundsGrid.maxX, cornersGrid[index].x), std::max(boundsGrid.maxY, cornersGrid[index].y)};
  }
  const auto spanAt = [&cornersGrid](float _y) -> std::optional<std::pair<float, float>>
  {
    std::optional<std::pair<float, float>> span;
    for (std::size_t index = 0; index < cornersGrid.size(); ++index)
    {
      const Neuron::PixelVector from = cornersGrid[index];
      const Neuron::PixelVector to = cornersGrid[(index + 1) % cornersGrid.size()];
      if (from.y == to.y || (_y - from.y) * (_y - to.y) > 0.0f)
      {
        continue; // the line misses this edge
      }
      const float x = from.x + (_y - from.y) * (to.x - from.x) / (to.y - from.y);
      span = span.has_value() ? std::pair{std::min(span->first, x), std::max(span->second, x)} : std::pair{x, x};
    }
    return span;
  };
  AppendOutline(grid, boundsGrid, spanAt, _outRunsPixels);
}

void AppendSquareOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels, const Neuron::WorldRect& _boundsWorld,
                         std::vector<Neuron::PixelRect>& _outRunsPixels)
{
  AppendQuadOutline(_layout, _cameraTopLeftPixels, RectCornersWorld(_boundsWorld), _outRunsPixels);
}

void AppendCircleOutline(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels, const HitCircle& _circle,
                         std::vector<Neuron::PixelRect>& _outRunsPixels)
{
  const OutlineGrid grid = OutlineGridFor(_layout);
  const Neuron::PixelVector centerGrid = ToGrid(grid, Neuron::WorldToWindowPixels(_layout, _cameraTopLeftPixels, _circle.centerWorld));
  // A circle of radius r projects to an ellipse r * 16 * sqrt(2) pixels across its middle each way and r * 8 * sqrt(2) up and down.
  const float gridPerTile =
    _circle.radiusTiles * std::numbers::sqrt2_v<float> * _layout.windowPixelsPerArtPixel / static_cast<float>(grid.cellPixels);
  const float halfWidthGrid = gridPerTile * static_cast<float>(Neuron::TILE_HALF_WIDTH_PIXELS);
  const float halfHeightGrid = gridPerTile * static_cast<float>(Neuron::TILE_HALF_HEIGHT_PIXELS);
  if (halfWidthGrid <= 0.0f || halfHeightGrid <= 0.0f)
  {
    return;
  }
  const auto spanAt = [centerGrid, halfWidthGrid, halfHeightGrid](float _y) -> std::optional<std::pair<float, float>>
  {
    const float along = (_y - centerGrid.y) / halfHeightGrid;
    if (std::abs(along) > 1.0f)
    {
      return std::nullopt;
    }
    const float half = halfWidthGrid * std::sqrt(1.0f - along * along);
    return std::pair{centerGrid.x - half, centerGrid.x + half};
  };
  AppendOutline(grid,
                {centerGrid.x - halfWidthGrid, centerGrid.y - halfHeightGrid, centerGrid.x + halfWidthGrid, centerGrid.y + halfHeightGrid},
                spanAt, _outRunsPixels);
}

Neuron::PixelRect ShotEndMarkerPixels(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels,
                                      Neuron::WorldVector _positionWorld) noexcept
{
  const int sidePixels = SHOT_END_MARKER_ART_PIXELS * std::max(1, _layout.standardScale);
  const Neuron::PixelVector centerPixels = Neuron::WorldToWindowPixels(_layout, _cameraTopLeftPixels, _positionWorld);
  const float halfSide = static_cast<float>(sidePixels) / 2.0f;
  const Neuron::PixelPoint cornerPixels = Neuron::RoundToPixel({centerPixels.x - halfSide, centerPixels.y - halfSide});
  return {cornerPixels.x, cornerPixels.y, sidePixels, sidePixels};
}

void ShotDiagnostics::Toggle()
{
  m_shown = !m_shown;
  m_counts = {};
  m_openShots.clear();
  m_markers.clear();
  m_hitboxes = {};
}

void ShotDiagnostics::SetServerHitboxes(ServerHitboxes _hitboxes)
{
  m_hitboxes = std::move(_hitboxes);
}

void ShotDiagnostics::Record(const SectorSnapshot& _snapshot, std::span<const EntityId> _ownShipIds, std::uint64_t _nowMs)
{
  if (!m_shown)
  {
    return;
  }
  const auto isOwnShip = [&_snapshot, _ownShipIds](EntityId _shipId)
  { return _shipId != 0 && (_shipId == _snapshot.ownShipId || std::ranges::find(_ownShipIds, _shipId) != _ownShipIds.end()); };
  for (const ShotFired& fired : _snapshot.shotsFired)
  {
    if (isOwnShip(fired.shooterId) && std::ranges::find(m_openShots, fired.shotId, &OpenShot::shotId) == m_openShots.end())
    {
      m_openShots.push_back({fired.shotId, fired.tick});
      ++m_counts.fired;
    }
  }
  for (const ShotEnded& ended : _snapshot.shotsEnded)
  {
    const auto open = std::ranges::find(m_openShots, ended.shotId, &OpenShot::shotId);
    if (open == m_openShots.end())
    {
      continue; // another ship's shot, one fired before the diagnostics were on, or an end already counted
    }
    m_openShots.erase(open);
    switch (ended.reason)
    {
    case ShotEndReason::Hull:
      ++m_counts.hull;
      break;
    case ShotEndReason::Shield:
      ++m_counts.shield;
      break;
    case ShotEndReason::Rock:
      ++m_counts.rock;
      break;
    case ShotEndReason::Station:
      ++m_counts.station;
      break;
    case ShotEndReason::Expired:
      ++m_counts.expired;
      break;
    }
    m_markers.push_back({ended.positionWorld, ended.reason, _nowMs});
  }
  // A shot ends LASER_LIFETIME_TICKS after the tick it was fired in at the latest, and the snapshot of that tick carries it.
  std::erase_if(m_openShots,
                [&_snapshot](const OpenShot& _shot)
                {
                  return static_cast<std::uint64_t>(_snapshot.tick) >
                         static_cast<std::uint64_t>(_shot.tick) + static_cast<std::uint64_t>(LASER_LIFETIME_TICKS) + 1u;
                });
}

void ShotDiagnostics::Build(const Neuron::ViewLayout& _layout, Neuron::PixelPoint _cameraTopLeftPixels, std::uint64_t _nowMs,
                            Neuron::OverlayBatch& _outOverlay)
{
  std::erase_if(m_markers, [_nowMs](const ShotEndMarker& _marker) { return _nowMs >= _marker.startMs + SHOT_END_MARKER_MS; });
  if (!m_shown)
  {
    return;
  }
  // The markers are what the diagnostics are for: their room is kept, and the outlines have what is left.
  const std::size_t markerCount = std::min(m_markers.size(), SHOT_DIAGNOSTICS_MAX_RECTS);
  std::size_t outlineRoom = SHOT_DIAGNOSTICS_MAX_RECTS - markerCount;
  std::vector<Neuron::PixelRect> runsPixels;
  const auto layRuns = [&runsPixels, &outlineRoom, &_outOverlay](std::uint32_t _colorBgra)
  {
    for (const Neuron::PixelRect& run : runsPixels)
    {
      if (outlineRoom == 0)
      {
        break;
      }
      _outOverlay.AddSolid(run, _colorBgra);
      --outlineRoom;
    }
    runsPixels.clear();
  };
  for (const std::array<Neuron::WorldVector, 4>& shipWorld : m_hitboxes.shipsWorld)
  {
    AppendQuadOutline(_layout, _cameraTopLeftPixels, shipWorld, runsPixels);
  }
  layRuns(SHIP_HITBOX_BGRA);
  for (const HitCircle& rock : m_hitboxes.rocks)
  {
    AppendCircleOutline(_layout, _cameraTopLeftPixels, rock, runsPixels);
  }
  layRuns(ROCK_HITBOX_BGRA);
  for (std::size_t index = m_markers.size() - markerCount; index < m_markers.size(); ++index)
  {
    const ShotEndMarker& marker = m_markers[index];
    _outOverlay.AddSolid(ShotEndMarkerPixels(_layout, _cameraTopLeftPixels, marker.positionWorld), ShotEndColorBgra(marker.reason));
  }
}

} // namespace Game
