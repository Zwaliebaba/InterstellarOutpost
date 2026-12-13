#include "pch.h"

#include "AsteroidBelt.h"
#include "FlightTuning.h"
#include "MiningTuning.h"
#include "RockBlocking.h"
#include "ShipFlight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

constexpr Neuron::Direction ALONG_X = Neuron::Direction::D49; // +x, the way the MVP belt drifts

/// How far _square is from the circle of _radiusTiles round _centerWorld: negative when they overlap.
[[nodiscard]] float GapTiles(const Neuron::WorldRect& _square, Neuron::WorldVector _centerWorld, float _radiusTiles)
{
  const float nearestX = std::clamp(_centerWorld.x, _square.minX, _square.maxX);
  const float nearestY = std::clamp(_centerWorld.y, _square.minY, _square.maxY);
  return Neuron::Length({nearestX - _centerWorld.x, nearestY - _centerWorld.y}) - _radiusTiles;
}

/// A Large rock that entered at _entryWorld on tick 0.
[[nodiscard]] Game::Rock LargeRockAt(Neuron::WorldVector _entryWorld)
{
  return {1u, Game::RockSize::Large, Game::ROCK_ORE_LARGE, 0u, _entryWorld};
}

} // namespace

TEST_CLASS(RockBlockingTests)
{
public:
  TEST_METHOD(AShipFlyingAtARockStopsAtItsEdge)
  {
    // Head on along x at a rock that has not yet drifted: the ship stops with its face on the circle, and its set speed goes.
    const std::array<Game::Rock, 1> rocks = {LargeRockAt({40.0f, 10.0f})};
    Game::ShipFlight ship({30.0f, 10.0f}, ALONG_X);
    for (int tick = 0; tick < 10 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, {rocks, 0u});
      Assert::IsTrue(GapTiles(ship.BoundsWorld(), {40.0f, 10.0f}, Game::ROCK_RADIUS_LARGE_TILES) > -1.0e-3f);
    }
    Assert::AreEqual(40.0f - Game::ROCK_RADIUS_LARGE_TILES - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::AreEqual(10.0f, ship.PositionWorld().y);
  }

  TEST_METHOD(AShipStopsWhereItsCornerMeetsTheCircle)
  {
    // Off the middle by more than its half side, the ship's corner meets the circle first, further along than the face would.
    const float offsetTiles = Game::SHIP_HALF_EXTENT_TILES + 0.6f;
    const std::array<Game::Rock, 1> rocks = {LargeRockAt({40.0f, 10.0f})};
    Game::ShipFlight ship({30.0f, 10.0f + offsetTiles}, ALONG_X);
    for (int tick = 0; tick < 10 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, {rocks, 0u});
    }
    const float halfChordTiles = std::sqrt(Game::ROCK_RADIUS_LARGE_TILES * Game::ROCK_RADIUS_LARGE_TILES - 0.6f * 0.6f);
    Assert::AreEqual(40.0f - halfChordTiles - Game::SHIP_HALF_EXTENT_TILES, ship.PositionWorld().x, 1.0e-3f);
    Assert::AreEqual(0.0f, GapTiles(ship.BoundsWorld(), {40.0f, 10.0f}, Game::ROCK_RADIUS_LARGE_TILES), 1.0e-3f);
  }

  TEST_METHOD(AShipAtAnAngleSlidesRoundARock)
  {
    // SSE is mostly +x with some +y: blocked on x by the circle, it keeps moving on y, round the rock and past it.
    const Neuron::WorldVector centerWorld{40.0f, 10.0f};
    const std::array<Game::Rock, 1> rocks = {LargeRockAt(centerWorld)};
    Game::ShipFlight ship({36.0f, 9.8f}, Neuron::Direction::D53);
    bool blocked = false;
    for (int tick = 0; tick < 5 * Game::TICKS_PER_SECOND; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, {rocks, 0u});
      Assert::IsTrue(GapTiles(ship.BoundsWorld(), centerWorld, Game::ROCK_RADIUS_LARGE_TILES) > -1.0e-3f);
      blocked = blocked || ship.VelocityTilesPerSecond().x == 0.0f;
    }
    Assert::IsTrue(blocked);                           // it met the rock
    Assert::IsTrue(ship.SpeedTilesPerSecond() > 0.0f); // and was never stopped by it
    Assert::IsTrue(ship.PositionWorld().x > centerWorld.x + Game::ROCK_RADIUS_LARGE_TILES);
  }

  TEST_METHOD(ARockDriftingIntoAShipPushesItAlongTheDrift)
  {
    // A ship at rest just downstream of a rock: the rock drifts into it and carries it along, touching, at the drift's speed.
    const Neuron::WorldVector entryWorld{40.0f, 10.0f};
    const std::array<Game::Rock, 1> rocks = {LargeRockAt(entryWorld)};
    const Neuron::WorldVector startWorld{entryWorld.x + Game::ROCK_RADIUS_LARGE_TILES + Game::SHIP_HALF_EXTENT_TILES + 0.01f, 10.3f};
    Game::ShipFlight ship(startWorld, Neuron::Direction::D25);
    const std::uint32_t ticks = 20 * Game::TICKS_PER_SECOND;
    for (std::uint32_t tick = 1; tick <= ticks; ++tick)
    {
      ship.Step(Game::ThrottleInput::Hold, Game::TurnInput::None, {}, {rocks, tick});
      Assert::IsTrue(GapTiles(ship.BoundsWorld(), Game::RockPositionWorld(rocks[0], tick), Game::ROCK_RADIUS_LARGE_TILES) > -1.0e-3f);
    }
    // 20 s of drift is 2 tiles, less the gap it closed first.
    Assert::AreEqual(startWorld.x + 2.0f - 0.01f, ship.PositionWorld().x, 1.0e-2f);
    Assert::AreEqual(startWorld.y, ship.PositionWorld().y); // only along the drift
    Assert::AreEqual(0.0f, ship.SpeedTilesPerSecond());     // its speed and course are its own
    Assert::IsTrue(ship.Facing() == Neuron::Direction::D25);
  }

  TEST_METHOD(AShipMovingAwayFasterThanTheDriftIsNotPushed)
  {
    const std::array<Game::Rock, 1> rocks = {LargeRockAt({40.0f, 10.0f})};
    const Neuron::WorldVector startWorld{40.0f + Game::ROCK_RADIUS_LARGE_TILES + Game::SHIP_HALF_EXTENT_TILES + 0.01f, 10.0f};
    Game::ShipFlight amongRocks(startWorld, ALONG_X);
    Game::ShipFlight inOpenSpace(startWorld, ALONG_X);
    for (std::uint32_t tick = 1; tick <= 120u; ++tick)
    {
      amongRocks.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, {rocks, tick});
      inOpenSpace.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {});
      Assert::AreEqual(inOpenSpace.PositionWorld().x, amongRocks.PositionWorld().x);
      Assert::AreEqual(inOpenSpace.PositionWorld().y, amongRocks.PositionWorld().y);
    }
  }

  TEST_METHOD(AShipUpstreamOfARockIsNotPushedAndFollowsItDown)
  {
    // Behind the rock, against its back: the rock drifts away, and the ship, flying at it, closes the gap and stops again.
    const Neuron::WorldVector entryWorld{40.0f, 10.0f};
    const std::array<Game::Rock, 1> rocks = {LargeRockAt(entryWorld)};
    Game::ShipFlight ship({35.0f, 10.0f}, ALONG_X);
    for (std::uint32_t tick = 1; tick <= 600u; ++tick)
    {
      ship.Step(Game::ThrottleInput::Raise, Game::TurnInput::None, {}, {rocks, tick});
      Assert::IsTrue(GapTiles(ship.BoundsWorld(), Game::RockPositionWorld(rocks[0], tick), Game::ROCK_RADIUS_LARGE_TILES) > -1.0e-3f);
    }
    Assert::IsTrue(ship.PositionWorld().x < Game::RockPositionWorld(rocks[0], 600u).x);
  }

  TEST_METHOD(APushIsMeasuredToTheRoundedCorner)
  {
    // A square overlapping a circle at its corner is pushed along x until its corner is on the circle, not its face.
    const Neuron::WorldRect square{0.0f, 0.0f, 1.0f, 1.0f};
    const Neuron::WorldVector centerWorld{0.5f, 1.8f}; // below the square's bottom face, in its middle
    const float pushTiles = Game::PushOutTiles(square, centerWorld, 1.0f, {1.0f, 0.0f});
    // Clear when the square's left edge is past the circle's chord at y = 1: x >= 0.5 + sqrt(1 - 0.8^2) = 1.1.
    Assert::AreEqual(1.1f, pushTiles, 1.0e-4f);
    Assert::AreEqual(0.0f, Game::PushOutTiles(square, {3.0f, 0.5f}, 1.0f, {1.0f, 0.0f})); // not overlapping: no push
    const Neuron::WorldRect pushed{square.minX + pushTiles, square.minY, square.maxX + pushTiles, square.maxY};
    Assert::IsFalse(Game::SquareOverlapsCircle(pushed, centerWorld, 1.0f));
  }

  TEST_METHOD(ACircleAlongAnAxisIsItsChordAtTheNearestLine)
  {
    const Neuron::WorldRect ship{0.0f, 1.0f, 1.0f, 2.0f}; // its nearest line to a center at y = 0 is y = 1
    const Neuron::WorldRect alongX = Game::CircleAsRectAlongAxis(ship, {5.0f, 0.0f}, 2.0f, true);
    Assert::AreEqual(5.0f - std::sqrt(3.0f), alongX.minX, 1.0e-6f);
    Assert::AreEqual(5.0f + std::sqrt(3.0f), alongX.maxX, 1.0e-6f);
    Assert::AreEqual(-2.0f, alongX.minY);
    Assert::AreEqual(2.0f, alongX.maxY);
  }

  TEST_METHOD(AShotStopsAtARocksEdge)
  {
    const std::array<Game::Rock, 1> rocks = {LargeRockAt({10.0f, 0.0f})};
    const Game::RockScene scene{rocks, 0u};
    const std::optional<float> entry = Game::FirstRockEntry({0.0f, 0.0f}, {20.0f, 0.0f}, scene);
    Assert::IsTrue(entry.has_value());
    Assert::AreEqual((10.0f - Game::ROCK_RADIUS_LARGE_TILES) / 20.0f, entry.value_or(-1.0f), 1.0e-6f);
    // A shot that stops short, one that grazes the circle, one that flies away from it and one that starts inside.
    Assert::IsFalse(Game::FirstRockEntry({0.0f, 0.0f}, {5.0f, 0.0f}, scene).has_value());
    Assert::IsFalse(Game::FirstRockEntry({0.0f, Game::ROCK_RADIUS_LARGE_TILES}, {20.0f, Game::ROCK_RADIUS_LARGE_TILES}, scene).has_value());
    Assert::IsFalse(Game::FirstRockEntry({12.0f, 0.0f}, {20.0f, 0.0f}, scene).has_value());
    Assert::AreEqual(0.0f, Game::FirstRockEntry({10.5f, 0.0f}, {20.0f, 0.0f}, scene).value_or(-1.0f));
    // And the rock is where its drift has taken it on the scene's tick: 10 s on, a tile further.
    const std::optional<float> later = Game::FirstRockEntry({0.0f, 0.0f}, {20.0f, 0.0f}, {rocks, 600u});
    Assert::AreEqual((11.0f - Game::ROCK_RADIUS_LARGE_TILES) / 20.0f, later.value_or(-1.0f), 1.0e-4f);
  }
};

} // namespace GameCommonTests
