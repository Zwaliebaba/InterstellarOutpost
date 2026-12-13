#include "pch.h"

#include "StoryText.h"

#include <array>

namespace Game
{

namespace
{

// The lines of Design/Story.md §4, drafts until the owner has read them (§8). One sentence or a few short ones each, at most
// about 90 characters (Story.md §2); the comms panel wraps what is longer.

// Chapter 1: Arrival.
constexpr std::array<std::string_view, 3> CONTACT_LINES = {
  "Contact. Navy hull, colonial transponder. Hello.",
  "I am the Steward of this starbase. I was told to expect a commander.",
  "That was thirty-one years ago. I kept the lights off to save power.",
};
constexpr std::array<std::string_view, 1> FLY_TO_STARBASE_LINES = {
  "I'd come out to meet you, but I am a starbase.",
};
constexpr std::array<std::string_view, 1> STOP_ALONGSIDE_LINES = {
  "The docking clamps froze in the second winter. Stay alongside, I'll keep an eye on you.",
};

// Chapter 2: Sentries.
constexpr std::array<std::string_view, 3> LEAVE_SAFE_ZONE_LINES = {
  "You should know about the drones. The colony built them to protect us.",
  "They stopped answering to me on the night everyone left. They answer to something else now.",
  "The ring on your map is as far as my protection reaches. Nothing fires inside it, not them and not you.",
};
constexpr std::array<std::string_view, 1> DESTROY_SENTRY_MET_LINES = {
  "One fewer. They'll be back. Something out there still runs the drone bay.",
};

// Chapter 3: Ore.
constexpr std::array<std::string_view, 2> SEND_MINER_LINES = {
  "The hangar still has two mining ships. They've been waiting for an order for thirty-one years.",
  "They're very patient. I'd like them to be less patient.",
};
constexpr std::array<std::string_view, 1> SEND_SECOND_MINER_LINES = {
  "And the other. They work better as a pair. So did most of us.",
};
constexpr std::array<std::string_view, 1> DELIVER_ORE_LINES = {
  "The belt is outside the ring. If the drones find them, they won't argue. You might.",
};
constexpr std::array<std::string_view, 3> DELIVER_ORE_MET_LINES = {
  "Ore received. Patching the main bus.",
  "There. Lights on. I'd forgotten what the hangar looked like.",
  "This is your starbase now, Commander. Let's see what else we can wake up.",
};

constexpr std::string_view CHAPTER_ARRIVAL = "Chapter 1: Arrival";
constexpr std::string_view CHAPTER_SENTRIES = "Chapter 2: Sentries";
constexpr std::string_view CHAPTER_ORE = "Chapter 3: Ore";

// By StoryStep.
const std::array<StoryStepText, 9> STEP_TEXTS = {{
  {CHAPTER_ARRIVAL, "", "", CONTACT_LINES, {}, "", ""},
  {CHAPTER_ARRIVAL, "Fly to the Starbase", "W raises your speed and S lowers it. A and D turn.", FLY_TO_STARBASE_LINES, {}, "", ""},
  {CHAPTER_ARRIVAL, "Come to a stop alongside", "Hold S to slow to a stop. There is no reverse.", STOP_ALONGSIDE_LINES, {}, "", ""},
  {CHAPTER_SENTRIES, "Fly out past the ring", "The ring on the minimap is the edge of the safe zone.", LEAVE_SAFE_ZONE_LINES, {}, "", ""},
  {CHAPTER_SENTRIES, "Destroy a sentry", "Space fires the laser along your heading.", {}, DESTROY_SENTRY_MET_LINES, "", ""},
  {CHAPTER_ORE,
   "Send it to a rock",
   "With a Miner selected, right-click an asteroid.",
   SEND_MINER_LINES,
   {},
   "Select a Miner",
   "Left-click a Miner, or its row in the Miners panel."},
  {CHAPTER_ORE, "Send the other one", "Shift + left-click adds a ship to the selection.", SEND_SECOND_MINER_LINES, {}, "", ""},
  {CHAPTER_ORE, "Deliver ore to the Starbase", "", DELIVER_ORE_LINES, DELIVER_ORE_MET_LINES, "", ""},
  {"Standing orders", "Keep the ore coming", "", {}, {}, "", ""},
}};

} // namespace

const StoryStepText& StoryTextOf(StoryStep _step) noexcept
{
  const auto index = static_cast<std::size_t>(_step);
  return STEP_TEXTS[index < STEP_TEXTS.size() ? index : STEP_TEXTS.size() - 1];
}

std::string_view StewardLine(StewardCue _cue) noexcept
{
  switch (_cue)
  {
  case StewardCue::SkipOffer:
    return "If you've done this before, I can skip the introductions.";
  case StewardCue::Skipped:
    return "Understood. The hangar is yours, Commander.";
  case StewardCue::ShieldsDown:
    return "Shields down. The ring is behind you, and they won't follow you in.";
  case StewardCue::WelcomeBack:
    return "Welcome back. I've left that out of the log.";
  case StewardCue::MinerLost:
    return "We've lost a Miner. The hangar will build another. It's slow, but it means well.";
  case StewardCue::DroneSighted:
    return "Red hull, closing. That one is ours. Was.";
  case StewardCue::MinerSelected:
    return "The belt is north-east of us, past the ring. Any rock will do. They aren't fussy.";
  }
  return "";
}

std::string_view StoryChoiceLabel(StoryChoice _choice) noexcept
{
  return _choice == StoryChoice::Skip ? "Skip" : "Go on";
}

std::string_view CommsTitle() noexcept
{
  return "Steward";
}

} // namespace Game
