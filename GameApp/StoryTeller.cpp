#include "pch.h"

#include "StoryTeller.h"

#include <algorithm>
#include <ranges>

namespace Game
{

namespace
{

[[nodiscard]] std::uint32_t WordCount(std::string_view _line) noexcept
{
  return static_cast<std::uint32_t>(std::ranges::count(_line, ' ')) + 1;
}

/// How long _line is read for before it starts to fade.
[[nodiscard]] std::uint32_t ReadingTicks(std::string_view _line) noexcept
{
  return COMMS_BASE_TICKS + WordCount(_line) * COMMS_TICKS_PER_WORD;
}

/// The one line a step passed straight through keeps (Story.md §5): the last it says when met, or else the last when it comes up.
[[nodiscard]] std::string_view LastLineOf(const StoryStepText& _text) noexcept
{
  if (!_text.metLines.empty())
  {
    return _text.metLines.back();
  }
  return _text.enterLines.empty() ? std::string_view() : _text.enterLines.back();
}

[[nodiscard]] float FadeOpacity(std::uint32_t _tick, std::uint32_t _fadeStartTick) noexcept
{
  if (_tick < _fadeStartTick)
  {
    return 1.0f;
  }
  const std::uint32_t faded = _tick - _fadeStartTick;
  return faded >= COMMS_FADE_TICKS ? 0.0f : 1.0f - static_cast<float>(faded) / static_cast<float>(COMMS_FADE_TICKS);
}

} // namespace

void StoryTeller::Hear(StoryStep _step, std::uint32_t _tick)
{
  if (m_step == _step)
  {
    return;
  }
  const StoryStepText& text = StoryTextOf(_step);
  if (!m_step.has_value() || _step < *m_step)
  {
    // The first word from the server: a new commander hears the Steward wake, and one coming back hears where they left off.
    m_step = _step;
    if (_step == StoryStep::Contact)
    {
      Say(text.enterLines, _tick);
      Say(StewardLine(StewardCue::SkipOffer), _tick);
      m_offerRevealTick = m_lastRevealTick;
    }
    else if (_step != StoryStep::Done && !text.enterLines.empty())
    {
      Say(text.enterLines.back(), _tick);
    }
    m_metUntilTick = _tick;
    m_goalSinceTick = _tick;
    return;
  }

  const StoryStep from = *m_step;
  const std::string_view metGoal = CurrentGoal();
  m_metChapter = StoryTextOf(from).chapter;
  m_step = _step;
  m_choiceMade = true; // the offer is made on Contact only, and gone once the player is past it
  if (from == StoryStep::Contact && _step == StoryStep::Done && m_skipChosen)
  {
    Say(StewardLine(StewardCue::Skipped), _tick);
  }
  else
  {
    Say(StoryTextOf(from).metLines, _tick);
    for (auto passed = static_cast<std::uint8_t>(static_cast<std::uint8_t>(from) + 1); passed < static_cast<std::uint8_t>(_step); ++passed)
    {
      if (const std::string_view line = LastLineOf(StoryTextOf(static_cast<StoryStep>(passed))); !line.empty())
      {
        Say(line, _tick);
      }
    }
    Say(text.enterLines, _tick);
    if (_step == StoryStep::SendMiner && m_minerSelected && !m_minerSelectedSaid)
    {
      Say(StewardLine(StewardCue::MinerSelected), _tick);
      m_minerSelectedSaid = true;
    }
  }
  m_metGoal = metGoal;
  m_metUntilTick = metGoal.empty() ? _tick : _tick + GOAL_MET_TICKS;
  m_goalSinceTick = m_metUntilTick;
}

std::optional<StoryChoice> StoryTeller::Choose(StoryChoice _choice, std::uint32_t _tick)
{
  if (!Panels(_tick).offerShown)
  {
    return std::nullopt;
  }
  m_choiceMade = true;
  m_skipChosen = _choice == StoryChoice::Skip;
  return _choice;
}

void StoryTeller::NoteMinerSelection(bool _anySelected, std::uint32_t _tick)
{
  if (_anySelected == m_minerSelected)
  {
    return;
  }
  m_minerSelected = _anySelected;
  if (m_step != StoryStep::SendMiner)
  {
    return;
  }
  // SendMiner's goal follows the selection: a first selection is the goal "Select a Miner" met; letting go of every Miner puts it
  // back.
  if (_anySelected && _tick >= m_metUntilTick)
  {
    m_metChapter = StoryTextOf(StoryStep::SendMiner).chapter;
    m_metGoal = StoryTextOf(StoryStep::SendMiner).unselectedGoal;
    m_metUntilTick = _tick + GOAL_MET_TICKS;
  }
  m_goalSinceTick = std::max(_tick, m_metUntilTick);
  if (_anySelected && !m_minerSelectedSaid)
  {
    Say(StewardLine(StewardCue::MinerSelected), _tick);
    m_minerSelectedSaid = true;
  }
}

void StoryTeller::NoteShieldsDown(std::uint32_t _tick)
{
  if (m_step.has_value() && *m_step != StoryStep::Done && !m_shieldsDownSaid)
  {
    Say(StewardLine(StewardCue::ShieldsDown), _tick);
    m_shieldsDownSaid = true;
  }
}

void StoryTeller::NoteFrigateBack(std::uint32_t _tick)
{
  if (m_step.has_value() && *m_step != StoryStep::Done)
  {
    Say(StewardLine(StewardCue::WelcomeBack), _tick);
  }
}

void StoryTeller::NoteMinerLost(std::uint32_t _tick)
{
  if (m_step.has_value())
  {
    Say(StewardLine(StewardCue::MinerLost), _tick);
  }
}

void StoryTeller::NoteDroneSensed(std::uint32_t _tick)
{
  if (m_step == StoryStep::DestroySentry && !m_droneSensed)
  {
    Say(StewardLine(StewardCue::DroneSighted), _tick);
    m_droneSensed = true;
  }
}

StoryPanels StoryTeller::Panels(std::uint32_t _tick) const
{
  StoryPanels panels;
  if (!m_step.has_value())
  {
    return panels;
  }
  panels.shown = true;
  if (_tick < m_metUntilTick)
  {
    panels.chapter = m_metChapter;
    panels.goal = m_metGoal;
    panels.goalMet = true;
    panels.goalOpacity = FadeOpacity(_tick, m_metUntilTick - std::min(m_metUntilTick, COMMS_FADE_TICKS));
  }
  else
  {
    panels.chapter = StoryTextOf(*m_step).chapter;
    panels.goal = CurrentGoal();
    const bool hintDue = _tick - m_goalSinceTick >= HINT_DELAY_TICKS || (m_step == StoryStep::DestroySentry && m_droneSensed);
    panels.hint = hintDue ? CurrentHint() : std::string_view();
  }

  panels.offerShown = m_step == StoryStep::Contact && !m_choiceMade && _tick >= m_offerRevealTick;
  for (const QueuedLine& line : m_lines)
  {
    if (line.revealTick > _tick)
    {
      break;
    }
    // The offer's line stays while its buttons do.
    const bool held = panels.offerShown && line.text == StewardLine(StewardCue::SkipOffer);
    const float opacity = held ? 1.0f : FadeOpacity(_tick, line.revealTick + ReadingTicks(line.text));
    if (opacity > 0.0f)
    {
      panels.lines.push_back({line.text, opacity});
    }
  }
  if (panels.lines.size() > COMMS_LINES_SHOWN)
  {
    panels.lines.erase(panels.lines.begin(), panels.lines.end() - static_cast<std::ptrdiff_t>(COMMS_LINES_SHOWN));
  }
  return panels;
}

void StoryTeller::Say(std::string_view _line, std::uint32_t _tick)
{
  // Lines long gone are forgotten, so the queue holds what is on screen or still to come.
  std::erase_if(m_lines,
                [_tick](const QueuedLine& _queued) { return _queued.revealTick + ReadingTicks(_queued.text) + COMMS_FADE_TICKS < _tick; });
  const std::uint32_t revealTick = m_hasSpoken ? std::max(_tick, m_lastRevealTick + COMMS_REVEAL_TICKS) : _tick;
  m_lines.push_back({_line, revealTick});
  m_lastRevealTick = revealTick;
  m_hasSpoken = true;
}

void StoryTeller::Say(std::span<const std::string_view> _lines, std::uint32_t _tick)
{
  for (const std::string_view line : _lines)
  {
    Say(line, _tick);
  }
}

std::string_view StoryTeller::CurrentGoal() const noexcept
{
  if (!m_step.has_value())
  {
    return {};
  }
  const StoryStepText& text = StoryTextOf(*m_step);
  return !text.unselectedGoal.empty() && !m_minerSelected ? text.unselectedGoal : text.goal;
}

std::string_view StoryTeller::CurrentHint() const noexcept
{
  if (!m_step.has_value())
  {
    return {};
  }
  const StoryStepText& text = StoryTextOf(*m_step);
  return !text.unselectedGoal.empty() && !m_minerSelected ? text.unselectedHint : text.hint;
}

std::vector<std::string_view> WrapWords(std::string_view _text, int _maxWidth, const std::function<int(std::string_view)>& _measure)
{
  std::vector<std::string_view> lines;
  std::size_t lineStart = std::string_view::npos;
  std::size_t lineEnd = 0;
  std::size_t position = 0;
  while (position < _text.size())
  {
    if (_text[position] == ' ')
    {
      ++position;
      continue;
    }
    const std::size_t wordEnd = std::min(_text.find(' ', position), _text.size());
    if (lineStart == std::string_view::npos)
    {
      lineStart = position;
      lineEnd = wordEnd;
    }
    else if (_measure(_text.substr(lineStart, wordEnd - lineStart)) <= _maxWidth)
    {
      lineEnd = wordEnd;
    }
    else
    {
      lines.push_back(_text.substr(lineStart, lineEnd - lineStart));
      lineStart = position;
      lineEnd = wordEnd;
    }
    position = wordEnd;
  }
  if (lineStart != std::string_view::npos)
  {
    lines.push_back(_text.substr(lineStart, lineEnd - lineStart));
  }
  return lines;
}

} // namespace Game
