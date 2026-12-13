#include "pch.h"

#include "CombatTuning.h"
#include "ShipEffects.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

TEST_CLASS(ShipEffectsTests)
{
public:
  TEST_METHOD(TheHullShowsLightThenHeavyDamageAtTheThresholds)
  {
    Assert::IsTrue(Game::DamageStageFor(100) == Game::DamageStage::None);
    Assert::IsTrue(Game::DamageStageFor(Game::DAMAGE_LIGHT_PERCENT + 1) == Game::DamageStage::None);
    Assert::IsTrue(Game::DamageStageFor(Game::DAMAGE_LIGHT_PERCENT) == Game::DamageStage::Light);
    Assert::IsTrue(Game::DamageStageFor(Game::DAMAGE_HEAVY_PERCENT + 1) == Game::DamageStage::Light);
    Assert::IsTrue(Game::DamageStageFor(Game::DAMAGE_HEAVY_PERCENT) == Game::DamageStage::Heavy);
    Assert::IsTrue(Game::DamageStageFor(1) == Game::DamageStage::Heavy);
  }

  TEST_METHOD(EachClassGetsEffectsTheSizeOfItsHull)
  {
    Assert::IsTrue(Game::EffectSizeName(Game::ShipClass::Frigate) == "Small");
    Assert::IsTrue(Game::EffectSizeName(Game::ShipClass::Destroyer) == "Medium");
    Assert::IsTrue(Game::EffectSizeName(Game::ShipClass::Miner) == "Small");
    for (std::size_t index = 0; index < Game::SHIP_CLASSES.size(); ++index)
    {
      Assert::AreEqual(index, static_cast<std::size_t>(Game::SHIP_CLASSES[index])); // indexable by ShipClass
    }
  }

  TEST_METHOD(EachWreckGetsADriftAndKeepsIt)
  {
    Assert::IsTrue(Game::DebrisTagFor(7) == Game::DebrisTagFor(7));
    Assert::IsTrue(Game::DebrisTagFor(3) == "Drift_A");
    Assert::IsTrue(Game::DebrisTagFor(4) == "Drift_B");
    Assert::IsTrue(Game::DebrisTagFor(5) == "Drift_C");
  }

  TEST_METHOD(AWreckDriftsOnAsTheShipFlew)
  {
    const Neuron::WorldVector driftWorld = Game::DriftPositionWorld({10.0f, 20.0f}, {2.0f, -1.0f}, 1500);
    Assert::AreEqual(13.0f, driftWorld.x, 1e-5f);
    Assert::AreEqual(18.5f, driftWorld.y, 1e-5f);
  }
};

} // namespace GameAppTests
