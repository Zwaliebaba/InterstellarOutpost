#include "pch.h"

#include "RockView.h"

#include <algorithm>
#include <utility>

namespace Game
{

std::string_view RockSpritePath(RockSize _size) noexcept
{
  return ROCK_SPRITE_PATHS[static_cast<std::size_t>(_size)];
}

Neuron::PixelPoint RockAnchorPixels(const Neuron::SpriteSheet& _sheet) noexcept
{
  const Neuron::PixelPoint canvasCenterPixels{_sheet.CanvasWidthPixels() / 2, _sheet.CanvasHeightPixels() / 2};
  if (_sheet.Frames().empty())
  {
    return canvasCenterPixels;
  }
  const Neuron::SpriteFrame& frame = _sheet.Frames().front();
  if (frame.cellIndex < 0 || static_cast<std::size_t>(frame.cellIndex) >= _sheet.Cells().size())
  {
    return canvasCenterPixels;
  }
  const Neuron::PixelRect& cell = _sheet.Cells()[static_cast<std::size_t>(frame.cellIndex)];
  return {frame.offsetPixels.x + cell.width / 2, frame.offsetPixels.y + cell.height / 2};
}

void RockView::Apply(const SectorSnapshot& _snapshot, double _tick)
{
  // Where a rock is before the records change it, since a rock gone is no longer kept afterwards. One that entered in this
  // same snapshot is found there.
  const auto puffAt = [this, &_snapshot, _tick](RockId _id)
  {
    const auto entered = std::ranges::find(_snapshot.rocksEntered, _id, [](const RockEntered& _record) { return _record.rock.id; });
    if (entered != _snapshot.rocksEntered.end())
    {
      m_puffsWorld.push_back(RockPositionWorld(entered->rock, _tick));
      return;
    }
    const auto known = std::ranges::find(m_rocks, _id, &Rock::id);
    if (known != m_rocks.end())
    {
      m_puffsWorld.push_back(RockPositionWorld(*known, _tick));
    }
  };
  for (const RockChanged& changed : _snapshot.rocksChanged)
  {
    puffAt(changed.id);
  }
  for (const RockGone& gone : _snapshot.rocksGone)
  {
    puffAt(gone.id);
  }
  ApplyRockRecords(_snapshot, m_rocks);
}

std::vector<DrawnRock> RockView::RocksAt(double _tick) const
{
  std::vector<DrawnRock> drawn;
  drawn.reserve(m_rocks.size());
  for (const Rock& rock : m_rocks)
  {
    const Neuron::WorldVector positionWorld = RockPositionWorld(rock, _tick);
    const float radiusTiles = RockRadiusTiles(rock.size);
    drawn.push_back(
      {rock.id,
       rock.size,
       positionWorld,
       {positionWorld.x - radiusTiles, positionWorld.y - radiusTiles, positionWorld.x + radiusTiles, positionWorld.y + radiusTiles}});
  }
  return drawn;
}

std::vector<Neuron::WorldVector> RockView::TakePuffs()
{
  return std::exchange(m_puffsWorld, {});
}

} // namespace Game
