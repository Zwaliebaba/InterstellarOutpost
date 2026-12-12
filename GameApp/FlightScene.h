// The player's Frigate among the stations, the other ships their sensors reach, and every laser shot. Holds what the
// server last said and turns it into sprites each frame.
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

  /// Loads the Frigate, the Destroyer, the laser and every station from the baked sprites folder, and checks the art has
  /// every tag and slice the scene uses and that each station's footprint matches its placement.
  [[nodiscard]] bool Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError);

  /// Takes the world as the server last sent it: the own ship and every other ship sensed, each with its previous position
  /// kept to interpolate from, and the shots fired and ended since. A shot that ended on a station or a ship starts a hit
  /// effect. A ship no longer sensed is gone, and so is the own ship while it is lost.
  void ApplySnapshot(const WorldSnapshot& _snapshot);

  /// Queues this frame's sprites: _tickFraction of the way from the last tick to the next, _deltaMs after the last frame.
  void Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs);

private:
  struct Station
  {
    StationPlacement placement;
    Neuron::SpriteAsset asset;
    Neuron::PixelPoint topCornerPixels; // the footprint's top corner on the canvas
  };

  /// Another ship the sensors reach, as the last two snapshots had it.
  struct OtherShip
  {
    SensedShip latest;
    Neuron::WorldVector previousPositionWorld;
    ShipEngineAnimation animation;
    std::optional<std::uint64_t> muzzleStartMs; // the flash at its gun, while it plays
  };

  struct HitEffect
  {
    Neuron::WorldVector positionWorld;
    std::uint64_t startMs = 0; // on the render clock
    std::uint32_t drawId = 0;
  };

  [[nodiscard]] const Neuron::SpriteAsset& AssetFor(ShipClass _shipClass) const noexcept;

  Neuron::SpriteAsset m_shipAsset;
  Neuron::SpriteAsset m_destroyerAsset;
  std::vector<OtherShip> m_others; // in the order they were first sensed
  ShipEngineAnimation m_shipAnimation;
  ShipFlightState m_ship;       // the newest the server sent; while lost, where it was lost
  bool m_ownShipPresent = true; // false between the own ship's destruction and its return
  Neuron::WorldVector m_previousShipPositionWorld;
  std::uint32_t m_latestTick = 0; // of the newest snapshot
  Neuron::SpriteAsset m_laserAsset;
  std::array<const Neuron::SpriteTag*, Neuron::DIRECTION_COUNT> m_shotFlyTags{}; // into m_laserAsset, by heading index
  std::optional<std::uint64_t> m_muzzleStartMs;                                  // the flash at the gun, while it plays
  std::vector<ShotFired> m_shots;                                                // in flight, until their ShotEnded
  std::vector<HitEffect> m_hits;
  std::uint32_t m_nextHitDrawId = 0;
  std::vector<Station> m_stations;
  Camera m_camera;
  Starfield m_starfield;
  std::uint64_t m_renderClockMs = 0;
};

} // namespace Game
