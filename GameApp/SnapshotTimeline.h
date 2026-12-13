// Everything but the own ship, drawn a little in the past between the snapshots on either side (Design/MVP-Combat.md §5,
// ADR-013).
#pragma once

#include "CombatTuning.h"
#include "FlightProtocol.h"
#include "FlightTuning.h"

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace Game
{

/// INTERPOLATION_DELAY_MS in ticks.
inline constexpr int INTERPOLATION_DELAY_TICKS = INTERPOLATION_DELAY_MS * TICKS_PER_SECOND / 1000;

/// A server tick estimate further than this from a new snapshot's tick is reset to it rather than eased toward it.
inline constexpr double TICK_ESTIMATE_RESET_TICKS = INTERPOLATION_DELAY_TICKS;

/// How much of the difference between the estimate and a new snapshot's tick the estimate takes up: enough to follow a
/// change in delay within a second, little enough that jitter does not shake the other ships.
inline constexpr double TICK_ESTIMATE_EASE = 0.1;

/// What a command made while the other ships are drawn at _drawTick says of it (ShipCommand::viewTick): the nearest tick, so the
/// server rewinds a shot to the frame nearest what the player saw (ADR-033). 0 before the first snapshot, when DrawTick is 0, and
/// for a draw tick before the server's first.
[[nodiscard]] std::uint32_t ViewTickOf(double _drawTick) noexcept;

/// The events a snapshot carries, handed out when the delayed clock reaches them.
struct TimelineEvents
{
  std::vector<ShotFired> shotsFired;
  std::vector<ShotEnded> shotsEnded;
  std::vector<ShipsCollided> collisions;
  std::vector<ShipDestroyed> destroyed;
  std::vector<ShipArrived> arrived;
};

/// The snapshots that arrived, and a clock that runs INTERPOLATION_DELAY_TICKS behind the server's: far enough that the
/// snapshot after it has almost always arrived, even one interval late.
class SnapshotTimeline
{
public:
  /// Keeps _snapshot's ships, less the own ship, and its events, and moves the server tick estimate toward its tick. A
  /// snapshot no newer than the newest kept is the server's word on nothing new and is ignored.
  void Add(const SectorSnapshot& _snapshot);

  /// One client tick has passed: so has one of the server's.
  void AdvanceTick() noexcept;

  /// The server tick the other ships are drawn at, _tickFraction into the client's tick: the estimate, less a tick as the
  /// own ship is drawn, less the delay. Before the first snapshot, 0.
  [[nodiscard]] double DrawTick(float _tickFraction) const noexcept;

  /// Every ship but the own one at _drawTick: between the snapshot at or before it and the one after, with the earlier
  /// one's facing, so no ship shows a facing the server never gave it. A ship missing from the later snapshot holds where
  /// it was, and one only in the later snapshot is not there yet. Past the newest snapshot, the newest.
  [[nodiscard]] std::vector<SensedShip> ShipsAt(double _drawTick) const;

  /// Every event whose tick _drawTick has reached, oldest first, each once. Snapshots _drawTick no longer needs are
  /// dropped.
  [[nodiscard]] TimelineEvents Release(double _drawTick);

  /// The class of _shipId in the newest snapshot kept that senses it: for an event whose ship may not be drawn.
  [[nodiscard]] std::optional<ShipClass> ShipClassOf(EntityId _shipId) const noexcept;

  /// The faction of _shipId from the newest frame that holds it, or nothing if no frame does.
  [[nodiscard]] std::optional<Faction> FactionOf(EntityId _shipId) const noexcept;

  [[nodiscard]] double ServerTickEstimate() const noexcept
  {
    return m_serverTickEstimate;
  }

private:
  struct Frame
  {
    std::uint32_t tick = 0;
    std::vector<SensedShip> ships;
  };

  std::deque<Frame> m_frames; // oldest first
  TimelineEvents m_pending;   // each oldest first
  double m_serverTickEstimate = 0.0;
  bool m_started = false;
};

} // namespace Game
