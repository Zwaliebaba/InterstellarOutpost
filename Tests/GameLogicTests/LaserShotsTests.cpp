#include "pch.h"

#include "AsteroidBelt.h"
#include "FlightTuning.h"
#include "LaserShots.h"
#include "MiningTuning.h"
#include "PlayerId.h"
#include "ShipFlight.h"

#include <array>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

constexpr float SHOT_STEP_TILES = Game::LASER_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS;

/// The id of test player _number: _number in its first byte, the rest zero.
[[nodiscard]] constexpr Game::PlayerId Player(std::uint8_t _number)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  bytes[0] = static_cast<std::byte>(_number);
  return Game::PlayerId::FromBytes(bytes);
}

constexpr Game::Combatant PLAYER{Game::PLAYER_FACTION, Player(1)};
constexpr Game::Combatant ALLY{Game::PLAYER_FACTION, Player(2)};
constexpr Game::Combatant DRONE{Game::ENEMY_FACTION, Game::NO_PLAYER};
constexpr Game::EntityId SHOOTER_ID = 1;
constexpr Neuron::Direction HEADING = Neuron::Direction::D41;

/// A ship's square, _tiles along HEADING from the origin.
[[nodiscard]] Game::ShotTarget TargetAhead(Game::EntityId _id, Game::Combatant _combatant, float _tiles)
{
  return {_id, _combatant, Game::ShipBoundsWorld(Neuron::DirectionVector(HEADING) * _tiles)};
}

/// Fires from the origin along HEADING at _ships and steps until the shot ends; the one ShotEnded.
[[nodiscard]] Game::ShotEnded FireUntilEnded(std::span<const Game::ShotTarget> _ships,
                                             std::span<const Neuron::WorldRect> _stationsWorld = {})
{
  Game::LaserShots shots;
  const Game::ShotScene scene{_stationsWorld, _ships, Game::ZoneKind::PvE};
  shots.Fire({0.0f, 0.0f}, HEADING, scene, SHOOTER_ID, PLAYER);
  for (int tick = 0; shots.Ended().empty() && tick < Game::LASER_LIFETIME_TICKS; ++tick)
  {
    shots.Step(scene);
  }
  Assert::AreEqual(std::size_t{1}, shots.Ended().size());
  return shots.Ended()[0];
}

} // namespace

TEST_CLASS(LaserShotsTests)
{
public:
  TEST_METHOD(AShotStartsAtTheMuzzleAndFliesStraight)
  {
    Game::LaserShots shots;
    shots.Fire({10.0f, 10.0f}, Neuron::Direction::D49, {});
    Assert::AreEqual(std::size_t{1}, shots.Shots().size());
    Assert::AreEqual(10.0f + Game::LASER_MUZZLE_TILES, shots.Shots()[0].positionWorld.x, 1.0e-5f);

    for (int tick = 0; tick < 10; ++tick)
    {
      shots.Step({});
    }
    const Game::ShotState& shot = shots.Shots()[0];
    Assert::AreEqual(10.0f + Game::LASER_MUZZLE_TILES + 10.0f * SHOT_STEP_TILES, shot.positionWorld.x, 1.0e-4f);
    Assert::AreEqual(10.0f, shot.positionWorld.y);
    Assert::IsTrue(shots.Ended().empty());
  }

  TEST_METHOD(ShotsGetUniqueIdsAndEndAfterTheirLifetime)
  {
    Game::LaserShots shots;
    shots.Fire({2.0f, 2.0f}, Neuron::Direction::D1, {});
    shots.Fire({2.0f, 2.0f}, Neuron::Direction::D1, {});
    Assert::IsTrue(shots.Shots()[0].id != shots.Shots()[1].id);
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS - 1; ++tick)
    {
      shots.Step({});
    }
    Assert::AreEqual(std::size_t{2}, shots.Shots().size());
    shots.Step({});
    Assert::IsTrue(shots.Shots().empty());
    // Both are reported once, as running out of time rather than a hit.
    Assert::AreEqual(std::size_t{2}, shots.Ended().size());
    for (const Game::ShotEnded& ended : shots.Ended())
    {
      Assert::IsTrue(ended.reason == Game::ShotEndReason::Expired);
    }
    shots.Step({});
    Assert::IsTrue(shots.Ended().empty());
  }

  TEST_METHOD(AShotStopsOnAStationAndReportsOneHit)
  {
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{20.0f, 8.0f, 25.0f, 13.0f}};
    Game::LaserShots shots;
    shots.Fire({10.0f, 10.0f}, Neuron::Direction::D49, {station, {}});
    int hits = 0;
    Neuron::WorldVector hitWorld{};
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS; ++tick)
    {
      shots.Step({station, {}});
      for (const Game::ShotEnded& ended : shots.Ended())
      {
        Assert::IsTrue(ended.reason == Game::ShotEndReason::Station);
        hitWorld = ended.positionWorld;
        ++hits;
      }
      for (const Game::ShotState& shot : shots.Shots())
      {
        Assert::IsTrue(shot.positionWorld.x <= 20.0f); // never drawn inside
      }
    }
    Assert::AreEqual(1, hits);
    Assert::IsTrue(shots.Shots().empty());
    Assert::AreEqual(20.0f - Game::LASER_HIT_STANDOFF_TILES, hitWorld.x, 1.0e-4f);
    Assert::AreEqual(10.0f, hitWorld.y);
  }

  TEST_METHOD(AStationInsideTheMuzzleIsHitAtOnce)
  {
    const std::array<Neuron::WorldRect, 1> station = {Neuron::WorldRect{10.5f, 8.0f, 15.0f, 13.0f}};
    Game::LaserShots shots;
    shots.Fire({10.0f, 10.0f}, Neuron::Direction::D49, {station, {}});
    Assert::IsTrue(shots.Shots().empty());
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());
    Assert::IsTrue(shots.Ended()[0].reason == Game::ShotEndReason::Station);
    Assert::AreEqual(10.5f - Game::LASER_HIT_STANDOFF_TILES, shots.Ended()[0].positionWorld.x, 1.0e-4f);
  }

  TEST_METHOD(TheClientsLineMatchesTheServersSteps)
  {
    // ShotPositionWorld, which the client draws with, puts a shot where the server has stepped it, tick after tick.
    Game::LaserShots shots;
    const std::uint32_t id = shots.Fire({10.0f, 10.0f}, Neuron::Direction::D9, {});
    const Neuron::WorldVector muzzleWorld =
      Neuron::WorldVector{10.0f, 10.0f} + Neuron::DirectionVector(Neuron::Direction::D9) * Game::LASER_MUZZLE_TILES;
    const Game::ShotFired fired{1u, id, 1u, 1u, muzzleWorld, Neuron::Direction::D9};
    for (int tick = 1; tick < Game::LASER_LIFETIME_TICKS; ++tick)
    {
      shots.Step({});
      const Neuron::WorldVector expected = Game::ShotPositionWorld(fired, static_cast<float>(tick));
      Assert::AreEqual(expected.x, shots.Shots().at(0).positionWorld.x, 1.0e-3f);
      Assert::AreEqual(expected.y, shots.Shots().at(0).positionWorld.y, 1.0e-3f);
    }
  }

  TEST_METHOD(AShotFliesOnPastTheFieldUntilItsTimeRunsOut)
  {
    // Space has no edge: a shot fired near where the stations end keeps going for its whole lifetime.
    Game::LaserShots shots;
    shots.Fire({46.0f, 24.0f}, Neuron::Direction::D49, {});
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS - 1; ++tick)
    {
      shots.Step({});
      Assert::IsTrue(shots.Ended().empty());
    }
    Assert::AreEqual(std::size_t{1}, shots.Shots().size());
    Assert::IsTrue(shots.Shots()[0].positionWorld.x > static_cast<float>(Game::FIELD_SIZE_TILES));
  }
  TEST_METHOD(AShotStopsOnAShipItCanDamage)
  {
    const std::array<Game::ShotTarget, 1> ships = {TargetAhead(7, DRONE, 5.0f)};
    const Game::ShotEnded ended = FireUntilEnded(ships);
    Assert::IsTrue(ended.reason == Game::ShotEndReason::Hull); // the server decides whether the shield took it
    Assert::AreEqual(Game::EntityId{7}, ended.targetId);
    // Short of the ship's near face by the standoff, like a hit on a station.
    const float alongTiles = Neuron::Length(ended.positionWorld);
    Assert::IsTrue(alongTiles < 5.0f);
    Assert::IsTrue(alongTiles > 5.0f - 2.0f * Game::SHIP_HALF_EXTENT_TILES - 2.0f * Game::LASER_HIT_STANDOFF_TILES);
  }

  TEST_METHOD(AShotPassesThroughShipsItCannotDamage)
  {
    // An ally in the way, and the shooter's own square at the gun: the shot flies through both to the drone behind.
    const std::array<Game::ShotTarget, 3> ships = {TargetAhead(SHOOTER_ID, PLAYER, 0.0f), TargetAhead(8, ALLY, 3.0f),
                                                   TargetAhead(9, DRONE, 7.0f)};
    const Game::ShotEnded ended = FireUntilEnded(ships);
    Assert::AreEqual(Game::EntityId{9}, ended.targetId);
  }

  TEST_METHOD(AShotStopsOnWhicheverItEntersFirst)
  {
    const std::array<Game::ShotTarget, 2> ships = {TargetAhead(9, DRONE, 8.0f), TargetAhead(10, DRONE, 4.0f)};
    Assert::AreEqual(Game::EntityId{10}, FireUntilEnded(ships).targetId);

    // A station nearer than the ship takes the shot.
    const Neuron::WorldVector stationWorld = Neuron::DirectionVector(HEADING) * 3.0f;
    const std::array<Neuron::WorldRect, 1> station = {
      Neuron::WorldRect{stationWorld.x - 0.5f, stationWorld.y - 0.5f, stationWorld.x + 0.5f, stationWorld.y + 0.5f}};
    const Game::ShotEnded ended = FireUntilEnded(ships, station);
    Assert::IsTrue(ended.reason == Game::ShotEndReason::Station);
    Assert::AreEqual(Game::EntityId{0}, ended.targetId);
  }

  TEST_METHOD(AShipInsideTheMuzzleIsStruckAtOnce)
  {
    const std::array<Game::ShotTarget, 1> ships = {TargetAhead(7, DRONE, 0.9f)};
    Game::LaserShots shots;
    shots.Fire({0.0f, 0.0f}, HEADING, {{}, ships, Game::ZoneKind::PvE}, SHOOTER_ID, PLAYER);
    Assert::IsTrue(shots.Shots().empty());
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());
    Assert::AreEqual(Game::EntityId{7}, shots.Ended()[0].targetId);
  }

  TEST_METHOD(AShotPassesThroughAShipInASafeZoneAndFromAShooterWhoHasEnteredOne)
  {
    Game::Combatant safeDrone = DRONE;
    safeDrone.inSafeZone = true;
    const std::array<Game::ShotTarget, 1> safeShips = {TargetAhead(7, safeDrone, 5.0f)};
    // The target is in a zone: the shot flies through it and runs out.
    Assert::IsTrue(FireUntilEnded(safeShips).reason == Game::ShotEndReason::Expired);

    // The shooter fires from outside, and has flown into a zone by the time the shot reaches the drone: no damage. The
    // scene's copy of the shooter is what counts, and a shooter no longer in the scene keeps the standing it fired with.
    Game::LaserShots shots;
    const std::array<Game::ShotTarget, 1> openShips = {TargetAhead(7, DRONE, 5.0f)};
    shots.Fire({0.0f, 0.0f}, HEADING, {{}, openShips, Game::ZoneKind::PvP}, SHOOTER_ID, PLAYER);
    Game::Combatant safePlayer = PLAYER;
    safePlayer.inSafeZone = true;
    const std::array<Game::ShotTarget, 2> nowShips = {TargetAhead(7, DRONE, 5.0f), Game::ShotTarget{SHOOTER_ID, safePlayer, {}}};
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS; ++tick)
    {
      shots.Step({{}, nowShips, Game::ZoneKind::PvP});
      Assert::IsTrue(shots.Ended().empty() || shots.Ended()[0].targetId == 0);
    }
    Assert::AreEqual(std::size_t{1}, shots.Ended().size()); // it ran out on the last tick, having struck nothing
    Assert::IsTrue(shots.Ended()[0].reason == Game::ShotEndReason::Expired);
  }

  TEST_METHOD(AShotStopsOnARockAndTheShipBehindItIsSafe)
  {
    // A Large rock 6 tiles ahead, entered this tick, and a drone just behind it.
    const std::array<Game::Rock, 1> rocks = {
      Game::Rock{1u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 0u, Neuron::DirectionVector(HEADING) * 6.0f}};
    const std::array<Game::ShotTarget, 1> ships = {TargetAhead(7, DRONE, 8.0f)};
    Game::LaserShots shots;
    // The scene's tick stays 0 so the rock stands still: where it is on each tick is RockPositionWorld's business.
    const Game::ShotScene scene{{}, ships, Game::ZoneKind::PvE, {rocks, 0u}};
    shots.Fire({0.0f, 0.0f}, HEADING, scene, SHOOTER_ID, PLAYER);
    for (int tick = 0; shots.Ended().empty() && tick < Game::LASER_LIFETIME_TICKS; ++tick)
    {
      shots.Step(scene);
    }
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());
    const Game::ShotEnded& ended = shots.Ended()[0];
    Assert::IsTrue(ended.reason == Game::ShotEndReason::Rock);
    Assert::AreEqual(Game::EntityId{0}, ended.targetId); // rocks take no damage, and the drone was never reached
    const float endTiles = Neuron::Length(ended.positionWorld);
    Assert::AreEqual(6.0f - Game::ROCK_RADIUS_LARGE_TILES - Game::LASER_HIT_STANDOFF_TILES, endTiles, 1.0e-3f);

    // A drone in front of the rock is struck instead.
    const std::array<Game::ShotTarget, 1> inFront = {TargetAhead(7, DRONE, 3.0f)};
    Game::LaserShots second;
    const Game::ShotScene frontScene{{}, inFront, Game::ZoneKind::PvE, {rocks, 0u}};
    second.Fire({0.0f, 0.0f}, HEADING, frontScene, SHOOTER_ID, PLAYER);
    for (int tick = 0; second.Ended().empty() && tick < Game::LASER_LIFETIME_TICKS; ++tick)
    {
      second.Step(frontScene);
    }
    Assert::AreEqual(Game::EntityId{7}, second.Ended().at(0).targetId);
  }
};

} // namespace GameLogicTests
