#include "pch.h"

#include "StationState.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

TEST_CLASS(StationStateTests)
{
public:
  TEST_METHOD(StagesFollowIntegrityInFifths)
  {
    using enum Game::StationStage;
    Assert::IsTrue(Game::StationStageFor(100) == Intact);
    Assert::IsTrue(Game::StationStageFor(99) == Damaged1);
    Assert::IsTrue(Game::StationStageFor(80) == Damaged1);
    Assert::IsTrue(Game::StationStageFor(79) == Damaged2);
    Assert::IsTrue(Game::StationStageFor(60) == Damaged2);
    Assert::IsTrue(Game::StationStageFor(59) == Damaged3);
    Assert::IsTrue(Game::StationStageFor(40) == Damaged3);
    Assert::IsTrue(Game::StationStageFor(39) == Damaged4);
    Assert::IsTrue(Game::StationStageFor(20) == Damaged4);
    Assert::IsTrue(Game::StationStageFor(19) == Damaged5);
    Assert::IsTrue(Game::StationStageFor(1) == Damaged5);
    Assert::IsTrue(Game::StationStageFor(0) == Destroyed);
  }

  TEST_METHOD(IntegrityOutsideItsRangeIsClamped)
  {
    Assert::IsTrue(Game::StationStageFor(150) == Game::StationStage::Intact);
    Assert::IsTrue(Game::StationStageFor(-5) == Game::StationStage::Destroyed);
  }

  TEST_METHOD(EveryStateNamesItsTag)
  {
    using enum Game::StationStage;
    Assert::AreEqual(std::string_view("On"), Game::StationStateTag({Intact, true}));
    Assert::AreEqual(std::string_view("Dark"), Game::StationStateTag({Intact, false}));
    Assert::AreEqual(std::string_view("Damaged1"), Game::StationStateTag({Damaged1, true}));
    Assert::AreEqual(std::string_view("Damaged5"), Game::StationStateTag({Damaged5, true}));
    Assert::AreEqual(std::string_view("Destroyed"), Game::StationStateTag({Destroyed, true}));
    // Dark and damaged together is not drawn yet (StationStates.md §0, 4): the damaged stage shows.
    Assert::AreEqual(std::string_view("Damaged3"), Game::StationStateTag({Damaged3, false}));
  }

  TEST_METHOD(DamageSpreadsOverTheBreachesStageByStage)
  {
    using enum Game::BreachOverlay;
    using Overlays = std::array<Game::BreachOverlay, Game::STATION_BREACH_COUNT>;
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Intact, false) == Overlays{None, None, None, None, None});
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Damaged1, false) == Overlays{None, None, None, None, None});
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Damaged2, false) == Overlays{Light, None, None, None, None});
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Damaged3, false) == Overlays{Light, Light, None, None, None});
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Damaged4, false) == Overlays{Heavy, Light, Light, None, None});
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Damaged5, false) == Overlays{Heavy, Heavy, Heavy, Light, Light});
  }

  TEST_METHOD(AWreckSmouldersAndThenIsCold)
  {
    using enum Game::BreachOverlay;
    using Overlays = std::array<Game::BreachOverlay, Game::STATION_BREACH_COUNT>;
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Destroyed, true) == Overlays{Light, Light, Light, None, None});
    Assert::IsTrue(Game::BreachOverlays(Game::StationStage::Destroyed, false) == Overlays{None, None, None, None, None});
  }

  TEST_METHOD(EachStagesNewDamageStrikesItsNewestBreach)
  {
    Assert::AreEqual(std::size_t{0}, Game::NewestBreach(Game::StationStage::Damaged1));
    Assert::AreEqual(std::size_t{0}, Game::NewestBreach(Game::StationStage::Damaged2));
    Assert::AreEqual(std::size_t{1}, Game::NewestBreach(Game::StationStage::Damaged3));
    Assert::AreEqual(std::size_t{2}, Game::NewestBreach(Game::StationStage::Damaged4));
    Assert::AreEqual(std::size_t{4}, Game::NewestBreach(Game::StationStage::Damaged5));
  }
};

} // namespace GameCommonTests
