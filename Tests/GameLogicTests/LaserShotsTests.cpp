#include "pch.h"

#include "AsteroidBelt.h"
#include "CombatTuning.h"
#include "FlightTuning.h"
#include "HullBox.h"
#include "LaserShots.h"
#include "MiningTuning.h"
#include "PlayerId.h"
#include "PoseHistory.h"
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

/// A hull box as large as a ship's collision square, and facing D1 so that it is that square: these tests are about what a shot
/// strikes, not the shape it strikes (HullBoxTests).
constexpr Game::HullBox SQUARE_HULL{Game::SHIP_HALF_EXTENT_TILES, Game::SHIP_HALF_EXTENT_TILES, Game::SHIP_HALF_EXTENT_TILES};

/// A ship's square, _tiles along HEADING from the origin.
[[nodiscard]] Game::ShotTarget TargetAhead(Game::EntityId _id, Game::Combatant _combatant, float _tiles)
{
  return {_id, _combatant, SQUARE_HULL, {Neuron::DirectionVector(HEADING) * _tiles, Neuron::Direction::D1}};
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

/// A drone flying straight at a steady speed: where it stands at the end of each tick.
struct MovingDrone
{
  Neuron::WorldVector at20World; // at the end of tick 20
  Neuron::WorldVector perTickWorld;
  Neuron::Direction facing = Neuron::Direction::D1;
  Game::Combatant combatant = DRONE;

  [[nodiscard]] Game::HullPose At(std::uint32_t _tick) const
  {
    return {at20World + perTickWorld * (static_cast<float>(_tick) - 20.0f), facing};
  }
};

/// A drone's speed at full throttle, in tiles a tick.
constexpr float DRONE_TILES_PER_TICK = Game::MAX_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS;

constexpr Game::EntityId DRONE_ID = 7;
constexpr std::uint32_t FIRE_TICK = 21;

/// How a shot at a MovingDrone ended, and the tick it ended in.
struct DroneShot
{
  Game::ShotEnded ended;
  std::uint32_t tick = 0;
};

/// Fires from the origin along _heading in tick FIRE_TICK, rewound _rewindTicks, at _drone, as the server runs it: the history
/// holds the drone at the end of every tick so far, and the scene has it where it stands now. Steps until the shot ends. With
/// _drone recorded under _recordedId, a drone the history does not know.
[[nodiscard]] DroneShot FireAtMovingDrone(const MovingDrone& _drone, Neuron::Direction _heading, int _rewindTicks,
                                          Game::EntityId _recordedId = DRONE_ID)
{
  Game::PoseHistory history;
  for (std::uint32_t tick = 1; tick < FIRE_TICK; ++tick)
  {
    const std::array<Game::ShipPose, 1> frame = {Game::ShipPose{_recordedId, _drone.At(tick)}};
    history.Record(tick, frame);
  }
  std::array<Game::ShotTarget, 1> ships = {
    Game::ShotTarget{DRONE_ID, _drone.combatant, Game::DESTROYER_HULL_BOX, _drone.At(FIRE_TICK - 1)}};
  Game::LaserShots shots;
  shots.Fire({0.0f, 0.0f}, _heading, {{}, ships, Game::ZoneKind::PvP, {}, &history, FIRE_TICK}, SHOOTER_ID, PLAYER, _rewindTicks);
  std::uint32_t tick = FIRE_TICK;
  while (shots.Ended().empty())
  {
    Assert::IsTrue(tick < FIRE_TICK + static_cast<std::uint32_t>(Game::LASER_LIFETIME_TICKS));
    const std::array<Game::ShipPose, 1> frame = {Game::ShipPose{_recordedId, _drone.At(tick)}};
    history.Record(tick, frame);
    ++tick;
    ships[0].pose = _drone.At(tick - 1);
    shots.Step({{}, ships, Game::ZoneKind::PvP, {}, &history, tick});
  }
  Assert::AreEqual(std::size_t{1}, shots.Ended().size());
  return {shots.Ended()[0], tick};
}

/// Where _shot's end puts the point it struck: LASER_HIT_STANDOFF_TILES further along its heading.
[[nodiscard]] Neuron::WorldVector ContactWorld(const DroneShot& _shot, Neuron::Direction _heading)
{
  return _shot.ended.positionWorld + Neuron::DirectionVector(_heading) * Game::LASER_HIT_STANDOFF_TILES;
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
    const std::array<Game::ShotTarget, 2> nowShips = {TargetAhead(7, DRONE, 5.0f), Game::ShotTarget{SHOOTER_ID, safePlayer, {}, {}}};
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

  TEST_METHOD(ARewoundShotStrikesTheHullWhereTheShooterSawIt)
  {
    // The owner's case: a drone flying straight away from the shooter, along the shot's line, at full speed.
    const MovingDrone drone{{6.0f, 0.0f}, {DRONE_TILES_PER_TICK, 0.0f}, Neuron::Direction::D49};
    constexpr Neuron::Direction LINE = Neuron::Direction::D49;

    // Fired from a view six ticks old: it strikes the back of the hull where the shooter's client drew it, the frame six
    // before the one the ships stand at now.
    const DroneShot rewound = FireAtMovingDrone(drone, LINE, 6);
    Assert::AreEqual(DRONE_ID, rewound.ended.targetId);
    Assert::IsTrue(rewound.ended.reason == Game::ShotEndReason::Hull);
    const Game::HullPose seen = drone.At(rewound.tick - 1 - 6);
    Assert::AreEqual(seen.positionWorld.x - Game::DESTROYER_HULL_BOX.backTiles, ContactWorld(rewound, LINE).x, 1.0e-4f);
    Assert::AreEqual(0.0f, ContactWorld(rewound, LINE).y, 1.0e-4f);

    // With no rewind, today's choice of where the drone stands: the frame before the tick, its back face, only the box's shape new.
    const DroneShot present = FireAtMovingDrone(drone, LINE, 0);
    Assert::AreEqual(DRONE_ID, present.ended.targetId);
    const Game::HullPose now = drone.At(present.tick - 1);
    Assert::AreEqual(now.positionWorld.x - Game::DESTROYER_HULL_BOX.backTiles, ContactWorld(present, LINE).x, 1.0e-4f);
    // Today's square would have stopped it 0.5 tiles behind the centre, inside the drawn hull.
    Assert::IsTrue(ContactWorld(present, LINE).x < now.positionWorld.x - Game::DESTROYER_HALF_EXTENT_TILES - 0.5f);
    // The drone the shooter saw was further back, so the rewound shot strikes sooner.
    Assert::IsTrue(rewound.ended.positionWorld.x < present.ended.positionWorld.x);
  }

  TEST_METHOD(AShotAimedWhereATargetWasDrawnStrikesItThereThoughItHasMovedOn)
  {
    // A drone crossing the line of fire side on, its stern just over the line when the shooter saw it, clear of it now.
    constexpr Neuron::Direction LINE = Neuron::Direction::D49;
    const MovingDrone drone{{3.0f, Game::DESTROYER_HULL_BOX.backTiles - 0.2f}, {0.0f, DRONE_TILES_PER_TICK}, Neuron::Direction::D1};

    const DroneShot rewound = FireAtMovingDrone(drone, LINE, 6);
    Assert::AreEqual(DRONE_ID, rewound.ended.targetId);
    Assert::AreEqual(27u, rewound.tick); // the shot reaches the drone's flank in tick 27, so it meets the drone of tick 20
    Assert::AreEqual(3.0f - Game::DESTROYER_HULL_BOX.halfWidthTiles, ContactWorld(rewound, LINE).x, 1.0e-4f);

    // Unrewound, the same shot finds the drone already past its line and flies on.
    const DroneShot present = FireAtMovingDrone(drone, LINE, 0);
    Assert::IsTrue(present.ended.reason == Game::ShotEndReason::Expired);
    Assert::AreEqual(Game::EntityId{0}, present.ended.targetId);
  }

  TEST_METHOD(ARewindIsHeldToTheCap)
  {
    const std::array<Game::ShotTarget, 0> noShips{};
    Game::LaserShots shots;
    shots.Fire({0.0f, 0.0f}, HEADING, {{}, noShips, Game::ZoneKind::PvP}, SHOOTER_ID, PLAYER, 1000);
    shots.Fire({0.0f, 0.0f}, HEADING, {{}, noShips, Game::ZoneKind::PvP}, SHOOTER_ID, PLAYER, -3);
    Assert::AreEqual(Game::REWIND_MAX_TICKS, shots.Shots().at(0).rewindTicks);
    Assert::AreEqual(0, shots.Shots().at(1).rewindTicks);
  }

  TEST_METHOD(ARewoundShotObeysTheZoneRuleAsItIsNowAndSkipsAShipWithNoPose)
  {
    // The crossing drone of the case above, struck where it was drawn: but it has since entered a safe zone, so no rewound shot
    // can touch it, wherever it stood.
    constexpr Neuron::Direction LINE = Neuron::Direction::D49;
    MovingDrone drone{{3.0f, Game::DESTROYER_HULL_BOX.backTiles - 0.2f}, {0.0f, DRONE_TILES_PER_TICK}, Neuron::Direction::D1};
    drone.combatant.inSafeZone = true;
    Assert::IsTrue(FireAtMovingDrone(drone, LINE, 6).ended.reason == Game::ShotEndReason::Expired);

    // A ship the history does not know has nowhere to be rewound to: a rewound shot passes it by.
    drone.combatant.inSafeZone = false;
    Assert::IsTrue(FireAtMovingDrone(drone, LINE, 6, DRONE_ID + 1).ended.reason == Game::ShotEndReason::Expired);
  }

  TEST_METHOD(ShotsInOneStepEachMeetTheShipsWhereTheirOwnRewindHasThem)
  {
    // Ship 7 stood across HEADING's line, 3 tiles out, until the end of tick 9, and has stood far off it since. In tick 11 a
    // shot rewound one tick meets it there; one fired beside it with no rewind does not, though both fly in the same calls.
    const Neuron::WorldVector onLineWorld = Neuron::DirectionVector(HEADING) * 3.0f;
    const Neuron::WorldVector offLineWorld = onLineWorld + Neuron::WorldVector{40.0f, -40.0f};
    Game::PoseHistory history;
    for (std::uint32_t tick = 1; tick <= 10; ++tick)
    {
      const std::array<Game::ShipPose, 1> frame = {
        Game::ShipPose{DRONE_ID, {tick <= 9 ? onLineWorld : offLineWorld, Neuron::Direction::D1}}};
      history.Record(tick, frame);
    }
    const std::array<Game::ShotTarget, 1> ships = {Game::ShotTarget{DRONE_ID, DRONE, SQUARE_HULL, {offLineWorld, Neuron::Direction::D1}}};
    const Game::ShotScene scene{{}, ships, Game::ZoneKind::PvP, {}, &history, 11};
    Game::LaserShots shots;
    const std::uint32_t presentId = shots.Fire({0.0f, 0.0f}, HEADING, scene, SHOOTER_ID, PLAYER, 0);
    const std::uint32_t rewoundId = shots.Fire({0.0f, 0.0f}, HEADING, scene, SHOOTER_ID, PLAYER, 1);
    const std::uint32_t againId = shots.Fire({0.0f, 0.0f}, HEADING, scene, SHOOTER_ID, PLAYER, 0);
    Assert::AreEqual(std::size_t{3}, shots.Shots().size());
    while (shots.Ended().empty())
    {
      shots.Step(scene);
    }
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());
    Assert::AreEqual(rewoundId, shots.Ended()[0].shotId);
    Assert::AreEqual(DRONE_ID, shots.Ended()[0].targetId);
    Assert::AreEqual(std::size_t{2}, shots.Shots().size());
    Assert::AreEqual(presentId, shots.Shots()[0].id);
    Assert::AreEqual(againId, shots.Shots()[1].id);

    // A Fire with another scene meets the ships of that scene, not of the one before.
    Game::LaserShots muzzle;
    const std::array<Game::ShotTarget, 1> atMuzzle = {Game::ShotTarget{
      DRONE_ID, DRONE, SQUARE_HULL, {Neuron::DirectionVector(HEADING) * (Game::LASER_MUZZLE_TILES * 0.75f), Neuron::Direction::D1}}};
    muzzle.Fire({0.0f, 0.0f}, HEADING, scene, SHOOTER_ID, PLAYER, 0);
    Assert::IsTrue(muzzle.Ended().empty());
    muzzle.Fire({0.0f, 0.0f}, HEADING, {{}, atMuzzle, Game::ZoneKind::PvP, {}, &history, 11}, SHOOTER_ID, PLAYER, 0);
    Assert::AreEqual(std::size_t{1}, muzzle.Ended().size());
    Assert::AreEqual(DRONE_ID, muzzle.Ended()[0].targetId);
  }

  TEST_METHOD(ShotsFiredWithOneSceneShareItsBoundsAndAnotherSceneStartsThemAgain)
  {
    // A ship far off HEADING's line, or inside the muzzle, where a shot fired along it strikes it at once. Bounds shared between
    // shots are for the ships and the tick they were worked out for: ships moved in place need Forget, another tick or
    // other ships start them again by themselves.
    const Game::HullPose farPose{Neuron::WorldVector{40.0f, -40.0f}, Neuron::Direction::D1};
    const Game::HullPose muzzlePose{Neuron::DirectionVector(HEADING) * (Game::LASER_MUZZLE_TILES * 0.75f), Neuron::Direction::D1};
    std::array<Game::ShotTarget, 1> ships = {Game::ShotTarget{DRONE_ID, DRONE, SQUARE_HULL, farPose}};
    const std::array<Game::ShotTarget, 1> others = {Game::ShotTarget{DRONE_ID, DRONE, SQUARE_HULL, muzzlePose}};
    Game::ShotBounds bounds;
    Game::LaserShots shots;
    const auto fire = [&](std::span<const Game::ShotTarget> _ships, std::uint32_t _tick)
    { shots.Fire({0.0f, 0.0f}, HEADING, {{}, _ships, Game::ZoneKind::PvP, {}, nullptr, _tick, &bounds}, SHOOTER_ID, PLAYER); };

    // Each time, the bounds kept are where the ship was far off the line, and it is now in the muzzle.
    fire(ships, 5);
    Assert::IsTrue(shots.Ended().empty());
    ships[0].pose = muzzlePose;
    fire(ships, 6); // another tick
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());

    ships[0].pose = farPose;
    bounds.Forget();
    fire(ships, 6);
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());
    ships[0].pose = muzzlePose;
    bounds.Forget(); // moved in place
    fire(ships, 6);
    Assert::AreEqual(std::size_t{2}, shots.Ended().size());

    ships[0].pose = farPose;
    bounds.Forget();
    fire(ships, 6);
    Assert::AreEqual(std::size_t{2}, shots.Ended().size());
    fire(others, 6); // other ships
    Assert::AreEqual(std::size_t{3}, shots.Ended().size());
  }
};

} // namespace GameLogicTests
