#include "pch.h"

#include "Combat.h"
#include "CombatTuning.h"
#include "Durability.h"
#include "PlayerId.h"

#include <array>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// The id of test player _number: _number in its first byte, the rest zero.
[[nodiscard]] constexpr Game::PlayerId Player(std::uint8_t _number)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  bytes[0] = static_cast<std::byte>(_number);
  return Game::PlayerId::FromBytes(bytes);
}

} // namespace

TEST_CLASS(CombatTests)
{
public:
  TEST_METHOD(InPvEOnlyTheOtherSideCanBeHurt)
  {
    const Game::Combatant player{Game::PLAYER_FACTION, Player(1)};
    const Game::Combatant otherPlayer{Game::PLAYER_FACTION, Player(2)};
    const Game::Combatant drone{Game::ENEMY_FACTION, Game::NO_PLAYER};
    Assert::IsTrue(Game::CanDamage(player, drone, Game::ZoneKind::PvE));
    Assert::IsTrue(Game::CanDamage(drone, player, Game::ZoneKind::PvE));
    Assert::IsFalse(Game::CanDamage(player, otherPlayer, Game::ZoneKind::PvE));
    Assert::IsFalse(Game::CanDamage(drone, drone, Game::ZoneKind::PvE));
  }

  TEST_METHOD(InPvPAnyoneButYourOwnShipsCanBeHurt)
  {
    const Game::Combatant player{Game::PLAYER_FACTION, Player(1)};
    const Game::Combatant playersEscort{Game::PLAYER_FACTION, Player(1)};
    const Game::Combatant otherPlayer{Game::PLAYER_FACTION, Player(2)};
    const Game::Combatant drone{Game::ENEMY_FACTION, Game::NO_PLAYER};
    const Game::Combatant otherDrone{Game::ENEMY_FACTION, Game::NO_PLAYER};
    Assert::IsTrue(Game::CanDamage(player, otherPlayer, Game::ZoneKind::PvP));
    Assert::IsFalse(Game::CanDamage(player, playersEscort, Game::ZoneKind::PvP));
    Assert::IsTrue(Game::CanDamage(player, drone, Game::ZoneKind::PvP));
    Assert::IsTrue(Game::CanDamage(drone, player, Game::ZoneKind::PvP));
    // Nobody controls either: the sides decide, so drones of one side don't fight.
    Assert::IsFalse(Game::CanDamage(drone, otherDrone, Game::ZoneKind::PvP));
  }

  TEST_METHOD(NobodyInASafeZoneDamagesOrIsDamaged)
  {
    const Game::Combatant player{Game::PLAYER_FACTION, Player(1)};
    const Game::Combatant otherPlayer{Game::PLAYER_FACTION, Player(2)};
    const Game::Combatant drone{Game::ENEMY_FACTION, Game::NO_PLAYER};
    Game::Combatant safePlayer = player;
    safePlayer.inSafeZone = true;
    Game::Combatant safeOtherPlayer = otherPlayer;
    safeOtherPlayer.inSafeZone = true;
    Game::Combatant safeDrone = drone;
    safeDrone.inSafeZone = true;
    for (const Game::ZoneKind zone : {Game::ZoneKind::PvE, Game::ZoneKind::PvP})
    {
      // The target is inside: it cannot be hurt. The attacker is inside: it cannot hurt. Both: neither.
      Assert::IsFalse(Game::CanDamage(drone, safePlayer, zone));
      Assert::IsFalse(Game::CanDamage(safePlayer, drone, zone));
      Assert::IsFalse(Game::CanDamage(safeDrone, player, zone));
      Assert::IsFalse(Game::CanDamage(player, safeDrone, zone));
      Assert::IsFalse(Game::CanDamage(safeDrone, safePlayer, zone));
      Assert::IsFalse(Game::CanDamage(safePlayer, safeDrone, zone));
      // Outside every zone the rule is the kind's own.
      Assert::IsTrue(Game::CanDamage(drone, player, zone));
      Assert::IsTrue(Game::CanDamage(player, drone, zone));
    }
    Assert::IsFalse(Game::CanDamage(safePlayer, otherPlayer, Game::ZoneKind::PvP));
    Assert::IsFalse(Game::CanDamage(player, safeOtherPlayer, Game::ZoneKind::PvP));
    Assert::IsFalse(Game::CanDamage(safePlayer, safeOtherPlayer, Game::ZoneKind::PvP));
    Assert::IsTrue(Game::CanDamage(player, otherPlayer, Game::ZoneKind::PvP));
  }

  TEST_METHOD(ANewcomerNeitherHurtsNorIsHurtByAnotherPlayer)
  {
    const Game::Combatant veteran{Game::PLAYER_FACTION, Player(1)};
    const Game::Combatant otherFaction{Game::ENEMY_FACTION, Player(3)};
    const Game::Combatant drone{Game::ENEMY_FACTION, Game::NO_PLAYER};
    Game::Combatant newcomer{Game::PLAYER_FACTION, Player(2)};
    newcomer.newcomer = true;
    Game::Combatant otherNewcomer{Game::PLAYER_FACTION, Player(4)};
    otherNewcomer.newcomer = true;
    for (const Game::ZoneKind zone : {Game::ZoneKind::PvE, Game::ZoneKind::PvP})
    {
      // Another player, whoever is the newcomer and whatever their side.
      Assert::IsFalse(Game::CanDamage(veteran, newcomer, zone));
      Assert::IsFalse(Game::CanDamage(newcomer, veteran, zone));
      Assert::IsFalse(Game::CanDamage(otherFaction, newcomer, zone));
      Assert::IsFalse(Game::CanDamage(newcomer, otherFaction, zone));
      Assert::IsFalse(Game::CanDamage(newcomer, otherNewcomer, zone));
      // The drones are what the tutorial is about: they fight a newcomer as they fight anyone.
      Assert::IsTrue(Game::CanDamage(drone, newcomer, zone));
      Assert::IsTrue(Game::CanDamage(newcomer, drone, zone));
    }
    Assert::IsTrue(Game::CanDamage(veteran, otherFaction, Game::ZoneKind::PvP)); // without a newcomer, PvP as ever
  }

  TEST_METHOD(TheShieldTakesBlowsBeforeTheHull)
  {
    Game::Durability durability(Game::FRIGATE_HULL, Game::FRIGATE_SHIELD);
    Assert::AreEqual(std::uint8_t{100}, durability.ShieldPercent());
    for (int hit = 0; hit < 4; ++hit)
    {
      Assert::IsTrue(durability.TakeDamage(Game::LASER_DAMAGE) == Game::HitKind::Shield);
    }
    Assert::AreEqual(0.0f, durability.Shield());
    Assert::AreEqual(Game::FRIGATE_HULL, durability.Hull());
    Assert::IsTrue(durability.TakeDamage(Game::LASER_DAMAGE) == Game::HitKind::Hull);
    Assert::AreEqual(std::uint8_t{90}, durability.HullPercent());
  }

  TEST_METHOD(ABlowTheShieldCannotHoldGoesThroughToTheHull)
  {
    Game::Durability durability(100.0f, 40.0f);
    Assert::IsTrue(durability.TakeDamage(48.0f) == Game::HitKind::Hull); // a full-speed ram: the shield and 8 hull
    Assert::AreEqual(0.0f, durability.Shield());
    Assert::AreEqual(92.0f, durability.Hull());
  }

  TEST_METHOD(AShipWithNoHullLeftIsDestroyed)
  {
    Game::Durability durability(Game::DRONE_HULL, Game::DRONE_SHIELD);
    Assert::AreEqual(std::uint8_t{0}, durability.ShieldPercent()); // a drone has none
    for (int hit = 0; hit < 5; ++hit)
    {
      Assert::IsTrue(durability.TakeDamage(Game::LASER_DAMAGE) == Game::HitKind::Hull);
      Assert::IsFalse(durability.IsDestroyed());
    }
    durability.TakeDamage(Game::LASER_DAMAGE);
    Assert::IsTrue(durability.IsDestroyed());
    Assert::AreEqual(std::uint8_t{0}, durability.HullPercent());
  }

  TEST_METHOD(ALivingShipNeverReadsAsZeroPercent)
  {
    Game::Durability durability(100.0f, 0.0f);
    durability.TakeDamage(99.5f);
    Assert::IsFalse(durability.IsDestroyed());
    Assert::AreEqual(std::uint8_t{1}, durability.HullPercent());
  }

  TEST_METHOD(TheShieldRechargesOnlyAfterTheDelay)
  {
    Game::Durability durability(Game::FRIGATE_HULL, Game::FRIGATE_SHIELD);
    durability.TakeDamage(Game::FRIGATE_SHIELD);
    for (int tick = 0; tick < Game::SHIELD_RECHARGE_DELAY_TICKS; ++tick)
    {
      durability.Tick(Game::SHIELD_RECHARGE_PER_SECOND);
    }
    Assert::AreEqual(0.0f, durability.Shield());

    // Then at its rate: two seconds from empty to full, and no further.
    for (int tick = 0; tick < 60; ++tick)
    {
      durability.Tick(Game::SHIELD_RECHARGE_PER_SECOND);
    }
    Assert::AreEqual(Game::SHIELD_RECHARGE_PER_SECOND, durability.Shield(), 0.01f);
    for (int tick = 0; tick < 120; ++tick)
    {
      durability.Tick(Game::SHIELD_RECHARGE_PER_SECOND);
    }
    Assert::AreEqual(Game::FRIGATE_SHIELD, durability.Shield());

    // A blow restarts the delay.
    durability.TakeDamage(Game::LASER_DAMAGE);
    durability.Tick(Game::SHIELD_RECHARGE_PER_SECOND);
    Assert::AreEqual(Game::FRIGATE_SHIELD - Game::LASER_DAMAGE, durability.Shield());
  }

  TEST_METHOD(TheHullNeverRecharges)
  {
    Game::Durability durability(Game::FRIGATE_HULL, Game::FRIGATE_SHIELD);
    durability.TakeDamage(60.0f);
    for (int tick = 0; tick < 1000; ++tick)
    {
      durability.Tick(Game::SHIELD_RECHARGE_PER_SECOND);
    }
    Assert::AreEqual(80.0f, durability.Hull());
    Assert::AreEqual(Game::FRIGATE_SHIELD, durability.Shield());
  }
};

} // namespace GameLogicTests
