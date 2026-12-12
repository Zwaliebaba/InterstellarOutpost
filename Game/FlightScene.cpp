#include "pch.h"

#include "FlightScene.h"

#include "DrawOrder.h"
#include "SpriteAnimator.h"
#include "SpriteRenderer.h"

namespace Game
{

namespace
{

constexpr std::string_view SHIP_SPRITE = "Spaceships/Spaceship-Frigate";
constexpr Engine::Direction SHIP_START_FACING = Engine::Direction::D1;
constexpr std::uint32_t SHIP_DRAW_ID = 0; // stations follow from 1, in placement order

std::filesystem::path SidecarPath(const std::filesystem::path& _spritesFolder, std::string_view _spritePath)
{
  return _spritesFolder / std::filesystem::path(std::string(_spritePath) + ".json");
}

Engine::PixelRect CanvasBounds(const Engine::SpriteSheet& _sheet, Engine::PixelPoint _canvasOriginPixels) noexcept
{
  return {_canvasOriginPixels.x, _canvasOriginPixels.y, _sheet.CanvasWidthPixels(), _sheet.CanvasHeightPixels()};
}

} // namespace

FlightScene::FlightScene()
  : m_ship(SHIP_START_WORLD, SHIP_START_FACING),
    m_previousShipPositionWorld(SHIP_START_WORLD)
{
}

bool FlightScene::Load(Engine::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError)
{
  if (!Engine::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, SHIP_SPRITE), m_shipAsset, _outError) ||
      !ShipEngineAnimation::Create(m_shipAsset.Sheet(), SHIP_START_FACING, m_shipAnimation, _outError))
  {
    return false;
  }
  for (int index = 0; index < Engine::DIRECTION_COUNT; ++index)
  {
    const std::string pivot = Engine::DirectionName("Pivot", Engine::DirectionFromIndex(index));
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
    if (!Engine::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, placement.spritePath), station.asset, _outError))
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
    m_obstaclesWorld.push_back(FootprintWorld(placement));
    m_stations.push_back(std::move(station));
  }
  return true;
}

void FlightScene::Tick(std::optional<Engine::Direction> _input)
{
  m_previousShipPositionWorld = m_ship.PositionWorld();
  m_ship.Step(_input, m_obstaclesWorld, FieldWorld());
}

void FlightScene::Render(Engine::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs)
{
  m_renderClockMs += _deltaMs;
  const float deltaSeconds = static_cast<float>(_deltaMs) / 1000.0f;

  // The one rounding of the ship's position (§3), from the position interpolated between the last two ticks (§6).
  const Engine::WorldVector shipWorld =
    m_previousShipPositionWorld + (m_ship.PositionWorld() - m_previousShipPositionWorld) * std::clamp(_tickFraction, 0.0f, 1.0f);
  const Engine::PixelPoint shipAnchorPixels = Engine::RoundToPixel(Engine::Project(shipWorld));

  m_shipAnimation.Update(m_ship.Facing(), m_ship.IsThrusting(), _deltaMs);
  m_camera.Update(m_ship.VelocityTilesPerSecond(), deltaSeconds);
  const Engine::PixelPoint cameraPixels = m_camera.TopLeftPixels(shipAnchorPixels);

  // The backdrop goes down first, under everything.
  for (const VisibleStar& star : m_starfield.Visible(cameraPixels))
  {
    Engine::SpriteInstance instance;
    instance.xPixels = star.screenPixels.x;
    instance.yPixels = star.screenPixels.y;
    instance.widthPixels = 1;
    instance.heightPixels = 1;
    instance.textureSlot = Engine::SOLID_COLOR_SLOT;
    instance.colorBgra = star.colorBgra;
    _renderer.Draw(instance);
  }

  // Every object with its world footprint, its screen bounds and the instance that draws it.
  std::vector<Engine::DrawOrderItem> items;
  std::vector<Engine::SpriteInstance> instances;
  std::vector<bool> visible;
  items.reserve(m_stations.size() + 1);

  const Engine::SpriteSheet& shipSheet = m_shipAsset.Sheet();
  const Engine::SpriteSlice* pivot = shipSheet.FindSlice(Engine::DirectionName("Pivot", m_ship.Facing()));
  const Engine::PixelPoint pivotPixels =
    pivot != nullptr ? Engine::PixelPoint{pivot->boundsPixels.x, pivot->boundsPixels.y} : Engine::PixelPoint{};
  const Engine::PixelPoint shipOriginPixels = shipAnchorPixels - cameraPixels - pivotPixels;
  Engine::SpriteInstance shipInstance;
  visible.push_back(m_shipAsset.FrameInstance(m_shipAnimation.FrameIndex(), shipOriginPixels, shipInstance));
  instances.push_back(shipInstance);
  items.push_back({ShipBoundsWorld(shipWorld), CanvasBounds(shipSheet, shipOriginPixels), SHIP_DRAW_ID});

  std::uint32_t drawId = SHIP_DRAW_ID + 1;
  for (const Station& station : m_stations)
  {
    const Engine::SpriteSheet& sheet = station.asset.Sheet();
    const Engine::PixelPoint anchorPixels = Engine::ProjectTile(station.placement.columnTiles, station.placement.rowTiles);
    const Engine::PixelPoint originPixels = anchorPixels - cameraPixels - station.topCornerPixels;
    const Engine::AnimationPosition position = Engine::FrameAt(sheet, sheet.WholeSheet(), m_renderClockMs, Engine::PlayMode::Loop);
    Engine::SpriteInstance instance;
    visible.push_back(station.asset.FrameInstance(position.frameIndex, originPixels, instance));
    instances.push_back(instance);
    items.push_back({FootprintWorld(station.placement), CanvasBounds(sheet, originPixels), drawId++});
  }

  const Engine::DrawOrder order = Engine::ComputeDrawOrder(items);
  for (const std::size_t index : order.backToFront)
  {
    if (visible[index])
    {
      _renderer.Draw(instances[index]);
    }
  }
}

} // namespace Game
