// One player's tutorial story on the server: the goal they are on, and the facts that move them on (Design/Story.md §4 and §5;
// ADR-035). The server reports what happened and what it sees; this decides what that means for the story.
#pragma once

#include "MiningTuning.h"
#include "StoryStep.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace Game
{

/// 1.2, fly to the Starbase, is met within this distance of the Starbase's footprint.
inline constexpr float STORY_NEAR_STARBASE_TILES = 3.0f;

/// 1.3, come to a stop alongside, is met with no set speed within this distance of the Starbase's footprint.
inline constexpr float STORY_ALONGSIDE_TILES = 4.0f;

/// 2.2: a player is credited with a destroyed drone that their laser struck within this many ticks before it was destroyed,
/// 5 s at 60 Hz. Another commander finishing it off still counts (Story.md §4).
inline constexpr std::uint32_t STORY_KILL_CREDIT_TICKS = 300;

/// A player's story as it is kept: the goal, and what they have done that a goal asks for. Each fact is latched when it
/// happens, whatever the goal is then, so a goal already met is passed as soon as it comes up (Story.md §5, "Nothing is
/// locked").
struct StoryRecord
{
  StoryStep step = StoryStep::Done;
  bool leftSafeZone = false;
  bool destroyedSentry = false;
  std::array<bool, MINERS_PER_PLAYER> minerSent{}; // each of the player's Miners has had a MineOrder
  bool deliveredOre = false;

  friend bool operator==(const StoryRecord&, const StoryRecord&) = default;
};

/// What the goals that depend on where the Frigate is now read, worked out by the server each tick.
struct StoryView
{
  bool hasFrigate = false;             // false while it is destroyed and waiting to come back
  float frigateToStarbaseTiles = 0.0f; // from the Starbase's footprint; 0 on its edge
  float frigateSetSpeedTilesPerSecond = 0.0f;
};

class StoryProgress
{
public:
  /// A player who never has the tutorial, or has finished it: on Done.
  StoryProgress() = default;

  explicit StoryProgress(const StoryRecord& _record) noexcept
    : m_record(_record)
  {
  }

  /// A new player starting the tutorial: on Contact, with nothing done.
  [[nodiscard]] static StoryProgress Tutorial() noexcept;

  [[nodiscard]] StoryStep Step() const noexcept
  {
    return m_record.step;
  }

  [[nodiscard]] const StoryRecord& Record() const noexcept
  {
    return m_record;
  }

  /// Protected from other players (Design.md, Newcomer protection) until Done or the first delivery of ore, whichever comes
  /// first. The delivery ends it even ahead of Done, so a player can't keep out of PvP for good by leaving a goal undone while
  /// their Miners work.
  [[nodiscard]] bool IsNewcomer() const noexcept;

  /// The player's Starbase is lit (Design/Story.md §3, §5): from their first delivery of ore, or once they are on Done, by
  /// finishing the tutorial, skipping it or never having had it.
  [[nodiscard]] bool StarbaseLit() const noexcept;

  /// The facts, latched. A player on Done has nothing left to note, so these change nothing there, and the record of a player
  /// who never had the tutorial stays as it started.
  void NoteOutsideSafeZone() noexcept;
  void NoteSentryDestroyed() noexcept;
  /// _minerIndex is the Miner's place among the player's; one past MINERS_PER_PLAYER is ignored.
  void NoteMinerSent(std::size_t _minerIndex) noexcept;
  void NoteDelivery() noexcept;

  /// The answer to the offer to skip, taken on Contact only: Skip goes to Done and GoOn to FlyToStarbase. True when it moved the
  /// step; false on any other step, where the offer has been answered already or was never made.
  bool Choose(StoryChoice _choice) noexcept;

  /// Moves on through every goal that is met by the facts so far and _view; true when the step changed. Contact is also left
  /// when the player sets a speed, which is going on without answering the offer.
  bool Advance(const StoryView& _view) noexcept;

private:
  [[nodiscard]] bool IsMet(StoryStep _step, const StoryView& _view) const noexcept;

  StoryRecord m_record;
};

} // namespace Game
