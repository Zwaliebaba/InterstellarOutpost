#include "pch.h"

#include "PoseHistory.h"

#include <algorithm>

namespace Game
{

int RewindTicks(std::uint32_t _tick, std::uint32_t _viewTick) noexcept
{
  if (_viewTick == 0 || _tick == 0)
  {
    return 0;
  }
  const std::int64_t behindTicks = static_cast<std::int64_t>(_tick) - 1 - static_cast<std::int64_t>(_viewTick);
  return static_cast<int>(std::clamp<std::int64_t>(behindTicks, 0, REWIND_MAX_TICKS));
}

void PoseHistory::Record(std::uint32_t _tick, std::span<const ShipPose> _ships)
{
  if (m_count > 0 && _tick != FrameAt(0).tick + 1)
  {
    m_count = 0;
  }
  m_newest = m_count == 0 ? 0 : (m_newest + 1) % FRAME_COUNT;
  m_count = std::min(m_count + 1, FRAME_COUNT);
  Frame& frame = m_frames[m_newest];
  frame.tick = _tick;
  frame.record = m_records++;
  frame.ships.assign(_ships.begin(), _ships.end());

  // An appearance before the oldest frame kept is covered by the frames from then on: every tick a query can name is one of them.
  const std::uint64_t oldestRecord = FrameAt(m_count - 1).record;
  std::erase_if(m_appearances, [oldestRecord](const Appearance& _appearance) { return _appearance.record <= oldestRecord; });
}

void PoseHistory::Appear(EntityId _id, const HullPose& _pose)
{
  const auto at = std::ranges::lower_bound(m_appearances, _id, {}, &Appearance::id);
  if (at != m_appearances.end() && at->id == _id)
  {
    *at = {_id, m_records, _pose};
    return;
  }
  m_appearances.insert(at, {_id, m_records, _pose});
}

void PoseHistory::Clear() noexcept
{
  m_count = 0;
  m_appearances.clear();
}

std::optional<HullPose> PoseHistory::PoseAt(EntityId _id, std::uint32_t _tick) const
{
  const auto appearance = std::ranges::lower_bound(m_appearances, _id, {}, &Appearance::id);
  const Appearance* appeared = appearance != m_appearances.end() && appearance->id == _id ? &*appearance : nullptr;
  if (m_count == 0)
  {
    return appeared != nullptr ? std::optional(appeared->pose) : std::nullopt;
  }
  // The frames are consecutive ticks, newest first by age.
  const std::uint32_t newestTick = FrameAt(0).tick;
  const std::uint32_t oldestTick = FrameAt(m_count - 1).tick;
  const std::uint32_t tick = std::clamp(_tick, oldestTick, newestTick);
  const Frame& frame = FrameAt(newestTick - tick);
  if (appeared != nullptr && frame.record < appeared->record)
  {
    return appeared->pose;
  }
  const auto ship = std::ranges::lower_bound(frame.ships, _id, {}, &ShipPose::id);
  return ship != frame.ships.end() && ship->id == _id ? std::optional(ship->pose) : std::nullopt;
}

std::optional<std::uint32_t> PoseHistory::OldestTick() const noexcept
{
  return m_count > 0 ? std::optional(FrameAt(m_count - 1).tick) : std::nullopt;
}

std::optional<std::uint32_t> PoseHistory::NewestTick() const noexcept
{
  return m_count > 0 ? std::optional(FrameAt(0).tick) : std::nullopt;
}

const PoseHistory::Frame& PoseHistory::FrameAt(std::size_t _age) const noexcept
{
  return m_frames[(m_newest + FRAME_COUNT - _age) % FRAME_COUNT];
}

} // namespace Game
