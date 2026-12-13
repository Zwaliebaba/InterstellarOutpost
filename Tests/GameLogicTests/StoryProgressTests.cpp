#include "pch.h"

#include "MiningTuning.h"
#include "StoryProgress.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The Frigate stopped this far from the Starbase's footprint.
[[nodiscard]] Game::StoryView StoppedAt(float _toStarbaseTiles)
{
  return {true, _toStarbaseTiles, 0.0f};
}

/// The Frigate under way, at a set speed of 2 tiles a second, this far from the Starbase's footprint.
[[nodiscard]] Game::StoryView UnderWayAt(float _toStarbaseTiles)
{
  return {true, _toStarbaseTiles, 2.0f};
}

constexpr float FAR_TILES = 20.0f;

} // namespace

TEST_CLASS(StoryProgressTests)
{
public:
  TEST_METHOD(APlayerWithoutTheTutorialIsDoneAndNoNewcomer)
  {
    Game::StoryProgress story;
    Assert::IsTrue(story.Step() == Game::StoryStep::Done);
    Assert::IsFalse(story.IsNewcomer());
    Assert::IsFalse(story.Advance(StoppedAt(0.0f)));
    Assert::IsFalse(story.Choose(Game::StoryChoice::GoOn));
    Assert::IsTrue(story.Step() == Game::StoryStep::Done);
  }

  TEST_METHOD(TheTutorialStartsOnContactWithNothingDoneAsANewcomer)
  {
    const Game::StoryProgress story = Game::StoryProgress::Tutorial();
    Assert::IsTrue(story.Step() == Game::StoryStep::Contact);
    Assert::IsTrue(story.IsNewcomer());
    Game::StoryRecord expected;
    expected.step = Game::StoryStep::Contact;
    Assert::IsTrue(story.Record() == expected);
  }

  TEST_METHOD(TheOfferToSkipIsAnsweredOnContactOnly)
  {
    Game::StoryProgress skipped = Game::StoryProgress::Tutorial();
    Assert::IsTrue(skipped.Choose(Game::StoryChoice::Skip));
    Assert::IsTrue(skipped.Step() == Game::StoryStep::Done);
    Assert::IsFalse(skipped.IsNewcomer()); // skipping ends the protection with the tutorial
    Assert::IsFalse(skipped.Choose(Game::StoryChoice::GoOn));

    Game::StoryProgress playing = Game::StoryProgress::Tutorial();
    Assert::IsTrue(playing.Choose(Game::StoryChoice::GoOn));
    Assert::IsTrue(playing.Step() == Game::StoryStep::FlyToStarbase);
    Assert::IsTrue(playing.IsNewcomer());
    // Once answered, the offer is not made again.
    Assert::IsFalse(playing.Choose(Game::StoryChoice::Skip));
    Assert::IsTrue(playing.Step() == Game::StoryStep::FlyToStarbase);
  }

  TEST_METHOD(SettingASpeedOnContactGoesOnWithoutAnAnswer)
  {
    Game::StoryProgress story = Game::StoryProgress::Tutorial();
    Assert::IsFalse(story.Advance(StoppedAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::Contact);
    Assert::IsTrue(story.Advance(UnderWayAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::FlyToStarbase);
  }

  TEST_METHOD(TheFirstGoalsFollowTheFrigateToTheStarbaseAndToAStop)
  {
    Game::StoryProgress story = Game::StoryProgress::Tutorial();
    static_cast<void>(story.Choose(Game::StoryChoice::GoOn));
    Assert::IsFalse(story.Advance(UnderWayAt(Game::STORY_NEAR_STARBASE_TILES + 0.5f)));
    Assert::IsTrue(story.Advance(UnderWayAt(Game::STORY_NEAR_STARBASE_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::StopAlongside);
    // Still under way, or stopped too far off, is not alongside.
    Assert::IsFalse(story.Advance(UnderWayAt(1.0f)));
    Assert::IsFalse(story.Advance(StoppedAt(Game::STORY_ALONGSIDE_TILES + 0.5f)));
    Assert::IsTrue(story.Advance(StoppedAt(Game::STORY_ALONGSIDE_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::LeaveSafeZone);
  }

  TEST_METHOD(NoFrigateMeetsNoGoalThatAsksForOne)
  {
    Game::StoryProgress story = Game::StoryProgress::Tutorial();
    const Game::StoryView destroyed{false, 0.0f, 2.0f};
    Assert::IsFalse(story.Advance(destroyed));
    static_cast<void>(story.Choose(Game::StoryChoice::GoOn));
    Assert::IsFalse(story.Advance(destroyed));
    Assert::IsTrue(story.Step() == Game::StoryStep::FlyToStarbase);
  }

  TEST_METHOD(EachLaterGoalIsMetByItsFact)
  {
    Game::StoryProgress story = Game::StoryProgress::Tutorial();
    static_cast<void>(story.Choose(Game::StoryChoice::GoOn));
    static_cast<void>(story.Advance(StoppedAt(0.0f)));
    Assert::IsTrue(story.Step() == Game::StoryStep::LeaveSafeZone);

    story.NoteOutsideSafeZone();
    Assert::IsTrue(story.Advance(UnderWayAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::DestroySentry);
    story.NoteSentryDestroyed();
    Assert::IsTrue(story.Advance(UnderWayAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::SendMiner);

    // Either Miner is the first; the same one twice is not the second.
    story.NoteMinerSent(1);
    Assert::IsTrue(story.Advance(UnderWayAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::SendSecondMiner);
    story.NoteMinerSent(1);
    story.NoteMinerSent(Game::MINERS_PER_PLAYER); // not a Miner of theirs: ignored
    Assert::IsFalse(story.Advance(UnderWayAt(FAR_TILES)));
    story.NoteMinerSent(0);
    Assert::IsTrue(story.Advance(UnderWayAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::DeliverOre);

    Assert::IsTrue(story.IsNewcomer());
    story.NoteDelivery();
    Assert::IsTrue(story.Advance(UnderWayAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::Done);
    Assert::IsFalse(story.IsNewcomer());
  }

  TEST_METHOD(AGoalAlreadyMetIsPassedAsSoonAsItComesUp)
  {
    // Nothing is locked (Story.md §5): everything done ahead of its goal counts the moment the goal arrives.
    Game::StoryProgress story = Game::StoryProgress::Tutorial();
    story.NoteOutsideSafeZone();
    story.NoteSentryDestroyed();
    story.NoteMinerSent(0);
    story.NoteMinerSent(1);
    Assert::IsTrue(story.Step() == Game::StoryStep::Contact);
    static_cast<void>(story.Choose(Game::StoryChoice::GoOn));
    Assert::IsTrue(story.Advance(StoppedAt(1.0f)));
    Assert::IsTrue(story.Step() == Game::StoryStep::DeliverOre);
  }

  TEST_METHOD(TheFirstDeliveryEndsTheProtectionAheadOfDone)
  {
    Game::StoryProgress story = Game::StoryProgress::Tutorial();
    story.NoteDelivery();
    Assert::IsTrue(story.Step() == Game::StoryStep::Contact);
    Assert::IsFalse(story.IsNewcomer());
  }

  TEST_METHOD(TheStarbaseLightsOnTheFirstDeliveryOrOnDone)
  {
    // Dark through the tutorial, lit by the first delivery whatever the goal, by a skip, and for a player without the tutorial.
    Game::StoryProgress delivered = Game::StoryProgress::Tutorial();
    Assert::IsFalse(delivered.StarbaseLit());
    delivered.NoteSentryDestroyed();
    Assert::IsFalse(delivered.StarbaseLit());
    delivered.NoteDelivery();
    Assert::IsTrue(delivered.StarbaseLit());
    Assert::IsTrue(delivered.Step() == Game::StoryStep::Contact);

    Game::StoryProgress skipped = Game::StoryProgress::Tutorial();
    Assert::IsTrue(skipped.Choose(Game::StoryChoice::Skip));
    Assert::IsTrue(skipped.StarbaseLit());
    Assert::IsTrue(Game::StoryProgress().StarbaseLit());
  }

  TEST_METHOD(OnDoneNothingIsNoted)
  {
    Game::StoryProgress story;
    story.NoteOutsideSafeZone();
    story.NoteSentryDestroyed();
    story.NoteMinerSent(0);
    story.NoteDelivery();
    Assert::IsTrue(story.Record() == Game::StoryRecord{});
  }

  TEST_METHOD(AKeptRecordIsTakenUpAsItWas)
  {
    Game::StoryRecord kept;
    kept.step = Game::StoryStep::SendSecondMiner;
    kept.leftSafeZone = true;
    kept.destroyedSentry = true;
    kept.minerSent[0] = true;
    Game::StoryProgress story(kept);
    Assert::IsTrue(story.Record() == kept);
    Assert::IsTrue(story.IsNewcomer());
    story.NoteMinerSent(1);
    Assert::IsTrue(story.Advance(StoppedAt(FAR_TILES)));
    Assert::IsTrue(story.Step() == Game::StoryStep::DeliverOre);
  }
};

} // namespace GameLogicTests
