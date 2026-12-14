// What the objectives and comms panels show (Design/Story.md §2; ADR-036): the current goal and its hint, and the Steward's lines
// with the time each has been on screen, worked out from the story's step as the server reports it and from what the client sees
// happen. It holds no text of its own (StoryText.h) and draws nothing (Hud does).
#pragma once

#include "FlightTuning.h"
#include "StoryStep.h"
#include "StoryText.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace Game
{

/// A goal's hint appears after this long without progress on it (Story.md §2, HINT_DELAY_SECONDS).
inline constexpr std::uint32_t HINT_DELAY_TICKS = 8 * TICKS_PER_SECOND;

/// A goal just met stays this long, shown as met and fading over its last COMMS_FADE_TICKS, before the next appears.
inline constexpr std::uint32_t GOAL_MET_TICKS = 2 * TICKS_PER_SECOND;

/// A Steward's line is on screen for COMMS_BASE_TICKS and COMMS_TICKS_PER_WORD a word (COMMS_SECONDS_PER_WORD, 0.4 s), then fades
/// out over COMMS_FADE_TICKS. Lines that come together appear at most one every COMMS_REVEAL_TICKS, so each can be read.
inline constexpr std::uint32_t COMMS_BASE_TICKS = 3 * TICKS_PER_SECOND;
inline constexpr std::uint32_t COMMS_TICKS_PER_WORD = 24;
inline constexpr std::uint32_t COMMS_FADE_TICKS = TICKS_PER_SECOND;
inline constexpr std::uint32_t COMMS_REVEAL_TICKS = 2 * TICKS_PER_SECOND;

/// The comms panel holds at most this many lines, newest at the bottom.
inline constexpr std::size_t COMMS_LINES_SHOWN = 4;

/// One of the Steward's lines as the comms panel shows it now.
struct CommsLine
{
  std::string_view text;
  float opacity = 1.0f; // 1 until it starts to fade, then down to 0
};

/// What the two panels show at one tick.
struct StoryPanels
{
  bool shown = false; // nothing before the server has said where the player is
  std::string_view chapter;
  std::string_view goal; // empty while there is none
  bool goalMet = false;  // the goal just met, before the next appears
  float goalOpacity = 1.0f;
  std::string_view hint;        // empty until it is due
  std::vector<CommsLine> lines; // oldest first, at most COMMS_LINES_SHOWN
  bool offerShown = false;      // the Skip and Go on buttons
};

class StoryTeller
{
public:
  /// The step the server said the player is on at _tick (FlightClient::Story). The first one heard starts the panels; a later
  /// one that moves on plays what each step passed says (Story.md §5: a goal met ahead of time has its lines cut to the last).
  /// The same step again changes nothing.
  void Hear(StoryStep _step, std::uint32_t _tick);

  /// The player chose _choice on the skip offer at _tick. Returns the request to send, and hides the buttons; nothing when the
  /// offer is not shown, or was answered already.
  [[nodiscard]] std::optional<StoryChoice> Choose(StoryChoice _choice, std::uint32_t _tick);

  /// Whether any of the player's Miners is selected now: SendMiner's goal is to select one, then to send it.
  void NoteMinerSelection(bool _anySelected, std::uint32_t _tick);
  /// What the client saw happen, at _tick.
  void NoteShieldsDown(std::uint32_t _tick);
  void NoteFrigateBack(std::uint32_t _tick);
  void NoteMinerLost(std::uint32_t _tick);
  void NoteDroneSensed(std::uint32_t _tick);

  [[nodiscard]] StoryPanels Panels(std::uint32_t _tick) const;

  /// The step last heard; nothing before the first.
  [[nodiscard]] std::optional<StoryStep> Step() const noexcept
  {
    return m_step;
  }

private:
  struct QueuedLine
  {
    std::string_view text;
    std::uint32_t revealTick = 0; // when it appears
  };

  void Say(std::string_view _line, std::uint32_t _tick);
  void Say(std::span<const std::string_view> _lines, std::uint32_t _tick);
  /// The goal and hint on screen now, for the step and the selection as they are.
  [[nodiscard]] std::string_view CurrentGoal() const noexcept;
  [[nodiscard]] std::string_view CurrentHint() const noexcept;

  std::optional<StoryStep> m_step;
  std::vector<QueuedLine> m_lines; // in the order they appear
  std::uint32_t m_lastRevealTick = 0;
  bool m_hasSpoken = false;
  std::uint32_t m_offerRevealTick = 0; // the offer's line, after which the buttons show
  bool m_choiceMade = false;
  bool m_skipChosen = false;
  bool m_minerSelected = false;
  bool m_droneSensed = false;
  bool m_shieldsDownSaid = false;
  bool m_minerSelectedSaid = false;
  std::string_view m_metChapter; // the goal just met, shown until m_metUntilTick
  std::string_view m_metGoal;
  std::uint32_t m_metUntilTick = 0;
  std::uint32_t m_goalSinceTick = 0; // when the goal on screen appeared, for its hint
};

/// _text broken at spaces into lines no wider than _maxWidth by _measure, in the order they read. A word wider than _maxWidth on
/// its own takes a line of its own rather than being cut. Nothing for empty text.
[[nodiscard]] std::vector<std::string_view> WrapWords(std::string_view _text, int _maxWidth,
                                                      const std::function<int(std::string_view)>& _measure);

} // namespace Game
