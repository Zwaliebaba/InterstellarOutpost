// Where every ship stood at the end of each of the last few ticks: what a shot is tested against when it is rewound to what its
// shooter saw (ADR-033).
#pragma once

#include "CombatTuning.h"
#include "FlightProtocol.h"
#include "HullBox.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Game
{

/// One ship's pose in a frame of the history.
struct ShipPose
{
  EntityId id = 0;
  HullPose pose;
};

/// How many ticks back a shot fired in _tick by a command made at _viewTick is tested: from the frame before _tick, where the
/// ships stand when the tick's shots are tested, back to _viewTick, held to 0 to REWIND_MAX_TICKS. 0 for a _viewTick of 0, a
/// command made before its client had a snapshot, and for one claiming a view newer than that frame.
[[nodiscard]] int RewindTicks(std::uint32_t _tick, std::uint32_t _viewTick) noexcept;

/// The last REWIND_MAX_TICKS + 1 frames of the sector: each one every ship's pose at the end of a tick, which is what that
/// tick's snapshot carries. A ship placed in the sector by anything but flight (an arrival, a return, a restore) starts its
/// history again where it was placed, so no pose it had before is ever given for it.
class PoseHistory
{
public:
  /// The poses of every ship at the end of _tick, _ships sorted by id. _tick is the one after the last recorded; any other
  /// starts the frames again from it. The oldest frame beyond the last REWIND_MAX_TICKS + 1 is dropped.
  void Record(std::uint32_t _tick, std::span<const ShipPose> _ships);

  /// _id has just been placed at _pose. It stands there at every tick before the first frame recorded after now, and whatever
  /// was kept for it before is never given again.
  void Appear(EntityId _id, const HullPose& _pose);

  /// Forgets every frame and every ship.
  void Clear() noexcept;

  /// Where _id stood at the end of _tick. A tick older than the oldest frame kept is the oldest frame; newer than the newest,
  /// the newest. Before the first frame recorded after the ship last appeared, where it appeared. Nothing for a ship the
  /// frame does not hold and that has not appeared since.
  [[nodiscard]] std::optional<HullPose> PoseAt(EntityId _id, std::uint32_t _tick) const;

  /// The ticks of the oldest and the newest frames kept; nothing before the first is recorded.
  [[nodiscard]] std::optional<std::uint32_t> OldestTick() const noexcept;
  [[nodiscard]] std::optional<std::uint32_t> NewestTick() const noexcept;

private:
  static constexpr std::size_t FRAME_COUNT = static_cast<std::size_t>(REWIND_MAX_TICKS) + 1;

  struct Frame
  {
    std::uint32_t tick = 0;
    std::uint64_t record = 0;    // how many frames were recorded before this one: it orders frames and appearances
    std::vector<ShipPose> ships; // sorted by id
  };

  /// A ship placed since the oldest frame kept: its pose stands for every frame recorded before it appeared.
  struct Appearance
  {
    EntityId id = 0;
    std::uint64_t record = 0; // the record of the first frame after it
    HullPose pose;
  };

  [[nodiscard]] const Frame& FrameAt(std::size_t _age) const noexcept; // 0 is the newest

  std::array<Frame, FRAME_COUNT> m_frames; // a ring: each keeps its vector's capacity from tick to tick
  std::size_t m_newest = 0;                // index of the newest frame, while m_count > 0
  std::size_t m_count = 0;
  std::uint64_t m_records = 0;           // frames recorded so far: the record the next one gets
  std::vector<Appearance> m_appearances; // sorted by id
};

} // namespace Game
