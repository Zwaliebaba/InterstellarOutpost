// Where a player is in the tutorial story, as the server keeps it and the client shows it (Design/Story.md §4; ADR-035).
#pragma once

#include <cstdint>

namespace Game
{

/// The goals of chapters 1 to 3 in order, one at a time, and Done after the last. The server moves a player on; the client shows
/// the goal and the Steward's lines for it. Story.md's 3.1 (select a Miner) is shown by the client inside SendMiner, because a
/// selection is the client's alone and the server never learns of it.
enum class StoryStep : std::uint8_t
{
  Contact,         // 1.1: the Steward wakes up and offers to skip
  FlyToStarbase,   // 1.2
  StopAlongside,   // 1.3
  LeaveSafeZone,   // 2.1
  DestroySentry,   // 2.2
  SendMiner,       // 3.1 and 3.2: a Miner sent to a rock
  SendSecondMiner, // 3.3
  DeliverOre,      // 3.4
  Done             // finished or skipped; a player who never had the tutorial is here too
};

/// The player's answer to the Steward's offer to skip, which is made on Contact only.
enum class StoryChoice : std::uint8_t
{
  GoOn, // play the tutorial
  Skip  // go straight to Done
};

} // namespace Game
