#include "pch.h"

#include "HullBox.h"
#include "SegmentSweep.h"
#include "ShipFlight.h"

#include <algorithm>
#include <array>
#include <utility>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

namespace
{

constexpr std::array<Game::ShipClass, 3> CLASSES = {Game::ShipClass::Frigate, Game::ShipClass::Destroyer, Game::ShipClass::Miner};

/// A compass wind that lies along a world axis (D1, +Y), one that lies between them (D9), and an in-between facing (D3).
constexpr std::array<Neuron::Direction, 4> FACINGS = {Neuron::Direction::D1, Neuron::Direction::D9, Neuron::Direction::D3,
                                                      Neuron::Direction::D44};

constexpr Neuron::WorldVector SHIP_WORLD{20.0f, 30.0f};

[[nodiscard]] float Dot(Neuron::WorldVector _a, Neuron::WorldVector _b)
{
  return _a.x * _b.x + _a.y * _b.y;
}

} // namespace

TEST_CLASS(HullBoxTests)
{
public:
  TEST_METHOD(EachClassHasTheBoxMeasuredFromItsArt)
  {
    Assert::AreEqual(1.11f, Game::ShipHullBox(Game::ShipClass::Frigate).backTiles);
    Assert::AreEqual(1.23f, Game::ShipHullBox(Game::ShipClass::Destroyer).frontTiles);
    Assert::AreEqual(0.40f, Game::ShipHullBox(Game::ShipClass::Miner).halfWidthTiles);
    // Every hull reaches past the collision square it flies with, along its length.
    for (const Game::ShipClass shipClass : CLASSES)
    {
      const Game::HullBox box = Game::ShipHullBox(shipClass);
      Assert::IsTrue(box.backTiles + box.frontTiles > 2.0f * Game::ShipHalfExtentTiles(shipClass));
    }
  }

  TEST_METHOD(EveryFacingsAxisIsAUnitVector)
  {
    // The box's frame is DirectionVector and its perpendicular, used as they are: they must not stretch it.
    for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
    {
      Assert::AreEqual(1.0f, Neuron::Length(Neuron::DirectionVector(Neuron::DirectionFromIndex(index))), 1.0e-6f);
    }
  }

  TEST_METHOD(AShotFromBehindEntersAtTheBackFace)
  {
    for (const Game::ShipClass shipClass : CLASSES)
    {
      const Game::HullBox box = Game::ShipHullBox(shipClass);
      for (const Neuron::Direction facing : FACINGS)
      {
        // Ten tiles along the ship's own axis, from five behind its centre to five ahead.
        const Neuron::WorldVector axis = Neuron::DirectionVector(facing);
        const Neuron::WorldVector fromWorld = SHIP_WORLD - axis * 5.0f;
        const std::optional<float> entry = Game::FirstHullEntry(fromWorld, SHIP_WORLD + axis * 5.0f, {SHIP_WORLD, facing}, box);
        Assert::IsTrue(entry.has_value());
        Assert::AreEqual((5.0f - box.backTiles) / 10.0f, entry.value_or(-1.0f), 1.0e-5f);

        // From ahead, at the front face.
        const std::optional<float> fromAhead = Game::FirstHullEntry(SHIP_WORLD + axis * 5.0f, fromWorld, {SHIP_WORLD, facing}, box);
        Assert::AreEqual((5.0f - box.frontTiles) / 10.0f, fromAhead.value_or(-1.0f), 1.0e-5f);
      }
    }
  }

  TEST_METHOD(AShotAlongASideOnHullHitsBeyondTheSquareAndOneBesideItMisses)
  {
    // A Destroyer facing D17, world -X, so its hull lies along X; shots fly across it, along +Y.
    const Game::HullBox box = Game::ShipHullBox(Game::ShipClass::Destroyer);
    const Game::HullPose pose{SHIP_WORLD, Neuron::Direction::D17};
    const Neuron::WorldRect squareWorld = Game::ShipBoundsWorld(SHIP_WORLD, Game::ShipHalfExtentTiles(Game::ShipClass::Destroyer));
    const auto across = [&](float _offsetXTiles)
    {
      return std::pair{Neuron::WorldVector{SHIP_WORLD.x + _offsetXTiles, SHIP_WORLD.y - 5.0f},
                       Neuron::WorldVector{SHIP_WORLD.x + _offsetXTiles, SHIP_WORLD.y + 5.0f}};
    };

    // Through the stern, a tile behind the centre: past the square's side, inside the hull.
    const auto [sternFrom, sternTo] = across(1.0f);
    Assert::IsFalse(Game::FirstEntry(sternFrom, sternTo, std::span(&squareWorld, 1)).has_value());
    const std::optional<float> sternEntry = Game::FirstHullEntry(sternFrom, sternTo, pose, box);
    Assert::AreEqual((5.0f - box.halfWidthTiles) / 10.0f, sternEntry.value_or(-1.0f), 1.0e-5f);

    // Past the stern: both miss.
    const auto [pastFrom, pastTo] = across(box.backTiles + 0.05f);
    Assert::IsFalse(Game::FirstEntry(pastFrom, pastTo, std::span(&squareWorld, 1)).has_value());
    Assert::IsFalse(Game::FirstHullEntry(pastFrom, pastTo, pose, box).has_value());

    // Along the hull, just beside its flank: the old square misses it too.
    const Neuron::WorldVector besideFrom{SHIP_WORLD.x - 5.0f, SHIP_WORLD.y + 0.6f};
    const Neuron::WorldVector besideTo{SHIP_WORLD.x + 5.0f, SHIP_WORLD.y + 0.6f};
    Assert::IsFalse(Game::FirstEntry(besideFrom, besideTo, std::span(&squareWorld, 1)).has_value());
    Assert::IsFalse(Game::FirstHullEntry(besideFrom, besideTo, pose, box).has_value());
  }

  TEST_METHOD(AGrazeDoesNotEnterAndAStartInsideEntersAtOnce)
  {
    // A box facing D1, world +Y, so that its faces lie exactly on x = 19.5 and 20.5 and on y = 29 and 31.
    const Game::HullBox box{1.0f, 1.0f, 0.5f};
    const Game::HullPose pose{SHIP_WORLD, Neuron::Direction::D1};
    Assert::IsFalse(Game::FirstHullEntry({20.5f, 20.0f}, {20.5f, 40.0f}, pose, box).has_value()); // along a flank
    Assert::IsFalse(Game::FirstHullEntry({10.0f, 31.0f}, {30.0f, 31.0f}, pose, box).has_value()); // along the front
    Assert::IsFalse(Game::FirstHullEntry({21.5f, 30.0f}, {19.5f, 32.0f}, pose, box).has_value()); // through a corner only
    Assert::AreEqual(0.0f, Game::FirstHullEntry(SHIP_WORLD, {40.0f, 30.0f}, pose, box).value_or(-1.0f));
    Assert::AreEqual(0.0f, Game::FirstHullEntry({20.2f, 30.8f}, {20.2f, 30.9f}, pose, box).value_or(-1.0f)); // all inside
  }

  TEST_METHOD(TheCornersGoRoundTheBoxAndItsBoundsHoldThem)
  {
    for (const Game::ShipClass shipClass : CLASSES)
    {
      const Game::HullBox box = Game::ShipHullBox(shipClass);
      for (const Neuron::Direction facing : FACINGS)
      {
        const Game::HullPose pose{SHIP_WORLD, facing};
        const std::array<Neuron::WorldVector, 4> cornersWorld = Game::HullCornersWorld(pose, box);
        const Neuron::WorldVector axis = Neuron::DirectionVector(facing);
        // Back left, front left, front right, back right: the sides alternate between the length and the width.
        Assert::AreEqual(box.backTiles + box.frontTiles, Neuron::Length(cornersWorld[1] - cornersWorld[0]), 1.0e-5f);
        Assert::AreEqual(2.0f * box.halfWidthTiles, Neuron::Length(cornersWorld[2] - cornersWorld[1]), 1.0e-5f);
        Assert::AreEqual(box.backTiles + box.frontTiles, Neuron::Length(cornersWorld[3] - cornersWorld[2]), 1.0e-5f);
        Assert::AreEqual(2.0f * box.halfWidthTiles, Neuron::Length(cornersWorld[0] - cornersWorld[3]), 1.0e-5f);
        Assert::AreEqual(-box.backTiles, Dot(cornersWorld[0] - SHIP_WORLD, axis), 1.0e-5f);
        Assert::AreEqual(box.frontTiles, Dot(cornersWorld[1] - SHIP_WORLD, axis), 1.0e-5f);

        const Neuron::WorldRect boundsWorld = Game::HullBoundsWorld(pose, box);
        for (const Neuron::WorldVector& cornerWorld : cornersWorld)
        {
          Assert::IsTrue(cornerWorld.x >= boundsWorld.minX && cornerWorld.x <= boundsWorld.maxX);
          Assert::IsTrue(cornerWorld.y >= boundsWorld.minY && cornerWorld.y <= boundsWorld.maxY);
        }
        // And no larger than it must be: each side of the bounds touches a corner.
        const auto touches = [&cornersWorld](auto _side)
        { return std::ranges::any_of(cornersWorld, [&_side](const Neuron::WorldVector& _corner) { return _side(_corner); }); };
        Assert::IsTrue(touches([&](Neuron::WorldVector _corner) { return _corner.x == boundsWorld.minX; }));
        Assert::IsTrue(touches([&](Neuron::WorldVector _corner) { return _corner.x == boundsWorld.maxX; }));
        Assert::IsTrue(touches([&](Neuron::WorldVector _corner) { return _corner.y == boundsWorld.minY; }));
        Assert::IsTrue(touches([&](Neuron::WorldVector _corner) { return _corner.y == boundsWorld.maxY; }));
      }
    }
  }
};

} // namespace GameCommonTests
