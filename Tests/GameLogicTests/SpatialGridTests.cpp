#include "pch.h"

#include "SpatialGrid.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameLogicTests
{

namespace
{

/// SplitMix64, for points that are the same on every run.
[[nodiscard]] std::uint64_t NextRandom(std::uint64_t& _state) noexcept
{
  _state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = _state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

/// A point in [_minTiles, _maxTiles) on both axes.
[[nodiscard]] Neuron::WorldVector RandomPoint(std::uint64_t& _state, float _minTiles, float _maxTiles)
{
  const auto unit = [&_state] { return static_cast<float>(NextRandom(_state) >> 40) / 16777216.0f; };
  const float x = _minTiles + unit() * (_maxTiles - _minTiles);
  const float y = _minTiles + unit() * (_maxTiles - _minTiles);
  return {x, y};
}

/// The indices the grid visits for a query, sorted.
[[nodiscard]] std::vector<std::uint32_t> Visited(const Game::SpatialGrid& _grid, Neuron::WorldVector _centerWorld, float _radiusTiles)
{
  std::vector<std::uint32_t> visited;
  const bool stopped = _grid.VisitNear(_centerWorld, _radiusTiles,
                                       [&visited](std::uint32_t _index, Neuron::WorldVector)
                                       {
                                         visited.push_back(_index);
                                         return false;
                                       });
  Assert::IsFalse(stopped);
  std::ranges::sort(visited);
  return visited;
}

} // namespace

TEST_CLASS(SpatialGridTests)
{
public:
  TEST_METHOD(AQueryVisitsEveryPointWithinTheRadius)
  {
    // Against testing every point: nothing within the radius is missed, in any quadrant, for cells smaller and larger than it.
    std::uint64_t state = 0x5EED0010u;
    std::vector<Neuron::WorldVector> points;
    points.reserve(300);
    for (int index = 0; index < 300; ++index)
    {
      points.push_back(RandomPoint(state, -60.0f, 60.0f));
    }
    for (const float cellTiles : {3.0f, 28.0f, 100.0f})
    {
      const Game::SpatialGrid grid(cellTiles, points);
      Assert::AreEqual(points.size(), grid.Size());
      for (int query = 0; query < 100; ++query)
      {
        const Neuron::WorldVector centerWorld = RandomPoint(state, -70.0f, 70.0f);
        const float radiusTiles = 1.0f + static_cast<float>(NextRandom(state) % 30u);
        const std::vector<std::uint32_t> visited = Visited(grid, centerWorld, radiusTiles);
        for (std::uint32_t index = 0; index < points.size(); ++index)
        {
          const Neuron::WorldVector offset = points[index] - centerWorld;
          if (offset.x * offset.x + offset.y * offset.y <= radiusTiles * radiusTiles)
          {
            Assert::IsTrue(std::ranges::binary_search(visited, index));
          }
        }
        // It is a superset, not everything: a point beyond the square, and two cells past it, is not visited.
        for (const std::uint32_t index : visited)
        {
          const Neuron::WorldVector offset = points[index] - centerWorld;
          Assert::IsTrue(std::abs(offset.x) <= radiusTiles + 2.0f * cellTiles && std::abs(offset.y) <= radiusTiles + 2.0f * cellTiles);
        }
      }
    }
  }

  TEST_METHOD(APointExactlyOnTheEdgeOfTheRadiusIsVisited)
  {
    // On a cell boundary, with the radius ending on the edge, and in negative coordinates.
    const std::vector<Neuron::WorldVector> points = {{10.0f, 0.0f}, {-10.0f, 0.0f}, {0.0f, 10.0f}, {0.0f, -10.0f}, {-20.0f, -20.0f}};
    const Game::SpatialGrid grid(10.0f, points);
    const std::vector<std::uint32_t> nearIndices = Visited(grid, {0.0f, 0.0f}, 10.0f);
    for (const std::uint32_t index : {0u, 1u, 2u, 3u})
    {
      Assert::IsTrue(std::ranges::binary_search(nearIndices, index));
    }
    const std::vector<std::uint32_t> farIndices = Visited(grid, {-30.0f, -30.0f}, 10.0f);
    Assert::IsTrue(std::ranges::binary_search(farIndices, 4u));
  }

  TEST_METHOD(NothingIsVisitedFarFromEveryPoint)
  {
    const std::vector<Neuron::WorldVector> points = {{0.0f, 0.0f}, {1.0f, 1.0f}};
    const Game::SpatialGrid grid(2.0f, points);
    Assert::IsTrue(Visited(grid, {500.0f, -500.0f}, 5.0f).empty());
    Assert::IsTrue(Visited(Game::SpatialGrid(), {0.0f, 0.0f}, 5.0f).empty());
    Assert::IsTrue(Visited(Game::SpatialGrid(2.0f, {}), {0.0f, 0.0f}, 5.0f).empty());
  }

  TEST_METHOD(AVisitorThatReturnsTrueStopsTheQuery)
  {
    const std::vector<Neuron::WorldVector> points = {{0.0f, 0.0f}, {0.5f, 0.0f}, {1.0f, 0.0f}};
    const Game::SpatialGrid grid(10.0f, points);
    int calls = 0;
    const bool stopped = grid.VisitNear({0.0f, 0.0f}, 5.0f,
                                        [&calls](std::uint32_t, Neuron::WorldVector)
                                        {
                                          ++calls;
                                          return true;
                                        });
    Assert::IsTrue(stopped);
    Assert::AreEqual(1, calls);
  }

  TEST_METHOD(PointsInOneCellAreVisitedInIndexOrder)
  {
    // The order does not depend on how the points were sorted, so a caller's result is the same on every run and platform.
    std::vector<Neuron::WorldVector> points;
    points.reserve(20);
    for (int index = 0; index < 20; ++index)
    {
      points.push_back({0.1f * static_cast<float>(20 - index), 0.5f});
    }
    const Game::SpatialGrid grid(100.0f, points);
    std::vector<std::uint32_t> order;
    static_cast<void>(grid.VisitNear({0.0f, 0.0f}, 5.0f,
                                     [&order](std::uint32_t _index, Neuron::WorldVector)
                                     {
                                       order.push_back(_index);
                                       return false;
                                     }));
    Assert::AreEqual(points.size(), order.size());
    Assert::IsTrue(std::ranges::is_sorted(order));
  }

  TEST_METHOD(AVisitedPointCarriesItsPosition)
  {
    const std::vector<Neuron::WorldVector> points = {{3.0f, 4.0f}, {-7.0f, 2.0f}};
    const Game::SpatialGrid grid(5.0f, points);
    bool checked = false;
    static_cast<void>(grid.VisitNear({-7.0f, 2.0f}, 1.0f,
                                     [&points, &checked](std::uint32_t _index, Neuron::WorldVector _positionWorld)
                                     {
                                       Assert::IsTrue(points[_index].x == _positionWorld.x && points[_index].y == _positionWorld.y);
                                       checked = checked || _index == 1u;
                                       return false;
                                     }));
    Assert::IsTrue(checked);
  }
};

} // namespace GameLogicTests
