// MVP 1: one Frigate flying among stations. Owns the simulation and turns it into sprites each frame.
#pragma once

#include "Camera.h"
#include "FlightProtocol.h"
#include "FootprintSlice.h"
#include "ShipEngineAnimation.h"
#include "SpriteAsset.h"
#include "Starfield.h"
#include "StationField.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Neuron
{
class SpriteRenderer;
}

namespace Game
{

/// The backdrop colour: the `BG` layer the art was drawn against, #090a14.
inline constexpr std::uint32_t SPACE_COLOR_BGRA = 0xFF090A14u;

class FlightScene
{
public:
  FlightScene();
  FlightScene(const FlightScene&) = delete;
  FlightScene& operator=(const FlightScene&) = delete;

  /// Loads the Frigate and every station from the baked sprites folder, and checks each station's art against its
  /// placement.
  [[nodiscard]] bool Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError);

  /// Takes the ship as the server has it after one tick. The previous position is kept to interpolate from.
  void ApplySnapshot(const ShipSnapshot& _snapshot) noexcept;

  /// Queues this frame's sprites: _tickFraction of the way from the last tick to the next, _deltaMs after the last frame.
  void Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs);

private:
  struct Station
  {
    StationPlacement placement;
    Neuron::SpriteAsset asset;
    Neuron::PixelPoint topCornerPixels; // the footprint's top corner on the canvas
  };

  Neuron::SpriteAsset m_shipAsset;
  ShipEngineAnimation m_shipAnimation;
  ShipSnapshot m_ship; // the newest the server sent
  Neuron::WorldVector m_previousShipPositionWorld;
  std::vector<Station> m_stations;
  Camera m_camera;
  Starfield m_starfield;
  std::uint64_t m_renderClockMs = 0;
};

} // namespace Game
