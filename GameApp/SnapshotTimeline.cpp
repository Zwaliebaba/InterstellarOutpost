#include "pch.h"

#include "SnapshotTimeline.h"

#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>

namespace Game
{

namespace
{

template <typename Event> void Keep(std::vector<Event>& _pending, const std::vector<Event>& _arrived)
{
  _pending.insert(_pending.end(), _arrived.begin(), _arrived.end());
}

template <typename Event> void Hand(std::vector<Event>& _pending, double _drawTick, std::vector<Event>& _outReleased)
{
  const auto due =
    std::ranges::find_if(_pending, [_drawTick](const Event& _event) { return static_cast<double>(_event.tick) > _drawTick; });
  _outReleased.assign(_pending.begin(), due);
  _pending.erase(_pending.begin(), due);
}

} // namespace

void SnapshotTimeline::Add(const SectorSnapshot& _snapshot)
{
  if (!m_frames.empty() && _snapshot.tick <= m_frames.back().tick)
  {
    return;
  }
  Frame frame{_snapshot.tick, {}};
  frame.ships.reserve(_snapshot.ships.size());
  for (const SensedShip& ship : _snapshot.ships)
  {
    if (ship.id != _snapshot.ownShipId)
    {
      frame.ships.push_back(ship);
    }
  }
  m_frames.push_back(std::move(frame));

  Keep(m_pending.shotsFired, _snapshot.shotsFired);
  Keep(m_pending.shotsEnded, _snapshot.shotsEnded);
  Keep(m_pending.collisions, _snapshot.collisions);
  Keep(m_pending.destroyed, _snapshot.destroyed);
  Keep(m_pending.arrived, _snapshot.arrived);

  const double errorTicks = static_cast<double>(_snapshot.tick) - m_serverTickEstimate;
  if (!m_started || std::abs(errorTicks) > TICK_ESTIMATE_RESET_TICKS)
  {
    m_serverTickEstimate = static_cast<double>(_snapshot.tick);
    m_started = true;
    return;
  }
  m_serverTickEstimate += errorTicks * TICK_ESTIMATE_EASE;
}

void SnapshotTimeline::AdvanceTick() noexcept
{
  if (m_started)
  {
    m_serverTickEstimate += 1.0;
  }
}

std::uint32_t ViewTickOf(double _drawTick) noexcept
{
  const double nearest = std::round(_drawTick);
  return nearest >= 1.0 && nearest <= static_cast<double>(std::numeric_limits<std::uint32_t>::max()) ? static_cast<std::uint32_t>(nearest)
                                                                                                     : 0;
}

double SnapshotTimeline::DrawTick(float _tickFraction) const noexcept
{
  if (!m_started)
  {
    return 0.0;
  }
  return m_serverTickEstimate - 1.0 - static_cast<double>(INTERPOLATION_DELAY_TICKS) + static_cast<double>(_tickFraction);
}

std::vector<SensedShip> SnapshotTimeline::ShipsAt(double _drawTick) const
{
  if (m_frames.empty())
  {
    return {};
  }
  // The last frame at or before the draw tick, or the first if none is.
  const auto after =
    std::ranges::find_if(m_frames, [_drawTick](const Frame& _frame) { return static_cast<double>(_frame.tick) > _drawTick; });
  if (after == m_frames.begin())
  {
    return m_frames.front().ships;
  }
  const Frame& earlier = *std::prev(after);
  if (after == m_frames.end())
  {
    return earlier.ships;
  }
  const Frame& later = *after;
  const float fraction =
    static_cast<float>((_drawTick - static_cast<double>(earlier.tick)) / static_cast<double>(later.tick - earlier.tick));

  std::vector<SensedShip> ships = earlier.ships;
  for (SensedShip& ship : ships)
  {
    const auto next = std::ranges::find(later.ships, ship.id, &SensedShip::id);
    if (next != later.ships.end())
    {
      ship.positionWorld = ship.positionWorld + (next->positionWorld - ship.positionWorld) * fraction;
    }
  }
  return ships;
}

std::optional<ShipClass> SnapshotTimeline::ShipClassOf(EntityId _shipId) const noexcept
{
  for (auto frame = m_frames.rbegin(); frame != m_frames.rend(); ++frame)
  {
    const auto ship = std::ranges::find(frame->ships, _shipId, &SensedShip::id);
    if (ship != frame->ships.end())
    {
      return ship->shipClass;
    }
  }
  return std::nullopt;
}

std::optional<Faction> SnapshotTimeline::FactionOf(EntityId _shipId) const noexcept
{
  for (auto frame = m_frames.rbegin(); frame != m_frames.rend(); ++frame)
  {
    const auto ship = std::ranges::find(frame->ships, _shipId, &SensedShip::id);
    if (ship != frame->ships.end())
    {
      return ship->faction;
    }
  }
  return std::nullopt;
}

TimelineEvents SnapshotTimeline::Release(double _drawTick)
{
  TimelineEvents released;
  Hand(m_pending.shotsFired, _drawTick, released.shotsFired);
  Hand(m_pending.shotsEnded, _drawTick, released.shotsEnded);
  Hand(m_pending.collisions, _drawTick, released.collisions);
  Hand(m_pending.destroyed, _drawTick, released.destroyed);
  Hand(m_pending.arrived, _drawTick, released.arrived);

  // Only the last frame at or before the draw tick, and those after it, can still be drawn.
  while (m_frames.size() >= 2 && static_cast<double>(m_frames[1].tick) <= _drawTick)
  {
    m_frames.pop_front();
  }
  return released;
}

} // namespace Game
