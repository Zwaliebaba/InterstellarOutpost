// MVP 1: one Frigate flying among stations. Owns the simulation and turns it into sprites each frame.
#pragma once

#include "Camera.h"
#include "ShipEngineAnimation.h"
#include "ShipFlight.h"
#include "SpriteAsset.h"
#include "Starfield.h"
#include "StationField.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Engine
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
  [[nodiscard]] bool Load(Engine::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError);

  /// One fixed 60 Hz simulation tick.
  void Tick(std::optional<Engine::Direction> _input);

  /// Queues this frame's sprites: _tickFraction of the way from the last tick to the next, _deltaMs after the last frame.
  void Render(Engine::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs);

private:
  struct Station
  {
    StationPlacement placement;
    Engine::SpriteAsset asset;
    Engine::PixelPoint topCornerPixels; // the footprint's top corner on the canvas
  };

  Engine::SpriteAsset m_shipAsset;
  ShipEngineAnimation m_shipAnimation;
  ShipFlight m_ship;
  Engine::WorldVector m_previousShipPositionWorld;
  std::vector<Station> m_stations;
  std::vector<Engine::WorldRect> m_obstaclesWorld;
  Camera m_camera;
  Starfield m_starfield;
  std::uint64_t m_renderClockMs = 0;
};

} // namespace Game
