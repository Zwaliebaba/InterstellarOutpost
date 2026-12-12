// MVP 1: one Frigate flying among stations, and its laser. Holds what the server last said and turns it into sprites
// each frame.
#pragma once

#include "Camera.h"
#include "FlightProtocol.h"
#include "FootprintSlice.h"
#include "ShipEngineAnimation.h"
#include "SpriteAsset.h"
#include "Starfield.h"
#include "StationField.h"

#include <array>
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

  /// Loads the Frigate, its laser and every station from the baked sprites folder, and checks the art has every tag and
  /// slice the scene uses and that each station's footprint matches its placement.
  [[nodiscard]] bool Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError);

  /// Takes the ship as the server has it after one tick. The previous position is kept to interpolate from.
  void ApplySnapshot(const ShipSnapshot& _snapshot) noexcept;

  /// Takes the shots as the server has them after one tick, and starts a hit effect for each new hit.
  void ApplySnapshot(const ShotSnapshot& _snapshot);

  /// Queues this frame's sprites: _tickFraction of the way from the last tick to the next, _deltaMs after the last frame.
  void Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs);

private:
  struct Station
  {
    StationPlacement placement;
    Neuron::SpriteAsset asset;
    Neuron::PixelPoint topCornerPixels; // the footprint's top corner on the canvas
  };

  struct HitEffect
  {
    Neuron::WorldVector positionWorld;
    std::uint64_t startMs = 0; // on the render clock
    std::uint32_t drawId = 0;
  };

  Neuron::SpriteAsset m_shipAsset;
  ShipEngineAnimation m_shipAnimation;
  ShipSnapshot m_ship; // the newest the server sent
  Neuron::WorldVector m_previousShipPositionWorld;
  Neuron::SpriteAsset m_laserAsset;
  std::array<const Neuron::SpriteTag*, Neuron::DIRECTION_COUNT> m_shotFlyTags{}; // into m_laserAsset, by heading index
  std::optional<std::uint64_t> m_muzzleStartMs;                                  // the flash at the gun, while it plays
  std::vector<ShotState> m_shots;                                                // the newest the server sent
  std::vector<Neuron::WorldVector> m_previousShotPositionsWorld;                 // beside m_shots, index for index
  std::vector<HitEffect> m_hits;
  std::uint32_t m_nextHitDrawId = 0;
  std::vector<Station> m_stations;
  Camera m_camera;
  Starfield m_starfield;
  std::uint64_t m_renderClockMs = 0;
};

} // namespace Game
