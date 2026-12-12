#include "pch.h"

#include "FlightScene.h"

#include "DrawOrder.h"
#include "ShipFlight.h"
#include "SpriteAnimator.h"
#include "SpriteRenderer.h"

namespace Game
{

namespace
{

constexpr std::string_view SHIP_SPRITE = "Spaceships/Spaceship-Frigate";
constexpr std::uint32_t SHIP_DRAW_ID = 0; // stations follow from 1, in placement order

std::filesystem::path SidecarPath(const std::filesystem::path& _spritesFolder, std::string_view _spritePath)
{
  return _spritesFolder / std::filesystem::path(std::string(_spritePath) + ".json");
}

Neuron::PixelRect CanvasBounds(const Neuron::SpriteSheet& _sheet, Neuron::PixelPoint _canvasOriginPixels) noexcept
{
  return {_canvasOriginPixels.x, _canvasOriginPixels.y, _sheet.CanvasWidthPixels(), _sheet.CanvasHeightPixels()};
}

} // namespace

FlightScene::FlightScene()
  : m_previousShipPositionWorld(SHIP_START_WORLD)
{
  // Until the first snapshot arrives, the ship stands where every ship enters the field.
  m_ship.positionWorld = SHIP_START_WORLD;
  m_ship.facing = SHIP_START_FACING;
}

bool FlightScene::Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError)
{
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, SHIP_SPRITE), m_shipAsset, _outError) ||
      !ShipEngineAnimation::Create(m_shipAsset.Sheet(), SHIP_START_FACING, m_shipAnimation, _outError))
  {
    return false;
  }
  for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
  {
    const std::string pivot = Neuron::DirectionName("Pivot", Neuron::DirectionFromIndex(index));
    if (m_shipAsset.Sheet().FindSlice(pivot) == nullptr)
    {
      _outError = "the ship has no slice " + pivot;
      return false;
    }
  }

  m_stations.reserve(STATION_PLACEMENTS.size());
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    Station station;
    station.placement = placement;
    if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, placement.spritePath), station.asset, _outError))
    {
      return false;
    }
    const std::optional<FootprintSlice> footprint = ReadFootprint(station.asset.Sheet());
    if (!footprint.has_value() || footprint->sizeXTiles != placement.sizeXTiles || footprint->sizeYTiles != placement.sizeYTiles)
    {
      _outError = std::string(placement.spritePath) + ": its Footprint slice is missing or does not match the placement's " +
                  std::to_string(placement.sizeXTiles) + "x" + std::to_string(placement.sizeYTiles);
      return false;
    }
    station.topCornerPixels = footprint->topCornerPixels;
    m_stations.push_back(std::move(station));
  }
  return true;
}

void FlightScene::ApplySnapshot(const ShipSnapshot& _snapshot) noexcept
{
  m_previousShipPositionWorld = m_ship.positionWorld;
  m_ship = _snapshot;
}

void FlightScene::Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs)
{
  m_renderClockMs += _deltaMs;
  const float deltaSeconds = static_cast<float>(_deltaMs) / 1000.0f;

  // The one rounding of the ship's position (§3), from the position interpolated between the last two ticks (§6).
  const Neuron::WorldVector shipWorld =
    m_previousShipPositionWorld + (m_ship.positionWorld - m_previousShipPositionWorld) * std::clamp(_tickFraction, 0.0f, 1.0f);
  const Neuron::PixelPoint shipAnchorPixels = Neuron::RoundToPixel(Neuron::Project(shipWorld));

  m_shipAnimation.Update(m_ship.facing, m_ship.thrusting, _deltaMs);
  m_camera.Update(m_ship.velocityTilesPerSecond, deltaSeconds);
  const Neuron::PixelPoint cameraPixels = m_camera.TopLeftPixels(shipAnchorPixels);

  // The backdrop goes down first, under everything.
  for (const VisibleStar& star : m_starfield.Visible(cameraPixels))
  {
    Neuron::SpriteInstance instance;
    instance.xPixels = star.screenPixels.x;
    instance.yPixels = star.screenPixels.y;
    instance.widthPixels = 1;
    instance.heightPixels = 1;
    instance.textureSlot = Neuron::SOLID_COLOR_SLOT;
    instance.colorBgra = star.colorBgra;
    _renderer.Draw(instance);
  }

  // Every object with its world footprint, its screen bounds and the instance that draws it.
  std::vector<Neuron::DrawOrderItem> items;
  std::vector<Neuron::SpriteInstance> instances;
  std::vector<bool> visible;
  items.reserve(m_stations.size() + 1);

  const Neuron::SpriteSheet& shipSheet = m_shipAsset.Sheet();
  const Neuron::SpriteSlice* pivot = shipSheet.FindSlice(Neuron::DirectionName("Pivot", m_ship.facing));
  const Neuron::PixelPoint pivotPixels =
    pivot != nullptr ? Neuron::PixelPoint{pivot->boundsPixels.x, pivot->boundsPixels.y} : Neuron::PixelPoint{};
  const Neuron::PixelPoint shipOriginPixels = shipAnchorPixels - cameraPixels - pivotPixels;
  Neuron::SpriteInstance shipInstance;
  visible.push_back(m_shipAsset.FrameInstance(m_shipAnimation.FrameIndex(), shipOriginPixels, shipInstance));
  instances.push_back(shipInstance);
  items.push_back({ShipBoundsWorld(shipWorld), CanvasBounds(shipSheet, shipOriginPixels), SHIP_DRAW_ID});

  std::uint32_t drawId = SHIP_DRAW_ID + 1;
  for (const Station& station : m_stations)
  {
    const Neuron::SpriteSheet& sheet = station.asset.Sheet();
    const Neuron::PixelPoint anchorPixels = Neuron::ProjectTile(station.placement.columnTiles, station.placement.rowTiles);
    const Neuron::PixelPoint originPixels = anchorPixels - cameraPixels - station.topCornerPixels;
    const Neuron::AnimationPosition position = Neuron::FrameAt(sheet, sheet.WholeSheet(), m_renderClockMs, Neuron::PlayMode::Loop);
    Neuron::SpriteInstance instance;
    visible.push_back(station.asset.FrameInstance(position.frameIndex, originPixels, instance));
    instances.push_back(instance);
    items.push_back({FootprintWorld(station.placement), CanvasBounds(sheet, originPixels), drawId++});
  }

  const Neuron::DrawOrder order = Neuron::ComputeDrawOrder(items);
  for (const std::size_t index : order.backToFront)
  {
    if (visible[index])
    {
      _renderer.Draw(instances[index]);
    }
  }
}

} // namespace Game
