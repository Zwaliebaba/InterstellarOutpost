#include "pch.h"

#include "FlightScene.h"

#include "DrawOrder.h"
#include "FlightTuning.h"
#include "LaserArt.h"
#include "ShipFlight.h"
#include "SpriteAnimator.h"
#include "SpriteRenderer.h"

namespace Game
{

namespace
{

constexpr std::string_view SHIP_SPRITE = "Spaceships/Spaceship-Frigate";
constexpr std::string_view DESTROYER_SPRITE = "Spaceships/Spaceship-Destroyer"; // the drones' stand-in (MVP-Combat.md §0)
constexpr std::string_view LASER_SPRITE = "Effects/Effect-Laser";
constexpr std::string_view MUZZLE_TAG = "Muzzle";
constexpr std::string_view HIT_TAG = "Hit";

// Draw ids stay the same from frame to frame, so equal keys never swap: the ship, then the stations in placement order,
// then other ships by entity id, shots by the server's id or the command that fired them, and hits by the order they
// started in.
constexpr std::uint32_t SHIP_DRAW_ID = 0;
constexpr std::uint32_t OTHER_SHIP_DRAW_IDS = 0x20000000u;
constexpr std::uint32_t OTHER_SHIP_DRAW_ID_MASK = 0x1FFFFFFFu;
constexpr std::uint32_t SHOT_DRAW_IDS = 0x40000000u;
constexpr std::uint32_t PREDICTED_SHOT_DRAW_IDS = SHOT_DRAW_IDS | 0x20000000u; // by command sequence
constexpr std::uint32_t SHOT_DRAW_ID_MASK = 0x1FFFFFFFu;
constexpr std::uint32_t HIT_DRAW_IDS = 0x80000000u;
constexpr std::uint32_t DRAW_ID_MASK = 0x3FFFFFFFu;

// A shot or a hit is a point in the world; for the draw order it is a square this big round it.
constexpr float EFFECT_HALF_EXTENT_TILES = 0.05f;

std::filesystem::path SidecarPath(const std::filesystem::path& _spritesFolder, std::string_view _spritePath)
{
  return _spritesFolder / std::filesystem::path(std::string(_spritePath) + ".json");
}

Neuron::PixelRect CanvasBounds(const Neuron::SpriteSheet& _sheet, Neuron::PixelPoint _canvasOriginPixels) noexcept
{
  return {_canvasOriginPixels.x, _canvasOriginPixels.y, _sheet.CanvasWidthPixels(), _sheet.CanvasHeightPixels()};
}

/// The laser's art is drawn round the middle of its canvas: that is the point that sits on the shot, the gun or the hit.
Neuron::PixelPoint CanvasCenter(const Neuron::SpriteSheet& _sheet) noexcept
{
  return {_sheet.CanvasWidthPixels() / 2, _sheet.CanvasHeightPixels() / 2};
}

Neuron::WorldRect EffectBoundsWorld(Neuron::WorldVector _positionWorld) noexcept
{
  return {_positionWorld.x - EFFECT_HALF_EXTENT_TILES, _positionWorld.y - EFFECT_HALF_EXTENT_TILES,
          _positionWorld.x + EFFECT_HALF_EXTENT_TILES, _positionWorld.y + EFFECT_HALF_EXTENT_TILES};
}

Neuron::PixelPoint SlicePoint(const Neuron::SpriteSheet& _sheet, const std::string& _name) noexcept
{
  const Neuron::SpriteSlice* slice = _sheet.FindSlice(_name);
  return slice != nullptr ? Neuron::PixelPoint{slice->boundsPixels.x, slice->boundsPixels.y} : Neuron::PixelPoint{};
}

/// Something to draw this frame, with an optional second sprite drawn straight after it, such as the flash at the gun.
struct Drawable
{
  std::optional<Neuron::SpriteInstance> sprite; // nothing for an empty frame
  std::optional<Neuron::SpriteInstance> overlay;
};

} // namespace

// Until the first snapshot arrives, the ship stands where every ship enters the field.
FlightScene::FlightScene()
  : m_prediction(ShipFlight(SHIP_START_WORLD, SHIP_START_FACING).State(), 0),
    m_lostWorld(SHIP_START_WORLD)
{
  m_obstaclesWorld.reserve(STATION_PLACEMENTS.size());
  for (const StationPlacement& placement : STATION_PLACEMENTS)
  {
    m_obstaclesWorld.push_back(FootprintWorld(placement));
  }
}

bool FlightScene::Load(Neuron::SpriteRenderer& _renderer, const std::filesystem::path& _spritesFolder, std::string& _outError)
{
  ShipEngineAnimation destroyerCheck;
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, SHIP_SPRITE), m_shipAsset, _outError) ||
      !ShipEngineAnimation::Create(m_shipAsset.Sheet(), SHIP_START_FACING, m_shipAnimation, _outError) ||
      !Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, DESTROYER_SPRITE), m_destroyerAsset, _outError) ||
      !ShipEngineAnimation::Create(m_destroyerAsset.Sheet(), SHIP_START_FACING, destroyerCheck, _outError))
  {
    return false;
  }
  if (!Neuron::SpriteAsset::Load(_renderer, SidecarPath(_spritesFolder, LASER_SPRITE), m_laserAsset, _outError))
  {
    return false;
  }
  for (const std::string_view tag : {MUZZLE_TAG, HIT_TAG})
  {
    if (m_laserAsset.Sheet().FindTag(tag) == nullptr)
    {
      _outError = std::string(LASER_SPRITE) + " has no tag " + std::string(tag);
      return false;
    }
  }
  for (int index = 0; index < Neuron::DIRECTION_COUNT; ++index)
  {
    const Neuron::Direction direction = Neuron::DirectionFromIndex(index);
    for (const auto& [asset, spritePath] : {std::pair{&m_shipAsset, SHIP_SPRITE}, std::pair{&m_destroyerAsset, DESTROYER_SPRITE}})
    {
      for (const std::string_view slice : {"Pivot", "Gun"})
      {
        const std::string name = Neuron::DirectionName(slice, direction);
        if (asset->Sheet().FindSlice(name) == nullptr)
        {
          _outError = std::string(spritePath) + " has no slice " + name;
          return false;
        }
      }
    }
    // The laser keeps 8-direction art: each of the 16 headings borrows the nearest of its Fly tags.
    const std::string fly = "Fly_D" + std::to_string(LaserFlyNumber(direction));
    m_shotFlyTags[static_cast<std::size_t>(index)] = m_laserAsset.Sheet().FindTag(fly);
    if (m_shotFlyTags[static_cast<std::size_t>(index)] == nullptr)
    {
      _outError = std::string(LASER_SPRITE) + " has no tag " + fly;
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

void FlightScene::Tick(const ShipCommand& _command)
{
  ++m_clientTick;
  m_timeline.AdvanceTick();
  if (!m_ownShipPresent || !m_prediction.Step(_command, m_obstaclesWorld))
  {
    return;
  }
  const ShipFlightState& ship = m_prediction.State();
  m_predictedShots.push_back(PredictShot(m_clientTick, _command.sequence, ship.positionWorld, ship.facing, m_obstaclesWorld));
  m_muzzleStartMs = m_renderClockMs;
}

void FlightScene::ApplySnapshot(const WorldSnapshot& _snapshot, std::span<const ShipCommand> _unapplied)
{
  m_timeline.Add(_snapshot);

  // The own ship's shots, which the client fired already: the server's is matched to the prediction by the command that
  // fired it. The ship may have been lost since, so the one it was counts too.
  const auto isOwnShip = [this, &_snapshot](EntityId _id) { return _id != 0 && (_id == _snapshot.ownShipId || _id == m_ownShipId); };
  for (const ShotFired& fired : _snapshot.shotsFired)
  {
    const auto predicted =
      std::ranges::find_if(m_predictedShots, [&fired](const PredictedShot& _predicted)
                           { return _predicted.shot.shotId == 0 && _predicted.shot.shooterSequence == fired.shooterSequence; });
    if (!isOwnShip(fired.shooterId) || predicted == m_predictedShots.end())
    {
      continue; // a shot the client did not predict, such as a repeat of a late command, is drawn as the server says
    }
    predicted->shot.shotId = fired.shotId;
    m_ownShots.push_back({fired.shotId, fired.tick});
  }
  for (const ShotEnded& ended : _snapshot.shotsEnded)
  {
    // A ship the server says it struck: the shot stops now, and the hit plays when the delayed clock reaches it.
    if ((ended.reason == ShotEndReason::Shield || ended.reason == ShotEndReason::Hull) && IsOwnShot(ended.shotId))
    {
      std::erase_if(m_predictedShots, [&ended](const PredictedShot& _predicted) { return _predicted.shot.shotId == ended.shotId; });
    }
  }
  // A shot the server has had the command for and did not fire never left the gun; one that has flown its way is done.
  std::erase_if(m_predictedShots,
                [&_snapshot](const PredictedShot& _predicted)
                {
                  return (_predicted.shot.shotId == 0 && _predicted.shot.shooterSequence <= _snapshot.lastAppliedSequence) ||
                         (_predicted.shot.shotId != 0 && _predicted.finished);
                });

  // The own ship: lost, back as a new ship, or the same one corrected.
  if (_snapshot.ownShipId == 0)
  {
    m_ownShipPresent = false;
    m_lostWorld = _snapshot.ownShip.positionWorld;
  }
  else if (_snapshot.ownShipId != m_ownShipId)
  {
    // A new ship starts where the server put it, with nothing to blend from.
    m_ownShipPresent = true;
    m_prediction = ShipPrediction(_snapshot.ownShip, _snapshot.ownLaserCooldownTicks);
    for (const ShipCommand& command : _unapplied)
    {
      static_cast<void>(m_prediction.Step(command, m_obstaclesWorld));
    }
  }
  else
  {
    m_prediction.Reconcile(_snapshot.ownShip, _snapshot.ownLaserCooldownTicks, _unapplied, m_obstaclesWorld);
  }
  m_ownShipId = _snapshot.ownShipId;
}

void FlightScene::Render(Neuron::SpriteRenderer& _renderer, float _tickFraction, std::uint64_t _deltaMs)
{
  m_renderClockMs += _deltaMs;
  const float deltaSeconds = static_cast<float>(_deltaMs) / 1000.0f;
  const float fraction = std::clamp(_tickFraction, 0.0f, 1.0f);
  m_prediction.Blend(_deltaMs);

  // Everything but the own ship and its shots, on the delayed clock.
  const double drawTick = m_timeline.DrawTick(fraction);
  ReleaseEvents(drawTick);
  SyncOtherShips(drawTick);

  // The one rounding of the ship's position (MVP-Flight.md §3), from the predicted position between the last two ticks
  // and what is left of the server's correction. While it is lost the view stays where it went.
  const ShipFlightState& ship = m_prediction.State();
  const Neuron::WorldVector shipWorld = m_ownShipPresent ? m_prediction.DrawnPositionWorld(fraction) : m_lostWorld;
  const Neuron::PixelPoint shipAnchorPixels = Neuron::RoundToPixel(Neuron::Project(shipWorld));

  m_shipAnimation.Update(ship.facing, m_ownShipPresent && ship.speedTilesPerSecond > 0.0f, _deltaMs);
  m_camera.Update(m_ownShipPresent ? ship.velocityTilesPerSecond : Neuron::WorldVector{}, deltaSeconds);
  const Neuron::PixelSize viewPixels = _renderer.Layout().viewPixels;
  const Neuron::PixelPoint cameraPixels = m_camera.TopLeftPixels(shipAnchorPixels, viewPixels);

  // The backdrop goes down first, under everything.
  for (const VisibleStar& star : m_starfield.Visible(cameraPixels, viewPixels))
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

  const Neuron::SpriteSheet& laserSheet = m_laserAsset.Sheet();
  const Neuron::PixelPoint laserCenterPixels = CanvasCenter(laserSheet);

  // Every object with its world footprint, its screen bounds and what draws it.
  std::vector<Neuron::DrawOrderItem> items;
  std::vector<Drawable> drawables;
  items.reserve(m_stations.size() + m_others.size() + m_shots.size() + m_predictedShots.size() + m_hits.size() + 1);
  drawables.reserve(items.capacity());
  const auto add = [&items, &drawables](const Neuron::SpriteAsset& _asset, std::uint32_t _frameIndex, Neuron::PixelPoint _originPixels,
                                        const Neuron::WorldRect& _footprintWorld, std::uint32_t _drawId) -> Drawable&
  {
    Neuron::SpriteInstance instance;
    Drawable& drawable = drawables.emplace_back();
    if (_asset.FrameInstance(_frameIndex, _originPixels, instance))
    {
      drawable.sprite = instance;
    }
    items.push_back({_footprintWorld, CanvasBounds(_asset.Sheet(), _originPixels), _drawId});
    return drawable;
  };

  // A ship, anchored on its Pivot, and the flash at its gun while that plays.
  const auto addShip = [this, &add, &laserSheet, laserCenterPixels, cameraPixels](
                         const Neuron::SpriteAsset& _asset, const ShipEngineAnimation& _animation, Neuron::Direction _facing,
                         Neuron::WorldVector _positionWorld, std::optional<std::uint64_t>& _muzzleStartMs, std::uint32_t _drawId)
  {
    const Neuron::SpriteSheet& sheet = _asset.Sheet();
    const Neuron::PixelPoint anchorPixels = Neuron::RoundToPixel(Neuron::Project(_positionWorld));
    const Neuron::PixelPoint originPixels = anchorPixels - cameraPixels - SlicePoint(sheet, Neuron::DirectionName("Pivot", _facing));
    Drawable& ship = add(_asset, _animation.FrameIndex(), originPixels, ShipBoundsWorld(_positionWorld), _drawId);
    if (!_muzzleStartMs.has_value())
    {
      return;
    }
    const Neuron::AnimationPosition flash =
      Neuron::FrameAt(laserSheet, *laserSheet.FindTag(MUZZLE_TAG), m_renderClockMs - *_muzzleStartMs, Neuron::PlayMode::Hold);
    const Neuron::PixelPoint gunPixels = originPixels + SlicePoint(sheet, Neuron::DirectionName("Gun", _facing));
    Neuron::SpriteInstance instance;
    if (flash.finished)
    {
      _muzzleStartMs.reset();
    }
    else if (m_laserAsset.FrameInstance(flash.frameIndex, gunPixels - laserCenterPixels, instance))
    {
      ship.overlay = instance;
    }
  };

  if (m_ownShipPresent)
  {
    addShip(m_shipAsset, m_shipAnimation, ship.facing, shipWorld, m_muzzleStartMs, SHIP_DRAW_ID);
  }

  for (OtherShip& other : m_others)
  {
    other.animation.Update(other.ship.facing, other.ship.thrusting, _deltaMs);
    addShip(AssetFor(other.ship.shipClass), other.animation, other.ship.facing, other.ship.positionWorld, other.muzzleStartMs,
            OTHER_SHIP_DRAW_IDS | (other.ship.id & OTHER_SHIP_DRAW_ID_MASK));
  }

  std::uint32_t drawId = SHIP_DRAW_ID + 1;
  for (const Station& station : m_stations)
  {
    const Neuron::SpriteSheet& sheet = station.asset.Sheet();
    const Neuron::PixelPoint anchorPixels = Neuron::ProjectTile(station.placement.columnTiles, station.placement.rowTiles);
    const Neuron::PixelPoint originPixels = anchorPixels - cameraPixels - station.topCornerPixels;
    const Neuron::AnimationPosition position = Neuron::FrameAt(sheet, sheet.WholeSheet(), m_renderClockMs, Neuron::PlayMode::Loop);
    add(station.asset, position.frameIndex, originPixels, FootprintWorld(station.placement), drawId++);
  }

  const auto addShot =
    [this, &add, &laserSheet, laserCenterPixels, cameraPixels](const ShotFired& _shot, float _ticksInFlight, std::uint32_t _drawId)
  {
    const Neuron::WorldVector shotWorld = ShotPositionWorld(_shot, _ticksInFlight);
    const Neuron::PixelPoint originPixels = Neuron::RoundToPixel(Neuron::Project(shotWorld)) - cameraPixels - laserCenterPixels;
    const Neuron::AnimationPosition position = Neuron::FrameAt(
      laserSheet, *m_shotFlyTags[static_cast<std::size_t>(Neuron::DirectionIndex(_shot.heading))], m_renderClockMs, Neuron::PlayMode::Loop);
    add(m_laserAsset, position.frameIndex, originPixels, EffectBoundsWorld(shotWorld), _drawId);
  };

  // The server's shots, on the delayed clock.
  for (const ShotFired& shot : m_shots)
  {
    addShot(shot, static_cast<float>(drawTick - static_cast<double>(shot.tick)), SHOT_DRAW_IDS | (shot.shotId & SHOT_DRAW_ID_MASK));
  }

  // The own ship's, in the present with the ship: a shot fired this tick is still at the gun. Each stops on its station
  // with a hit, and is gone for the eye into any enemy drawn in its way; whether it struck that ship is the server's to say.
  const float clientTick = static_cast<float>(m_clientTick) - 1.0f + fraction;
  for (PredictedShot& predicted : m_predictedShots)
  {
    if (predicted.finished)
    {
      continue;
    }
    const float ticksInFlight = clientTick - static_cast<float>(predicted.shot.tick);
    if (ticksInFlight >= predicted.endTicksInFlight)
    {
      predicted.finished = true;
      if (predicted.endsOnStation && !predicted.hidden)
      {
        m_hits.push_back({predicted.hitWorld, m_renderClockMs, HIT_DRAW_IDS | (m_nextHitDrawId++ & DRAW_ID_MASK)});
      }
      continue;
    }
    const Neuron::WorldVector shotWorld = ShotPositionWorld(predicted.shot, ticksInFlight);
    predicted.hidden = predicted.hidden || std::ranges::any_of(m_others,
                                                               [shotWorld](const OtherShip& _other)
                                                               {
                                                                 return _other.ship.faction != PLAYER_FACTION &&
                                                                        Neuron::Overlaps(ShipBoundsWorld(_other.ship.positionWorld),
                                                                                         EffectBoundsWorld(shotWorld));
                                                               });
    if (!predicted.hidden)
    {
      addShot(predicted.shot, ticksInFlight, PREDICTED_SHOT_DRAW_IDS | (predicted.shot.shooterSequence & SHOT_DRAW_ID_MASK));
    }
  }
  // A finished shot the server has already matched has nothing left to wait for.
  std::erase_if(m_predictedShots, [](const PredictedShot& _predicted) { return _predicted.finished && _predicted.shot.shotId != 0; });

  // Hits play once where the shot stopped, and are gone when they finish.
  const Neuron::SpriteTag& hitTag = *laserSheet.FindTag(HIT_TAG);
  std::erase_if(m_hits, [this, &laserSheet, &hitTag](const HitEffect& _hit)
                { return Neuron::FrameAt(laserSheet, hitTag, m_renderClockMs - _hit.startMs, Neuron::PlayMode::Hold).finished; });
  for (const HitEffect& hit : m_hits)
  {
    const Neuron::PixelPoint originPixels = Neuron::RoundToPixel(Neuron::Project(hit.positionWorld)) - cameraPixels - laserCenterPixels;
    const Neuron::AnimationPosition position = Neuron::FrameAt(laserSheet, hitTag, m_renderClockMs - hit.startMs, Neuron::PlayMode::Hold);
    add(m_laserAsset, position.frameIndex, originPixels, EffectBoundsWorld(hit.positionWorld), hit.drawId);
  }

  const Neuron::DrawOrder order = Neuron::ComputeDrawOrder(items);
  for (const std::size_t index : order.backToFront)
  {
    const Drawable& drawable = drawables[index];
    if (drawable.sprite.has_value())
    {
      _renderer.Draw(*drawable.sprite);
    }
    if (drawable.overlay.has_value())
    {
      _renderer.Draw(*drawable.overlay);
    }
  }
}

const Neuron::SpriteAsset& FlightScene::AssetFor(ShipClass _shipClass) const noexcept
{
  return _shipClass == ShipClass::Destroyer ? m_destroyerAsset : m_shipAsset;
}

void FlightScene::ReleaseEvents(double _drawTick)
{
  const TimelineEvents events = m_timeline.Release(_drawTick);
  for (const ShotFired& fired : events.shotsFired)
  {
    if (IsOwnShot(fired.shotId))
    {
      continue; // drawn already, in the present
    }
    m_shots.push_back(fired);
    const auto shooter = std::ranges::find(m_others, fired.shooterId, [](const OtherShip& _other) { return _other.ship.id; });
    if (shooter != m_others.end())
    {
      shooter->muzzleStartMs = m_renderClockMs;
    }
  }
  for (const ShotEnded& ended : events.shotsEnded)
  {
    // A predicted shot played its own station hit; a ship it struck plays here, where the ship is drawn.
    const bool own = IsOwnShot(ended.shotId);
    const bool struckShip = ended.reason == ShotEndReason::Shield || ended.reason == ShotEndReason::Hull;
    std::erase_if(m_shots, [&ended](const ShotFired& _shot) { return _shot.shotId == ended.shotId; });
    std::erase_if(m_ownShots, [&ended](const OwnShot& _shot) { return _shot.shotId == ended.shotId; });
    // Until the shield and damage effects arrive, a strike on a ship shows the same hit as one on a station.
    if (own ? struckShip : ended.reason != ShotEndReason::Expired)
    {
      m_hits.push_back({ended.positionWorld, m_renderClockMs, HIT_DRAW_IDS | (m_nextHitDrawId++ & DRAW_ID_MASK)});
    }
  }
  // A shot whose end the sensors missed would otherwise fly on forever.
  const auto outlived = [_drawTick](std::uint32_t _tick) { return _drawTick - static_cast<double>(_tick) > LASER_LIFETIME_TICKS + 1; };
  std::erase_if(m_shots, [&outlived](const ShotFired& _shot) { return outlived(_shot.tick); });
  std::erase_if(m_ownShots, [&outlived](const OwnShot& _shot) { return outlived(_shot.tick); });
}

void FlightScene::SyncOtherShips(double _drawTick)
{
  const std::vector<SensedShip> ships = m_timeline.ShipsAt(_drawTick);
  std::erase_if(m_others,
                [&ships](const OtherShip& _other) { return std::ranges::find(ships, _other.ship.id, &SensedShip::id) == ships.end(); });
  for (const SensedShip& sensed : ships)
  {
    const auto known = std::ranges::find(m_others, sensed.id, [](const OtherShip& _other) { return _other.ship.id; });
    if (known != m_others.end())
    {
      known->ship = sensed;
      continue;
    }
    OtherShip other;
    other.ship = sensed;
    std::string error;
    // Cannot fail: Load checked both sheets have every tag.
    if (ShipEngineAnimation::Create(AssetFor(sensed.shipClass).Sheet(), sensed.facing, other.animation, error))
    {
      m_others.push_back(std::move(other));
    }
  }
}

bool FlightScene::IsOwnShot(std::uint32_t _shotId) const noexcept
{
  return std::ranges::find(m_ownShots, _shotId, &OwnShot::shotId) != m_ownShots.end();
}

} // namespace Game
