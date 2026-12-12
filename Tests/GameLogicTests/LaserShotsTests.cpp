#include "pch.h"

#include "FlightTuning.h"
#include "LaserShots.h"

#include <array>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

constexpr float SHOT_STEP_TILES = Game::LASER_SPEED_TILES_PER_SECOND * Game::TICK_SECONDS;

} // namespace

TEST_CLASS(LaserShotsTests)
{
public:
  TEST_METHOD(SegmentsEnterAtTheNearFace)
  {
    const std::array<Neuron::WorldRect, 2> boxes = {Neuron::WorldRect{4.0f, 0.0f, 6.0f, 2.0f}, Neuron::WorldRect{2.0f, 0.0f, 3.0f, 2.0f}};
    const std::optional<float> entry = Game::FirstEntry({0.0f, 1.0f}, {10.0f, 1.0f}, boxes);
    Assert::AreEqual(0.2f, entry.value_or(-1.0f), 1.0e-6f); // the nearer box, whatever order they are listed in

    Assert::IsFalse(Game::FirstEntry({0.0f, 1.0f}, {1.5f, 1.0f}, boxes).has_value());  // stops short
    Assert::IsFalse(Game::FirstEntry({0.0f, 3.0f}, {10.0f, 3.0f}, boxes).has_value()); // passes beside
    Assert::IsFalse(Game::FirstEntry({0.0f, 2.0f}, {10.0f, 2.0f}, boxes).has_value()); // only grazes a face
    Assert::IsTrue(Game::FirstEntry({0.0f, 3.0f}, {5.0f, -2.0f}, boxes).has_value());  // diagonally, through a corner
  }

  TEST_METHOD(AShotStartsAtTheMuzzleAndFliesStraight)
  {
    Game::LaserShots shots;
    shots.Fire({10.0f, 10.0f}, Neuron::Direction::D13, {});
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
    shots.Fire({10.0f, 10.0f}, Neuron::Direction::D13, station);
    int hits = 0;
    Neuron::WorldVector hitWorld{};
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS; ++tick)
    {
      shots.Step(station);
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
    shots.Fire({10.0f, 10.0f}, Neuron::Direction::D13, station);
    Assert::IsTrue(shots.Shots().empty());
    Assert::AreEqual(std::size_t{1}, shots.Ended().size());
    Assert::IsTrue(shots.Ended()[0].reason == Game::ShotEndReason::Station);
    Assert::AreEqual(10.5f - Game::LASER_HIT_STANDOFF_TILES, shots.Ended()[0].positionWorld.x, 1.0e-4f);
  }

  TEST_METHOD(TheClientsLineMatchesTheServersSteps)
  {
    // ShotPositionWorld, which the client draws with, puts a shot where the server has stepped it, tick after tick.
    Game::LaserShots shots;
    const std::uint32_t id = shots.Fire({10.0f, 10.0f}, Neuron::Direction::D3, {});
    const Neuron::WorldVector muzzleWorld =
      Neuron::WorldVector{10.0f, 10.0f} + Neuron::DirectionVector(Neuron::Direction::D3) * Game::LASER_MUZZLE_TILES;
    const Game::ShotFired fired{1u, id, 1u, 1u, muzzleWorld, Neuron::Direction::D3};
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
    shots.Fire({46.0f, 24.0f}, Neuron::Direction::D13, {});
    for (int tick = 0; tick < Game::LASER_LIFETIME_TICKS - 1; ++tick)
    {
      shots.Step({});
      Assert::IsTrue(shots.Ended().empty());
    }
    Assert::AreEqual(std::size_t{1}, shots.Shots().size());
    Assert::IsTrue(shots.Shots()[0].positionWorld.x > static_cast<float>(Game::FIELD_SIZE_TILES));
  }
};

} // namespace GameLogicTests
