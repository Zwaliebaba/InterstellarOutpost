#include "pch.h"

#include "StationField.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameCommonTests
{

TEST_CLASS(StationFieldTests)
{
public:
  TEST_METHOD(PlacementsAreInsideTheFieldApartAndClearOfTheShip)
  {
    const Neuron::WorldRect field = Game::FieldWorld();
    const Neuron::WorldRect ship{Game::SHIP_START_WORLD.x - 1.0f, Game::SHIP_START_WORLD.y - 1.0f, Game::SHIP_START_WORLD.x + 1.0f,
                                 Game::SHIP_START_WORLD.y + 1.0f};
    for (std::size_t i = 0; i < Game::STATION_PLACEMENTS.size(); ++i)
    {
      const Neuron::WorldRect footprint = Game::FootprintWorld(Game::STATION_PLACEMENTS[i]);
      Assert::IsTrue(footprint.minX >= field.minX && footprint.maxX <= field.maxX && footprint.minY >= field.minY &&
                     footprint.maxY <= field.maxY);
      Assert::IsFalse(Neuron::Overlaps(footprint, ship));
      for (std::size_t j = i + 1; j < Game::STATION_PLACEMENTS.size(); ++j)
      {
        Assert::IsFalse(Neuron::Overlaps(footprint, Game::FootprintWorld(Game::STATION_PLACEMENTS[j])));
      }
    }
  }

  TEST_METHOD(EveryFootprintSizeIsExercised)
  {
    bool one = false;
    bool two = false;
    bool five = false;
    for (const Game::StationPlacement& placement : Game::STATION_PLACEMENTS)
    {
      one = one || placement.sizeXTiles == 1;
      two = two || placement.sizeXTiles == 2;
      five = five || placement.sizeXTiles == 5;
    }
    Assert::IsTrue(one && two && five);
  }
};

} // namespace GameCommonTests
