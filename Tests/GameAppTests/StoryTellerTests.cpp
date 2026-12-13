#include "pch.h"

#include "StoryTeller.h"
#include "StoryText.h"

#include <algorithm>
#include <iterator>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

/// The texts of _panels' lines, oldest first.
[[nodiscard]] std::vector<std::string_view> Texts(const Game::StoryPanels& _panels)
{
  std::vector<std::string_view> texts;
  std::ranges::transform(_panels.lines, std::back_inserter(texts), &Game::CommsLine::text);
  return texts;
}

[[nodiscard]] bool Shows(const Game::StoryPanels& _panels, std::string_view _line)
{
  return std::ranges::find(_panels.lines, _line, &Game::CommsLine::text) != _panels.lines.end();
}

/// Every line _teller shows between _fromTick and _toTick, once each, in the order they appear. Panels is a view of one tick, so
/// this is read before anything else is said.
[[nodiscard]] std::vector<std::string_view> Heard(const Game::StoryTeller& _teller, std::uint32_t _fromTick, std::uint32_t _toTick)
{
  std::vector<std::string_view> heard;
  for (std::uint32_t tick = _fromTick; tick < _toTick; tick += 30)
  {
    for (const std::string_view line : Texts(_teller.Panels(tick)))
    {
      if (std::ranges::find(heard, line) == heard.end())
      {
        heard.push_back(line);
      }
    }
  }
  return heard;
}

/// Long enough for every line queued so far to have appeared and faded.
constexpr std::uint32_t QUIET_TICKS = 60 * Game::TICKS_PER_SECOND;

/// A width in which every character is one unit wide.
[[nodiscard]] int Characters(std::string_view _text)
{
  return static_cast<int>(_text.size());
}

} // namespace

TEST_CLASS(StoryTellerTests)
{
public:
  TEST_METHOD(NothingIsShownBeforeTheServerHasSaid)
  {
    const Game::StoryTeller teller;
    const Game::StoryPanels panels = teller.Panels(100);
    Assert::IsFalse(panels.shown);
    Assert::IsTrue(panels.lines.empty());
    Assert::IsFalse(panels.offerShown);
  }

  TEST_METHOD(ContactsLinesAppearOneAtATimeAndTheOfferFollowsThem)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::Contact, 0);
    const Game::StoryStepText& contact = Game::StoryTextOf(Game::StoryStep::Contact);
    Game::StoryPanels panels = teller.Panels(0);
    Assert::IsTrue(panels.shown);
    Assert::IsTrue(panels.goal.empty()); // no goal yet
    Assert::IsTrue(Texts(panels) == std::vector{contact.enterLines[0]});
    Assert::IsFalse(panels.offerShown);
    panels = teller.Panels(Game::COMMS_REVEAL_TICKS);
    Assert::IsTrue(Texts(panels) == std::vector{contact.enterLines[0], contact.enterLines[1]});

    // The offer's line comes after the three, and its buttons with it; it stays up until it is answered.
    const std::uint32_t offerTick = 3 * Game::COMMS_REVEAL_TICKS;
    Assert::IsFalse(teller.Panels(offerTick - 1).offerShown);
    Assert::IsTrue(teller.Panels(offerTick).offerShown);
    Assert::IsTrue(Shows(teller.Panels(offerTick), Game::StewardLine(Game::StewardCue::SkipOffer)));
    panels = teller.Panels(offerTick + QUIET_TICKS);
    Assert::IsTrue(panels.offerShown);
    Assert::IsTrue(Texts(panels) == std::vector{Game::StewardLine(Game::StewardCue::SkipOffer)});
  }

  TEST_METHOD(TheOfferIsAnsweredOnceAndOnlyWhileItIsShown)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::Contact, 0);
    Assert::IsFalse(teller.Choose(Game::StoryChoice::Skip, 0).has_value()); // not offered yet
    const std::uint32_t shownTick = QUIET_TICKS;
    Assert::IsTrue(teller.Choose(Game::StoryChoice::Skip, shownTick) == Game::StoryChoice::Skip);
    Assert::IsFalse(teller.Panels(shownTick).offerShown);
    Assert::IsFalse(teller.Choose(Game::StoryChoice::GoOn, shownTick).has_value());

    // The server's Done follows: the Steward acknowledges the skip, and the standing goal is up.
    teller.Hear(Game::StoryStep::Done, shownTick + 10);
    const Game::StoryPanels panels = teller.Panels(shownTick + 10);
    Assert::IsTrue(Shows(panels, Game::StewardLine(Game::StewardCue::Skipped)));
    Assert::IsTrue(panels.goal == Game::StoryTextOf(Game::StoryStep::Done).goal);
  }

  TEST_METHOD(FlyingOffTakesTheOfferAway)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::Contact, 0);
    teller.Hear(Game::StoryStep::FlyToStarbase, 30);
    Assert::IsFalse(teller.Panels(QUIET_TICKS).offerShown);
    Assert::IsFalse(teller.Choose(Game::StoryChoice::Skip, QUIET_TICKS).has_value());
    Assert::IsTrue(teller.Panels(QUIET_TICKS).goal == Game::StoryTextOf(Game::StoryStep::FlyToStarbase).goal);
  }

  TEST_METHOD(AGoalMetIsShownAsMetThenTheNextWithItsHintAfterTheDelay)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::FlyToStarbase, 0);
    const Game::StoryStepText& fly = Game::StoryTextOf(Game::StoryStep::FlyToStarbase);
    const Game::StoryStepText& stop = Game::StoryTextOf(Game::StoryStep::StopAlongside);
    Assert::IsTrue(teller.Panels(Game::HINT_DELAY_TICKS - 1).hint.empty());
    Assert::IsTrue(teller.Panels(Game::HINT_DELAY_TICKS).hint == fly.hint);

    const std::uint32_t metTick = 1000;
    teller.Hear(Game::StoryStep::StopAlongside, metTick);
    Game::StoryPanels panels = teller.Panels(metTick);
    Assert::IsTrue(panels.goalMet);
    Assert::IsTrue(panels.goal == fly.goal);
    Assert::AreEqual(1.0f, panels.goalOpacity);
    Assert::IsTrue(teller.Panels(metTick + Game::GOAL_MET_TICKS - 1).goalOpacity < 1.0f);
    panels = teller.Panels(metTick + Game::GOAL_MET_TICKS);
    Assert::IsFalse(panels.goalMet);
    Assert::IsTrue(panels.goal == stop.goal);
    Assert::IsTrue(panels.hint.empty());
    Assert::IsTrue(teller.Panels(metTick + Game::GOAL_MET_TICKS + Game::HINT_DELAY_TICKS).hint == stop.hint);
    Assert::IsTrue(Shows(teller.Panels(metTick), stop.enterLines[0]));
  }

  TEST_METHOD(StepsPassedStraightThroughKeepOnlyTheirLastLine)
  {
    // A player who did chapter 2's work early: from stopped alongside straight to sending a Miner.
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::StopAlongside, 0);
    teller.Hear(Game::StoryStep::SendMiner, QUIET_TICKS);
    const Game::StoryStepText& leave = Game::StoryTextOf(Game::StoryStep::LeaveSafeZone);
    const Game::StoryStepText& destroy = Game::StoryTextOf(Game::StoryStep::DestroySentry);
    const Game::StoryStepText& send = Game::StoryTextOf(Game::StoryStep::SendMiner);
    Assert::IsTrue(Heard(teller, QUIET_TICKS, 2 * QUIET_TICKS) ==
                   std::vector{leave.enterLines.back(), destroy.metLines.back(), send.enterLines[0], send.enterLines[1]});
  }

  TEST_METHOD(TheCommsPanelHoldsTheLastFourAndEachFades)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::FlyToStarbase, 0);
    for (int count = 0; count < 5; ++count)
    {
      teller.NoteMinerLost(0);
    }
    const std::uint32_t allTick = 5 * Game::COMMS_REVEAL_TICKS;
    Assert::AreEqual(Game::COMMS_LINES_SHOWN, teller.Panels(allTick).lines.size());
    // The first line, said at 0, is read for its words and then fades.
    const std::string_view first = Game::StoryTextOf(Game::StoryStep::FlyToStarbase).enterLines.back();
    const auto words = static_cast<std::uint32_t>(std::ranges::count(first, ' ') + 1);
    const std::uint32_t fadeTick = Game::COMMS_BASE_TICKS + words * Game::COMMS_TICKS_PER_WORD;
    Game::StoryTeller alone;
    alone.Hear(Game::StoryStep::FlyToStarbase, 0);
    Assert::AreEqual(1.0f, alone.Panels(fadeTick).lines.at(0).opacity);
    const float fading = alone.Panels(fadeTick + Game::COMMS_FADE_TICKS / 2).lines.at(0).opacity;
    Assert::IsTrue(fading > 0.0f && fading < 1.0f);
    Assert::IsTrue(alone.Panels(fadeTick + Game::COMMS_FADE_TICKS).lines.empty());
  }

  TEST_METHOD(SendMinersGoalFollowsTheSelection)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::SendMiner, 0);
    const Game::StoryStepText& send = Game::StoryTextOf(Game::StoryStep::SendMiner);
    Assert::IsTrue(teller.Panels(0).goal == send.unselectedGoal);
    Assert::IsTrue(teller.Panels(Game::HINT_DELAY_TICKS).hint == send.unselectedHint);

    teller.NoteMinerSelection(true, 1000);
    Game::StoryPanels panels = teller.Panels(1000);
    Assert::IsTrue(panels.goalMet && panels.goal == send.unselectedGoal);
    Assert::IsTrue(teller.Panels(1000 + Game::GOAL_MET_TICKS).goal == send.goal);
    Assert::IsTrue(Heard(teller, 1000, 2000) == std::vector{Game::StewardLine(Game::StewardCue::MinerSelected)});

    teller.NoteMinerSelection(false, 2000);
    Assert::IsTrue(teller.Panels(2000).goal == send.unselectedGoal);
  }

  TEST_METHOD(TheStewardSpeaksOfWhatHappensOnlyWhenItFits)
  {
    Game::StoryTeller teller;
    teller.Hear(Game::StoryStep::LeaveSafeZone, 0);
    teller.NoteDroneSensed(QUIET_TICKS); // not yet the goal
    teller.NoteShieldsDown(QUIET_TICKS);
    teller.NoteShieldsDown(QUIET_TICKS + 1); // once only
    Assert::IsTrue(Heard(teller, QUIET_TICKS, 2 * QUIET_TICKS) == std::vector{Game::StewardLine(Game::StewardCue::ShieldsDown)});
    teller.Hear(Game::StoryStep::DestroySentry, 2 * QUIET_TICKS);
    Assert::IsTrue(teller.Panels(2 * QUIET_TICKS + Game::GOAL_MET_TICKS).hint.empty());
    teller.NoteDroneSensed(2 * QUIET_TICKS + Game::GOAL_MET_TICKS);
    // The hint comes with the first drone sensed, before its delay.
    Assert::IsTrue(teller.Panels(2 * QUIET_TICKS + Game::GOAL_MET_TICKS).hint == Game::StoryTextOf(Game::StoryStep::DestroySentry).hint);
    teller.NoteDroneSensed(2 * QUIET_TICKS + Game::GOAL_MET_TICKS + 1); // once only
    Assert::IsTrue(Heard(teller, 2 * QUIET_TICKS, 3 * QUIET_TICKS) == std::vector{Game::StewardLine(Game::StewardCue::DroneSighted)});

    // Once the tutorial is done the Steward keeps quiet, but for a Miner lost.
    Game::StoryTeller done;
    done.Hear(Game::StoryStep::Done, 0);
    done.NoteShieldsDown(1);
    done.NoteFrigateBack(1);
    done.NoteMinerLost(1);
    Assert::IsTrue(Texts(done.Panels(1)) == std::vector{Game::StewardLine(Game::StewardCue::MinerLost)});
  }

  TEST_METHOD(EveryStepHasAChapterAndEveryLineIsAsciiOfReadableLength)
  {
    std::vector<std::string_view> all;
    for (std::uint8_t step = 0; step <= static_cast<std::uint8_t>(Game::StoryStep::Done); ++step)
    {
      const Game::StoryStepText& text = Game::StoryTextOf(static_cast<Game::StoryStep>(step));
      Assert::IsFalse(text.chapter.empty());
      all.insert(all.end(), {text.chapter, text.goal, text.hint, text.unselectedGoal, text.unselectedHint});
      all.insert(all.end(), text.enterLines.begin(), text.enterLines.end());
      all.insert(all.end(), text.metLines.begin(), text.metLines.end());
    }
    for (std::uint8_t cue = 0; cue <= static_cast<std::uint8_t>(Game::StewardCue::MinerSelected); ++cue)
    {
      all.push_back(Game::StewardLine(static_cast<Game::StewardCue>(cue)));
    }
    for (const std::string_view text : all)
    {
      Assert::IsTrue(std::ranges::all_of(text, [](char _character) { return _character >= ' ' && _character <= '~'; }));
      Assert::IsTrue(text.size() <= 110); // Story.md §2: about 90, wrapped on screen
    }
  }

  TEST_METHOD(WordsWrapAtSpacesWithinTheWidth)
  {
    Assert::IsTrue(Game::WrapWords("", 10, Characters).empty());
    Assert::IsTrue(Game::WrapWords("one two three", 7, Characters) == std::vector<std::string_view>{"one two", "three"});
    Assert::IsTrue(Game::WrapWords("one two three", 13, Characters) == std::vector<std::string_view>{"one two three"});
    // A word too wide takes its own line; spaces between words don't make lines of their own.
    Assert::IsTrue(Game::WrapWords("a  enormous b", 4, Characters) == std::vector<std::string_view>{"a", "enormous", "b"});
  }
};

} // namespace GameAppTests
