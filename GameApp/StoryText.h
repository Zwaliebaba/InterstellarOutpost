// Every word the tutorial story shows (Design/Story.md §4; ADR-036): the objectives panel's chapter, goal and hint for each step,
// and the Steward's lines. They live in StoryText.cpp and nowhere else, so the text can be edited without reading any logic.
#pragma once

#include "StoryStep.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace Game
{

/// What the panels show for one step. Every string is ASCII: the HUD's fonts hold printable ASCII and nothing else of use here.
struct StoryStepText
{
  std::string_view chapter;                     // the objectives panel's heading
  std::string_view goal;                        // in the imperative; empty for a step with no goal (Contact)
  std::string_view hint;                        // the keys, shown after a delay without progress; may be empty
  std::span<const std::string_view> enterLines; // the Steward's, when the step comes up
  std::span<const std::string_view> metLines;   // and when its goal is met
  /// SendMiner's goal and hint before any Miner is selected (Story.md 3.1), which the server never learns of. Empty elsewhere.
  std::string_view unselectedGoal;
  std::string_view unselectedHint;
};

/// The text for _step.
[[nodiscard]] const StoryStepText& StoryTextOf(StoryStep _step) noexcept;

/// The Steward's lines for what happens rather than a step coming up.
enum class StewardCue : std::uint8_t
{
  SkipOffer,    // after Contact's lines, with the Skip and Go on buttons
  Skipped,      // the player chose Skip
  ShieldsDown,  // the Frigate's shield first reaches zero, during the tutorial
  WelcomeBack,  // the Frigate returns after its destruction, during the tutorial
  MinerLost,    // a Miner is destroyed, at any time
  DroneSighted, // a drone is first sensed while the goal is to destroy one
  MinerSelected // a Miner is first selected while the goal is to send one (Story.md 3.2)
};

[[nodiscard]] std::string_view StewardLine(StewardCue _cue) noexcept;

/// The two buttons of the skip offer.
[[nodiscard]] std::string_view StoryChoiceLabel(StoryChoice _choice) noexcept;

/// The comms panel's heading.
[[nodiscard]] std::string_view CommsTitle() noexcept;

} // namespace Game
