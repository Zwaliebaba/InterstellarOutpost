#include "pch.h"

#include "StationField.h"

#include "FlightTuning.h"

namespace Game
{

Neuron::WorldRect FootprintWorld(const StationPlacement& _placement) noexcept
{
  return {static_cast<float>(_placement.columnTiles), static_cast<float>(_placement.rowTiles),
          static_cast<float>(_placement.columnTiles + _placement.sizeXTiles),
          static_cast<float>(_placement.rowTiles + _placement.sizeYTiles)};
}

Neuron::WorldRect FieldWorld() noexcept
{
  return {0.0f, 0.0f, static_cast<float>(FIELD_SIZE_TILES), static_cast<float>(FIELD_SIZE_TILES)};
}

} // namespace Game
