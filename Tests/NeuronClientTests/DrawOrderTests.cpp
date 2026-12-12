#include "pch.h"

#include "DrawOrder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronClientTests
{

namespace
{

// A 5 x 5 station on tiles [10, 15) x [10, 15), with screen bounds big enough to overlap anything near it.
constexpr Neuron::WorldRect STATION_WORLD{10.0f, 10.0f, 15.0f, 15.0f};
constexpr Neuron::PixelRect LARGE_BOUNDS{-1000, -1000, 2000, 2000};

std::vector<std::size_t> Order(std::vector<Neuron::DrawOrderItem> _items)
{
  const Neuron::DrawOrder order = Neuron::ComputeDrawOrder(_items);
  Assert::AreEqual(0, static_cast<int>(order.cyclesBroken));
  return order.backToFront;
}

Neuron::WorldRect ShipAt(float _x, float _y)
{
  return {_x - 0.4f, _y - 0.4f, _x + 0.4f, _y + 0.4f};
}

} // namespace

TEST_CLASS(DrawOrderTests)
{
public:
  TEST_METHOD(ShipNorthOfTheStationIsDrawnFirst)
  {
    // North on screen is low x and low y: off the station's north-west and north-east faces.
    for (const Neuron::WorldRect ship : {ShipAt(12.0f, 9.5f), ShipAt(9.5f, 12.0f)})
    {
      const std::vector<std::size_t> order = Order({{STATION_WORLD, LARGE_BOUNDS, 1}, {ship, LARGE_BOUNDS, 0}});
      Assert::AreEqual(1, static_cast<int>(order[0]));
    }
  }

  TEST_METHOD(ShipAlongTheSouthFacesIsDrawnAfter)
  {
    // South-east face: x beyond the station. South-west face: y beyond it.
    for (const Neuron::WorldRect ship : {ShipAt(15.5f, 12.0f), ShipAt(12.0f, 15.5f)})
    {
      const std::vector<std::size_t> order = Order({{ship, LARGE_BOUNDS, 0}, {STATION_WORLD, LARGE_BOUNDS, 1}});
      Assert::AreEqual(0, static_cast<int>(order[1]));
    }
  }

  TEST_METHOD(DiagonalPairsAreLeftToTheKey)
  {
    // East of the station's east corner: maxX <= minX one way and maxY <= minY the other, so both orders hold.
    // The lower minX + minY goes first, whatever order the items arrive in.
    const Neuron::WorldRect ship = ShipAt(16.0f, 8.0f);
    const std::vector<std::size_t> order = Order({{ship, LARGE_BOUNDS, 0}, {STATION_WORLD, LARGE_BOUNDS, 1}});
    Assert::AreEqual(1, static_cast<int>(order[0]));
  }

  TEST_METHOD(TiesBreakByIdDeterministically)
  {
    const Neuron::WorldRect left{0.0f, 4.0f, 1.0f, 5.0f};
    const Neuron::WorldRect right{4.0f, 0.0f, 5.0f, 1.0f};
    const std::vector<std::size_t> first = Order({{left, LARGE_BOUNDS, 7}, {right, LARGE_BOUNDS, 3}});
    const std::vector<std::size_t> second = Order({{right, LARGE_BOUNDS, 3}, {left, LARGE_BOUNDS, 7}});
    Assert::AreEqual(1, static_cast<int>(first[0]));
    Assert::AreEqual(0, static_cast<int>(second[0]));
  }

  TEST_METHOD(ItemsWhoseBoundsDoNotOverlapAreUnconstrained)
  {
    // The ship is south of the station in the world but far away on screen: ordered by key alone.
    const std::vector<std::size_t> order =
      Order({{ShipAt(20.0f, 20.0f), Neuron::PixelRect{0, 0, 10, 10}, 0}, {STATION_WORLD, Neuron::PixelRect{100, 100, 10, 10}, 1}});
    Assert::AreEqual(1, static_cast<int>(order[0]));
  }

  TEST_METHOD(AShipCirclingTheStationIsAlwaysOrderedConsistently)
  {
    // Every position round the station, one tile out: the ship goes first exactly when it is on a north face.
    for (int step = 0; step <= 28; ++step)
    {
      const float t = 9.0f + 0.25f * static_cast<float>(step);
      for (const Neuron::WorldRect ship : {ShipAt(t, 9.4f), ShipAt(9.4f, t), ShipAt(t, 15.6f), ShipAt(15.6f, t)})
      {
        const std::vector<std::size_t> order = Order({{ship, LARGE_BOUNDS, 0}, {STATION_WORLD, LARGE_BOUNDS, 1}});
        const bool shipFirst = order[0] == 0;
        const bool north = ship.maxX <= STATION_WORLD.minX || ship.maxY <= STATION_WORLD.minY;
        const bool south = STATION_WORLD.maxX <= ship.minX || STATION_WORLD.maxY <= ship.minY;
        if (north && !south)
        {
          Assert::IsTrue(shipFirst);
        }
        if (south && !north)
        {
          Assert::IsFalse(shipFirst);
        }
      }
    }
  }
};

} // namespace NeuronClientTests
